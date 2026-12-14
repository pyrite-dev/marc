#include <sys/socket.h>
#include <sys/un.h>
#include <sys/file.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/errno.h>
#include <sys/spinlock.h>
#include <sys/uio.h>
#include <sys/waiter.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define UN_BUFSIZE 4096
#define UN_PATHMAX 108

enum un_state {
	UN_UNBOUND,
	UN_BOUND,
	UN_LISTENING,
	UN_CONNECTING,
	UN_CONNECTED
};

struct unpcb {
	spinlock_t     lock;
	waiter_t       rwait;
	waiter_t       wwait;
	struct selinfo sel_read;
	struct selinfo sel_write;
	int	       state;
	int	       closed;
	int	       shut_rd;
	int	       shut_wr;
	int	       rd_eof;
	int	       wr_broken;
	struct socket* peer;
	unsigned int   head;
	unsigned int   tail;
	unsigned int   count;
	unsigned char  buf[UN_BUFSIZE];
	char	       path[UN_PATHMAX];
	int	       bound;
	int	       registered;
	struct socket* reg_next;
	struct socket* queue;
	struct socket* next;
	unsigned int   qlen;
	unsigned int   backlog;
};

static spinlock_t    un_reg_lock;
static struct socket* un_registry;
static spinlock_t    sock_ref_lock;

static struct unpcb* un_of(struct socket* so) {
	return (struct unpcb*)so->data;
}

void socket_ref(struct socket* so) {
	intr_flags_t flags = spinlock_lock_irqsave(&sock_ref_lock);

	so->ref++;

	spinlock_unlock_irqrestore(&sock_ref_lock, flags);
}

static void socket_release(struct socket* so) {
	intr_flags_t flags = spinlock_lock_irqsave(&sock_ref_lock);
	unsigned int ref   = --so->ref;

	spinlock_unlock_irqrestore(&sock_ref_lock, flags);

	if(ref == 0) {
		free(so->data);
		free(so);
	}
}

void socket_close(struct socket* so) {
	so->ops->detach(so);
	socket_release(so);
}

static int un_attach(struct socket* so, int type, int protocol) {
	struct unpcb* un;

	if(type != SOCK_STREAM) return ESOCKTNOSUPPORT;
	if(protocol != 0) return EPROTONOSUPPORT;

	un = malloc(sizeof(*un));
	if(un == NULL) return ENOMEM;

	memset(un, 0, sizeof(*un));
	spinlock_init(&un->lock);
	waiter_init(&un->rwait);
	waiter_init(&un->wwait);
	un->state = UN_UNBOUND;

	so->data = un;

	return 0;
}

static int un_parse_path(const struct sockaddr* addr, int len, char* out) {
	const struct sockaddr_un* un = (const struct sockaddr_un*)addr;
	char			  path[108];
	int			  i;

	if(len < 2) return EINVAL;
	if(un->sun_family != AF_UNIX) return EAFNOSUPPORT;

	for(i = 0; i < len - 2 && i < (int)sizeof(path); i++) {
		path[i] = un->sun_path[i];
		if(path[i] == '\0') break;
	}

	if(i >= len - 2 || i >= (int)sizeof(path)) return ENAMETOOLONG;
	if(path[0] == '\0') return EINVAL;

	return file_canon_path(path, out, UN_PATHMAX);
}

static int un_bind(struct socket* so, const struct sockaddr* addr, int len) {
	struct unpcb*  un = un_of(so);
	char	       path[UN_PATHMAX];
	struct socket* p;
	intr_flags_t   flags;
	int	       error;

	error = un_parse_path(addr, len, path);
	if(error != 0) return error;

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->state != UN_UNBOUND || un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EINVAL;
	}

	strcpy(un->path, path);
	un->bound = 1;
	un->state = UN_BOUND;

	spinlock_lock(&un_reg_lock);

	for(p = un_registry; p != NULL; p = un_of(p)->reg_next) {
		if(strcmp(un_of(p)->path, path) == 0) break;
	}

	if(p != NULL) {
		spinlock_unlock(&un_reg_lock);
		un->bound   = 0;
		un->path[0] = '\0';
		un->state   = UN_UNBOUND;
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EADDRINUSE;
	}

	un->reg_next  = un_registry;
	un_registry   = so;
	un->registered = 1;

	spinlock_unlock(&un_reg_lock);
	spinlock_unlock_irqrestore(&un->lock, flags);

	return 0;
}

static void un_unregister(struct socket* so) {
	struct unpcb*   un = un_of(so);
	struct socket** pp;
	intr_flags_t	flags = spinlock_lock_irqsave(&un_reg_lock);

	for(pp = &un_registry; *pp != NULL; pp = &un_of(*pp)->reg_next) {
		if(*pp == so) {
			*pp	      = un->reg_next;
			un->reg_next  = NULL;
			un->registered = 0;
			break;
		}
	}

	spinlock_unlock_irqrestore(&un_reg_lock, flags);
}

int socket_unlink_path(const char* path) {
	char	       canon[UN_PATHMAX];
	struct socket* p;
	intr_flags_t   flags;

	if(file_canon_path(path, canon, sizeof(canon)) != 0) return ENOENT;

	flags = spinlock_lock_irqsave(&un_reg_lock);

	for(p = un_registry; p != NULL; p = un_of(p)->reg_next) {
		if(strcmp(un_of(p)->path, canon) == 0) break;
	}

	spinlock_unlock_irqrestore(&un_reg_lock, flags);

	if(p == NULL) return ENOENT;

	un_unregister(p);

	return 0;
}

static int un_listen(struct socket* so, int backlog) {
	struct unpcb* un    = un_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&un->lock);
	int	      error = 0;

	if(un->state == UN_CONNECTED || un->state == UN_CONNECTING || un->closed) {
		error = EINVAL;
	} else {
		if(backlog < 0) backlog = 0;
		if(backlog > SOMAXCONN) backlog = SOMAXCONN;
		un->backlog = (unsigned int)backlog;
		un->state   = UN_LISTENING;
	}

	spinlock_unlock_irqrestore(&un->lock, flags);

	return error;
}

static void un_wake_peer(struct socket* peer, int rd_eof, int wr_broken) {
	struct unpcb* un    = un_of(peer);
	intr_flags_t  flags = spinlock_lock_irqsave(&un->lock);

	if(rd_eof) un->rd_eof = 1;
	if(wr_broken) un->wr_broken = 1;

	spinlock_unlock_irqrestore(&un->lock, flags);

	waiter_wakeup(&un->rwait);
	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_read);
	selwakeup(&un->sel_write);
}

static int un_connect(struct socket* so, const struct sockaddr* addr, int len) {
	struct unpcb*  un = un_of(so);
	char	       path[UN_PATHMAX];
	struct socket* listener;
	struct socket* server;
	struct unpcb*  lun;
	struct unpcb*  sun;
	intr_flags_t   flags;
	int	       error;

	error = un_parse_path(addr, len, path);
	if(error != 0) return error;

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->state == UN_CONNECTED || un->state == UN_CONNECTING) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EISCONN;
	}

	if(un->state == UN_LISTENING || un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EINVAL;
	}

	un->state = UN_CONNECTING;

	spinlock_unlock_irqrestore(&un->lock, flags);

	error = socket_create(AF_UNIX, SOCK_STREAM, 0, &server);
	if(error != 0) goto fail;

	flags = spinlock_lock_irqsave(&un_reg_lock);

	for(listener = un_registry; listener != NULL; listener = un_of(listener)->reg_next) {
		if(strcmp(un_of(listener)->path, path) == 0) break;
	}

	if(listener != NULL) socket_ref(listener);

	spinlock_unlock_irqrestore(&un_reg_lock, flags);

	if(listener == NULL) {
		socket_close(server);
		error = ECONNREFUSED;
		goto fail;
	}

	lun   = un_of(listener);
	flags = spinlock_lock_irqsave(&lun->lock);

	if(lun->closed || lun->state != UN_LISTENING || lun->qlen >= lun->backlog) {
		spinlock_unlock_irqrestore(&lun->lock, flags);
		socket_release(listener);
		socket_close(server);
		error = ECONNREFUSED;
		goto fail;
	}

	sun		= un_of(server);
	sun->state	= UN_CONNECTED;
	sun->bound	= lun->bound;
	strcpy(sun->path, lun->path);
	sun->peer	= so;
	socket_ref(so);
	sun->next	= NULL;

	if(lun->queue == NULL) {
		lun->queue = server;
	} else {
		struct socket* p = lun->queue;

		while(un_of(p)->next != NULL) p = un_of(p)->next;
		un_of(p)->next = server;
	}

	lun->qlen++;

	spinlock_unlock_irqrestore(&lun->lock, flags);

	flags	      = spinlock_lock_irqsave(&un->lock);
	un->peer      = server;
	socket_ref(server);
	un->state     = UN_CONNECTED;
	spinlock_unlock_irqrestore(&un->lock, flags);

	waiter_wakeup(&lun->rwait);
	selwakeup(&lun->sel_read);
	socket_release(listener);

	return 0;

fail:
	flags	  = spinlock_lock_irqsave(&un->lock);
	un->state = un->bound ? UN_BOUND : UN_UNBOUND;
	spinlock_unlock_irqrestore(&un->lock, flags);

	return error;
}

static int un_accept(struct socket* so, struct socket** result, int nonblock) {
	struct unpcb* un    = un_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&un->lock);

	if(un->state != UN_LISTENING) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EINVAL;
	}

	while(un->queue == NULL) {
		if(un->closed) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return EINVAL;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return EWOULDBLOCK;
		}

		waiter_sleep(&un->rwait, &un->lock, flags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return EINTR;
		}
	}

	*result	  = un->queue;
	un->queue = un_of(*result)->next;
	un_of(*result)->next = NULL;
	un->qlen--;

	spinlock_unlock_irqrestore(&un->lock, flags);

	return 0;
}

static int un_socketpair(struct socket* so1, struct socket* so2) {
	struct unpcb* un1 = un_of(so1);
	struct unpcb* un2 = un_of(so2);

	un1->state = UN_CONNECTED;
	un1->peer  = so2;
	socket_ref(so2);

	un2->state = UN_CONNECTED;
	un2->peer  = so1;
	socket_ref(so1);

	return 0;
}

static int un_recv(struct socket* so, struct uio* uio, int nonblock) {
	struct unpcb* un    = un_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&un->lock);
	int	      error = 0;

	if(un->state != UN_CONNECTED) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return ENOTCONN;
	}

	while(un->count == 0) {
		if(un->shut_rd || un->rd_eof || un->closed) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return EWOULDBLOCK;
		}

		waiter_sleep(&un->rwait, &un->lock, flags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&un->lock, flags);
			return EINTR;
		}
	}

	if(un->shut_rd) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return 0;
	}

	while(un->count > 0 && uio->uio_resid > 0) {
		size_t n   = un->count;
		size_t seg = UN_BUFSIZE - un->head;

		if(n > uio->uio_resid) n = uio->uio_resid;
		if(seg > n) seg = n;

		error = uiomove(un->buf + un->head, seg, uio);

		un->head  = (un->head + seg) % UN_BUFSIZE;
		un->count -= seg;

		if(error != 0) break;
	}

	spinlock_unlock_irqrestore(&un->lock, flags);

	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_write);

	return error;
}

static int un_send(struct socket* so, struct uio* uio, int nonblock) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	struct unpcb*  pun;
	size_t	       total = uio->uio_resid;
	intr_flags_t   flags;
	int	       error = 0;

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->state != UN_CONNECTED) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return ENOTCONN;
	}

	if(un->shut_wr || un->wr_broken || un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return EPIPE;
	}

	peer = un->peer;
	socket_ref(peer);

	spinlock_unlock_irqrestore(&un->lock, flags);

	pun = un_of(peer);

	while(uio->uio_resid > 0) {
		flags = spinlock_lock_irqsave(&pun->lock);

		while(pun->count == UN_BUFSIZE) {
			if(pun->closed || pun->shut_rd) {
				spinlock_unlock_irqrestore(&pun->lock, flags);
				socket_release(peer);
				return EPIPE;
			}

			if(nonblock) {
				spinlock_unlock_irqrestore(&pun->lock, flags);
				socket_release(peer);
				return uio->uio_resid == total ? EWOULDBLOCK : 0;
			}

			waiter_sleep(&pun->wwait, &pun->lock, flags);

			if(uio->uio_resid == total && signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&pun->lock, flags);
				socket_release(peer);
				return EINTR;
			}
		}

		if(pun->closed || pun->shut_rd) {
			spinlock_unlock_irqrestore(&pun->lock, flags);
			socket_release(peer);
			return EPIPE;
		}

		while(pun->count < UN_BUFSIZE && uio->uio_resid > 0) {
			size_t n   = UN_BUFSIZE - pun->count;
			size_t seg = UN_BUFSIZE - pun->tail;

			if(n > uio->uio_resid) n = uio->uio_resid;
			if(seg > n) seg = n;

			error = uiomove(pun->buf + pun->tail, seg, uio);

			pun->tail   = (pun->tail + seg) % UN_BUFSIZE;
			pun->count += seg;

			if(error != 0) break;
		}

		spinlock_unlock_irqrestore(&pun->lock, flags);

		waiter_wakeup(&pun->rwait);
		selwakeup(&pun->sel_read);

		if(error != 0) break;
	}

	socket_release(peer);

	return error;
}

static int un_shutdown(struct socket* so, int how) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	intr_flags_t   flags;

	if(how != SHUT_RD && how != SHUT_WR && how != SHUT_RDWR) return EINVAL;

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->state != UN_CONNECTED || un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return ENOTCONN;
	}

	if(how == SHUT_RD || how == SHUT_RDWR) {
		un->shut_rd = 1;
		un->count   = 0;
		un->head    = un->tail;
	}

	if(how == SHUT_WR || how == SHUT_RDWR) un->shut_wr = 1;

	peer = un->peer;
	if(peer != NULL) socket_ref(peer);

	spinlock_unlock_irqrestore(&un->lock, flags);

	waiter_wakeup(&un->rwait);
	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_read);
	selwakeup(&un->sel_write);

	if(peer != NULL) {
		un_wake_peer(peer, how == SHUT_WR || how == SHUT_RDWR, how == SHUT_RD || how == SHUT_RDWR);
		socket_release(peer);
	}

	return 0;
}

static void un_detach(struct socket* so) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	struct socket* queue;
	intr_flags_t   flags = spinlock_lock_irqsave(&un->lock);

	if(un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return;
	}

	un->closed = 1;
	peer	   = un->peer;
	un->peer   = NULL;
	queue	   = un->queue;
	un->queue  = NULL;
	un->qlen   = 0;

	spinlock_unlock_irqrestore(&un->lock, flags);

	if(un->registered) un_unregister(so);

	waiter_wakeup(&un->rwait);
	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_read);
	selwakeup(&un->sel_write);

	while(queue != NULL) {
		struct socket* next = un_of(queue)->next;

		un_of(queue)->next = NULL;
		socket_close(queue);
		queue = next;
	}

	if(peer != NULL) {
		un_wake_peer(peer, 1, 1);
		socket_release(peer);
	}
}

static int un_poll(struct socket* so, int events) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	intr_flags_t   flags;
	int	       ready = 0;

	flags = spinlock_lock_irqsave(&un->lock);

	if(events & SEL_READ) {
		if(un->count > 0 || un->rd_eof || un->shut_rd || un->closed) ready |= SEL_READ;
		if(un->state == UN_LISTENING && un->queue != NULL) ready |= SEL_READ;
	}

	peer = un->peer;
	if(peer != NULL) socket_ref(peer);

	if((events & SEL_WRITE) && un->state == UN_CONNECTED && (un->wr_broken || un->shut_wr)) ready |= SEL_WRITE;

	spinlock_unlock_irqrestore(&un->lock, flags);

	if((events & SEL_WRITE) && peer != NULL) {
		struct unpcb* pun = un_of(peer);

		flags = spinlock_lock_irqsave(&pun->lock);
		if(pun->count < UN_BUFSIZE || pun->closed || pun->shut_rd) ready |= SEL_WRITE;
		spinlock_unlock_irqrestore(&pun->lock, flags);
	}

	if(peer != NULL) socket_release(peer);

	return ready;
}

static struct selinfo* un_selinfo(struct socket* so, int write) {
	struct unpcb* un = un_of(so);

	struct selinfo* si;
	intr_flags_t	flags;

	if(!write) return &un->sel_read;

	flags = spinlock_lock_irqsave(&un->lock);
	si    = un->peer != NULL ? &un_of(un->peer)->sel_write : &un->sel_write;
	spinlock_unlock_irqrestore(&un->lock, flags);

	return si;
}

static int un_sockname(struct socket* so, struct sockaddr* addr, int* len, int peer) {
	struct unpcb*	   un = un_of(so);
	struct sockaddr_un sun;
	int		   full;
	int		   n;
	intr_flags_t	   flags;

	memset(&sun, 0, sizeof(sun));
	sun.sun_family = AF_UNIX;

	if(peer) {
		struct socket* p;

		flags = spinlock_lock_irqsave(&un->lock);
		p     = un->peer;
		if(p != NULL) socket_ref(p);
		spinlock_unlock_irqrestore(&un->lock, flags);

		if(p == NULL) return ENOTCONN;

		flags = spinlock_lock_irqsave(&un_of(p)->lock);
		if(un_of(p)->bound) strcpy(sun.sun_path, un_of(p)->path);
		spinlock_unlock_irqrestore(&un_of(p)->lock, flags);

		socket_release(p);
	} else {
		flags = spinlock_lock_irqsave(&un->lock);
		if(un->bound) strcpy(sun.sun_path, un->path);
		spinlock_unlock_irqrestore(&un->lock, flags);
	}

	full = sun.sun_path[0] != '\0' ? 2 + (int)strlen(sun.sun_path) + 1 : 2;
	sun.sun_len = (unsigned char)full;

	n = *len;
	if(n > full) n = full;
	if(n > 0) memcpy(addr, &sun, (size_t)n);
	*len = full;

	return 0;
}

static int un_size(struct socket* so) {
	struct unpcb* un    = un_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&un->lock);
	int	      count = (int)un->count;

	spinlock_unlock_irqrestore(&un->lock, flags);

	return count;
}

static const struct sockops un_ops = {
	un_attach,
	un_bind,
	un_listen,
	un_accept,
	un_connect,
	un_socketpair,
	un_send,
	un_recv,
	un_shutdown,
	un_detach,
	un_poll,
	un_selinfo,
	un_sockname,
	un_size
};

int socket_create(int domain, int type, int protocol, struct socket** result) {
	struct socket* so;
	int	       error;

	if(domain != AF_UNIX) return EAFNOSUPPORT;

	so = malloc(sizeof(*so));
	if(so == NULL) return ENOMEM;

	memset(so, 0, sizeof(*so));
	so->ops	   = &un_ops;
	so->domain = domain;
	so->type   = type;
	so->ref	   = 1;

	error = so->ops->attach(so, type, protocol);
	if(error != 0) {
		free(so);
		return error;
	}

	*result = so;

	return 0;
}
