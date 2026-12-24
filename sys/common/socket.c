#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/mbuf.h>
#include <sys/un.h>
#include <sys/file.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/errno.h>
#include <sys/spinlock.h>
#include <sys/uio.h>
#include <sys/waiter.h>
#include <sys/inet_glue.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define UN_BUFSIZE	16384
#define UN_PATHMAX	108
#define UN_DGRAM_MAX	4096
#define UN_DGRAM_QMAX	16
#define UN_DGRAM_QBYTES 16384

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
	struct sockbuf rcv;
	unsigned int   send_reserved;
	unsigned int   dg_count;
	char	       path[UN_PATHMAX];
	int	       bound;
	int	       registered;
	struct socket* reg_next;
	struct socket* queue;
	struct socket* next;
	unsigned int   qlen;
	unsigned int   backlog;
};

static int un_is_dgram(struct socket* so) {
	return so->type == SOCK_DGRAM;
}

static void un_fill_addr(const char* path, int bound, struct sockaddr* addr, int* addrlen) {
	struct sockaddr_un sun;
	int		   full;
	int		   n;

	if(addr == NULL || addrlen == NULL) return;

	memset(&sun, 0, sizeof(sun));
	sun.sun_family = AF_UNIX;
	if(bound) strcpy(sun.sun_path, path);

	full	    = sun.sun_path[0] != '\0' ? 2 + (int)strlen(sun.sun_path) + 1 : 2;
	sun.sun_len = (unsigned char)full;

	n = *addrlen;
	if(n > full) n = full;
	if(n > 0) memcpy(addr, &sun, (size_t)n);
	*addrlen = full;
}

static void un_free_records(struct mbuf* m) {
	while(m != NULL) {
		struct mbuf* next = m->m_nextpkt;

		m->m_nextpkt = NULL;
		m_freem(m);
		m = next;
	}
}

static int un_chain_from_uio(struct uio* uio, size_t n, struct mbuf** result) {
	struct mbuf*  head  = NULL;
	struct mbuf** tail  = &head;
	size_t	      resid = uio->uio_resid;

	*result = NULL;

	while(n > 0) {
		struct mbuf* m;
		size_t	     seg;
		size_t	     before;
		int	     error;

		m = head == NULL ? m_gethdr(M_DONTWAIT, MT_DATA) : m_get(M_DONTWAIT, MT_DATA);
		if(m == NULL) {
			*result = head;
			return ENOBUFS;
		}

		seg = n;
		if(seg > (size_t)MHLEN) {
			if(!m_clget(m, M_DONTWAIT)) {
				m_free(m);
				*result = head;
				return ENOBUFS;
			}
			if(seg > MCLBYTES) seg = MCLBYTES;
		}

		before	 = uio->uio_resid;
		error	 = uiomove(m->m_data, seg, uio);
		m->m_len = (int)(before - uio->uio_resid);
		n -= (size_t)m->m_len;

		if(m->m_len == 0) {
			m_free(m);
		} else {
			*tail = m;
			tail  = &m->m_next;
		}

		if(error != 0) {
			*result = head;
			return error;
		}

		if(uio->uio_resid == resid) break; /* no progress */
		resid = uio->uio_resid;
	}

	if(head != NULL) head->m_pkthdr.len = 0; /* sbappend accounts */

	*result = head;

	return 0;
}

static spinlock_t     un_reg_lock;
static struct socket* un_registry;
static spinlock_t     sock_ref_lock;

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

	if(type != SOCK_STREAM && type != SOCK_DGRAM) return ESOCKTNOSUPPORT;
	if(protocol != 0) return EPROTONOSUPPORT;

	un = malloc(sizeof(*un));
	if(un == NULL) return ENOMEM;

	memset(un, 0, sizeof(*un));
	spinlock_init(&un->lock);
	waiter_init(&un->rwait);
	waiter_init(&un->wwait);
	un->state = UN_UNBOUND;
	sbreserve(&un->rcv, type == SOCK_DGRAM ? UN_DGRAM_QBYTES : UN_BUFSIZE);

	so->data = un;

	return 0;
}

static int un_parse_path(const struct sockaddr* addr, int len, char* out) {
	const struct sockaddr_un* un = (const struct sockaddr_un*)addr;
	char			  path[108];
	int			  i;

	if(len < 2) return EINVAL;
	if(un->sun_family != AF_UNIX) return EAFNOSUPPORT;

	for(i = 0; i < len - 2 && i < (int)sizeof(path) - 1; i++) {
		path[i] = un->sun_path[i];
		if(path[i] == '\0') break;
	}
	path[i] = '\0';

	if(i >= (int)sizeof(path) - 1 && len - 2 > i &&
	   un->sun_path[i] != '\0')
		return ENAMETOOLONG;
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

	un->reg_next   = un_registry;
	un_registry    = so;
	un->registered = 1;

	spinlock_unlock(&un_reg_lock);
	spinlock_unlock_irqrestore(&un->lock, flags);

	return 0;
}

static void un_unregister(struct socket* so) {
	struct unpcb*	un = un_of(so);
	struct socket** pp;
	intr_flags_t	flags = spinlock_lock_irqsave(&un_reg_lock);

	for(pp = &un_registry; *pp != NULL; pp = &un_of(*pp)->reg_next) {
		if(*pp == so) {
			*pp	       = un->reg_next;
			un->reg_next   = NULL;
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

	if(p != NULL) socket_ref(p);

	spinlock_unlock_irqrestore(&un_reg_lock, flags);

	if(p == NULL) return ENOENT;

	un_unregister(p);
	socket_release(p);

	return 0;
}

static struct socket* un_lookup(const char* path) {
	struct socket* p;
	intr_flags_t   flags = spinlock_lock_irqsave(&un_reg_lock);

	for(p = un_registry; p != NULL; p = un_of(p)->reg_next) {
		if(strcmp(un_of(p)->path, path) == 0) break;
	}

	if(p != NULL) socket_ref(p);

	spinlock_unlock_irqrestore(&un_reg_lock, flags);

	return p;
}

static int un_listen(struct socket* so, int backlog) {
	struct unpcb* un = un_of(so);
	intr_flags_t  flags;
	int	      error = 0;

	if(un_is_dgram(so)) return EOPNOTSUPP;

	flags = spinlock_lock_irqsave(&un->lock);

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

static int un_connect_dgram(struct socket* so, const struct sockaddr* addr, int len) {
	struct unpcb*  un = un_of(so);
	char	       path[UN_PATHMAX];
	struct socket* dest;
	struct socket* old;
	intr_flags_t   flags;
	int	       error;

	if(len >= 2 && addr->sa_family == AF_UNSPEC) {
		flags	      = spinlock_lock_irqsave(&un->lock);
		old	      = un->peer;
		un->peer      = NULL;
		un->rd_eof    = 0;
		un->wr_broken = 0;
		if(!un->closed) un->state = un->bound ? UN_BOUND : UN_UNBOUND;
		spinlock_unlock_irqrestore(&un->lock, flags);

		if(old != NULL) socket_release(old);

		return 0;
	}

	error = un_parse_path(addr, len, path);
	if(error != 0) return error;

	dest = un_lookup(path);
	if(dest == NULL) return ECONNREFUSED;

	if(!un_is_dgram(dest)) {
		socket_release(dest);
		return EPROTOTYPE;
	}

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		socket_release(dest);
		return EINVAL;
	}

	old	      = un->peer;
	un->peer      = dest;
	un->state     = UN_CONNECTED;
	un->rd_eof    = 0;
	un->wr_broken = 0;

	spinlock_unlock_irqrestore(&un->lock, flags);

	if(old != NULL) socket_release(old);

	return 0;
}

static int un_connect(struct socket* so, const struct sockaddr* addr, int len, int nonblock) {
	struct unpcb*  un = un_of(so);
	char	       path[UN_PATHMAX];
	struct socket* listener;
	struct socket* server;
	struct unpcb*  lun;
	struct unpcb*  sun;
	intr_flags_t   flags;
	int	       error;

	if(un_is_dgram(so)) return un_connect_dgram(so, addr, len);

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

	sun	   = un_of(server);
	sun->state = UN_CONNECTED;
	sun->bound = lun->bound;
	strcpy(sun->path, lun->path);
	sun->peer = so;
	socket_ref(so);
	sun->next = NULL;

	if(lun->queue == NULL) {
		lun->queue = server;
	} else {
		struct socket* p = lun->queue;

		while(un_of(p)->next != NULL) p = un_of(p)->next;
		un_of(p)->next = server;
	}

	lun->qlen++;

	spinlock_unlock_irqrestore(&lun->lock, flags);

	flags	 = spinlock_lock_irqsave(&un->lock);
	un->peer = server;
	socket_ref(server);
	un->state = UN_CONNECTED;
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
	struct unpcb* un = un_of(so);
	intr_flags_t  flags;

	if(un_is_dgram(so)) return EOPNOTSUPP;

	flags = spinlock_lock_irqsave(&un->lock);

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

	*result		     = un->queue;
	un->queue	     = un_of(*result)->next;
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

static void un_peer_addr(struct socket* so, struct sockaddr* addr, int* addrlen) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	char	       path[UN_PATHMAX];
	int	       bound = 0;
	intr_flags_t   flags;

	if(addr == NULL || addrlen == NULL) return;

	flags = spinlock_lock_irqsave(&un->lock);
	peer  = un->peer;
	if(peer != NULL) socket_ref(peer);
	spinlock_unlock_irqrestore(&un->lock, flags);

	path[0] = '\0';

	if(peer != NULL) {
		flags = spinlock_lock_irqsave(&un_of(peer)->lock);
		bound = un_of(peer)->bound;
		if(bound) strcpy(path, un_of(peer)->path);
		spinlock_unlock_irqrestore(&un_of(peer)->lock, flags);
		socket_release(peer);
	}

	un_fill_addr(path, bound, addr, addrlen);
}

static struct mbuf* un_detach_bytes(struct unpcb* un, size_t resid, size_t* detached) {
	struct mbuf*  head = NULL;
	struct mbuf** tail = &head;
	size_t	      left = resid;

	*detached = 0;
	while(un->rcv.sb_mb != NULL && left > 0) {
		struct mbuf* m	  = un->rcv.sb_mb;
		size_t	     take = (size_t)m->m_len;

		if(take > left) take = left;
		un->rcv.sb_mb = m->m_next;
		if(un->rcv.sb_mbtail == m) un->rcv.sb_mbtail = un->rcv.sb_mb;
		m->m_next    = NULL;
		m->m_nextpkt = NULL;
		un->rcv.sb_cc -= (u_int)m->m_len;
		*detached += take;
		left -= take;
		*tail = m;
		tail  = &m->m_next;
		if(take < (size_t)m->m_len) {
			break;
		}
	}
	if(un->rcv.sb_mb == NULL) {
		un->rcv.sb_mbtail = NULL;
		un->rcv.sb_cc	  = 0;
	}
	return head;
}

static void un_requeue(struct unpcb* un, struct mbuf* m, size_t bytes) {
	struct mbuf* tail = m;

	(void)bytes;
	if(m == NULL) return;
	bytes = 0;
	while(tail != NULL) {
		bytes += (size_t)tail->m_len;
		if(tail->m_next == NULL) break;
		tail = tail->m_next;
	}
	tail->m_next  = un->rcv.sb_mb;
	un->rcv.sb_mb = m;
	if(un->rcv.sb_mbtail == NULL) un->rcv.sb_mbtail = tail;
	un->rcv.sb_cc += (u_int)bytes;
}

static int un_recv_stream(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen) {
	struct unpcb* un     = un_of(so);
	intr_flags_t  lflags = spinlock_lock_irqsave(&un->lock);
	struct mbuf*  m;
	struct mbuf*  chain;
	size_t	      detached = 0;
	size_t	      copied   = 0;
	int	      error    = 0;

	if(un->state != UN_CONNECTED) {
		spinlock_unlock_irqrestore(&un->lock, lflags);
		return ENOTCONN;
	}

	while(un->rcv.sb_cc == 0) {
		if(un->shut_rd || un->rd_eof || un->closed) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			un_peer_addr(so, addr, addrlen);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			return EWOULDBLOCK;
		}

		waiter_sleep(&un->rwait, &un->lock, lflags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			return EINTR;
		}
	}

	if(un->shut_rd) {
		spinlock_unlock_irqrestore(&un->lock, lflags);
		un_peer_addr(so, addr, addrlen);
		return 0;
	}

	chain = un_detach_bytes(un, uio->uio_resid, &detached);

	spinlock_unlock_irqrestore(&un->lock, lflags);

	for(m = chain; m != NULL && copied < detached; m = m->m_next) {
		size_t seg = (size_t)m->m_len;

		if(seg > detached - copied) seg = detached - copied;
		error = uiomove(m->m_data, seg, uio);
		if(error != 0) break;
		copied += seg;
	}

	if(flags & MSG_PEEK) {
		lflags = spinlock_lock_irqsave(&un->lock);
		if(un->closed || un->shut_rd) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			un_free_records(chain);
		} else {
			un_requeue(un, chain, detached);
			spinlock_unlock_irqrestore(&un->lock, lflags);
		}
		un_peer_addr(so, addr, addrlen);
		return error;
	}

	{
		struct mbuf* rest	= NULL;
		size_t	     rest_bytes = 0;
		size_t	     seen	= 0;

		m = chain;
		while(m != NULL) {
			struct mbuf* next = m->m_next;
			size_t	     seg  = (size_t)m->m_len;

			if(seen + seg <= copied) {
				m->m_next = NULL;
				m_free(m);
			} else {
				size_t used = copied > seen ? copied - seen : 0;

				m->m_data += used;
				m->m_len -= (int)used;
				rest	   = m;
				rest_bytes = detached - copied;
				break;
			}
			seen += seg;
			m = next;
		}
		if(rest != NULL) {
			lflags = spinlock_lock_irqsave(&un->lock);
			if(un->closed || un->shut_rd) {
				spinlock_unlock_irqrestore(&un->lock, lflags);
				un_free_records(rest);
			} else {
				un_requeue(un, rest, rest_bytes);
				spinlock_unlock_irqrestore(&un->lock, lflags);
			}
		}
	}

	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_write);

	un_peer_addr(so, addr, addrlen);

	return error;
}

static int un_recv_dgram(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	struct unpcb*	    un = un_of(so);
	struct mbuf*	    m;
	struct mbuf*	    data;
	struct sockaddr_un* sun;
	intr_flags_t	    lflags = spinlock_lock_irqsave(&un->lock);
	int		    error  = 0;

	while(un->rcv.sb_mb == NULL) {
		if(un->shut_rd || un->rd_eof || un->closed) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			un_fill_addr("", 0, addr, addrlen);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			return EWOULDBLOCK;
		}

		waiter_sleep(&un->rwait, &un->lock, lflags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&un->lock, lflags);
			return EINTR;
		}
	}

	m    = un->rcv.sb_mb;
	sun  = mtod(m, struct sockaddr_un*);
	data = m->m_next;

	if(msgflags != NULL && (size_t)m->m_pkthdr.len > uio->uio_resid) *msgflags |= MSG_TRUNC;

	un_fill_addr(sun->sun_path, sun->sun_path[0] != '\0', addr, addrlen);

	if(flags & MSG_PEEK) {
		m = sbdetachrecord(&un->rcv);
		spinlock_unlock_irqrestore(&un->lock, lflags);

		for(data = m->m_next; data != NULL && uio->uio_resid > 0; data = data->m_next) {
			error = uiomove(data->m_data, (size_t)data->m_len, uio);
			if(error != 0) break;
		}

		lflags = spinlock_lock_irqsave(&un->lock);
		if(un->closed || un->shut_rd) {
			un->dg_count--;
			spinlock_unlock_irqrestore(&un->lock, lflags);
			m_freem(m);
		} else {
			sbprependrecord(&un->rcv, m);
			spinlock_unlock_irqrestore(&un->lock, lflags);
		}
		return error;
	}

	m = sbdetachrecord(&un->rcv);
	un->dg_count--;

	spinlock_unlock_irqrestore(&un->lock, lflags);

	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_write);

	for(data = m->m_next; data != NULL && uio->uio_resid > 0; data = data->m_next) {
		error = uiomove(data->m_data, (size_t)data->m_len, uio);
		if(error != 0) break;
	}

	m_freem(m);

	return error;
}

static int un_recv(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	if(flags & ~(MSG_PEEK | MSG_DONTWAIT)) return EOPNOTSUPP;
	if(flags & MSG_DONTWAIT) nonblock = 1;
	if(msgflags != NULL) *msgflags = 0;

	if(un_is_dgram(so)) return un_recv_dgram(so, uio, nonblock, flags, addr, addrlen, msgflags);

	return un_recv_stream(so, uio, nonblock, flags, addr, addrlen);
}

static int un_send_stream(struct socket* so, struct uio* uio, int nonblock) {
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
		struct mbuf* m;
		size_t	     n;
		size_t	     before;
		size_t	     req;

		flags = spinlock_lock_irqsave(&pun->lock);

		while(pun->rcv.sb_cc + pun->send_reserved >= pun->rcv.sb_hiwat) {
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

		n = pun->rcv.sb_hiwat - pun->rcv.sb_cc - pun->send_reserved;
		if(n > uio->uio_resid) n = uio->uio_resid;
		req = n;
		pun->send_reserved += (unsigned int)req;

		spinlock_unlock_irqrestore(&pun->lock, flags);

		before = uio->uio_resid;
		error  = un_chain_from_uio(uio, n, &m);
		n      = before - uio->uio_resid;

		flags = spinlock_lock_irqsave(&pun->lock);
		pun->send_reserved -= (unsigned int)req;
		if(error != 0 && m == NULL) {
			spinlock_unlock_irqrestore(&pun->lock, flags);
			waiter_wakeup(&pun->wwait);
			break;
		}
		if(pun->closed || pun->shut_rd) {
			spinlock_unlock_irqrestore(&pun->lock, flags);
			un_free_records(m);
			waiter_wakeup(&pun->wwait);
			if(error == 0) error = EPIPE;
			break;
		}
		sbappend(&pun->rcv, m);
		spinlock_unlock_irqrestore(&pun->lock, flags);

		waiter_wakeup(&pun->rwait);
		selwakeup(&pun->sel_read);
		waiter_wakeup(&pun->wwait);

		if(error != 0) break;
		if(n == 0) break;
	}

	socket_release(peer);

	return error;
}

static int un_send_dgram(struct socket* so, struct uio* uio, int nonblock, const struct sockaddr* addr, int addrlen) {
	struct unpcb*	    un	 = un_of(so);
	struct socket*	    dest = NULL;
	struct unpcb*	    pun;
	struct mbuf*	    m;
	struct mbuf*	    data;
	struct sockaddr_un* sun;
	char		    path[UN_PATHMAX];
	char		    from[UN_PATHMAX];
	int		    from_bound;
	size_t		    total = uio->uio_resid;
	intr_flags_t	    lflags;
	int		    error;

	if(total > UN_DGRAM_MAX) return EMSGSIZE;

	lflags = spinlock_lock_irqsave(&un->lock);

	if(un->closed || un->shut_wr) {
		spinlock_unlock_irqrestore(&un->lock, lflags);
		return EPIPE;
	}

	from_bound = un->bound;
	strcpy(from, un->path);

	if(addr == NULL && un->peer != NULL) {
		dest = un->peer;
		socket_ref(dest);
	}

	spinlock_unlock_irqrestore(&un->lock, lflags);

	if(addr != NULL) {
		error = un_parse_path(addr, addrlen, path);
		if(error != 0) return error;

		dest = un_lookup(path);
		if(dest == NULL) return ECONNREFUSED;

		if(!un_is_dgram(dest)) {
			socket_release(dest);
			return EPROTOTYPE;
		}
	}

	if(dest == NULL) return EDESTADDRREQ;

	m = m_gethdr(M_DONTWAIT, MT_SONAME);
	if(m == NULL) {
		socket_release(dest);
		return ENOBUFS;
	}

	sun = mtod(m, struct sockaddr_un*);
	memset(sun, 0, sizeof(*sun));
	sun->sun_family = AF_UNIX;
	if(from_bound) strcpy(sun->sun_path, from);
	sun->sun_len = (unsigned char)(from_bound ? 2 + (int)strlen(from) + 1 : 2);
	m->m_len     = sun->sun_len;

	error = un_chain_from_uio(uio, total, &data);
	if(error != 0) {
		uio->uio_resid = total;
		m_freem(data);
		m_free(m);
		socket_release(dest);
		return error;
	}

	m->m_next	= data;
	m->m_pkthdr.len = (int)total;

	pun    = un_of(dest);
	lflags = spinlock_lock_irqsave(&pun->lock);

	for(;;) {
		if(pun->closed || pun->shut_rd) {
			spinlock_unlock_irqrestore(&pun->lock, lflags);
			uio->uio_resid = total;
			m_freem(m);
			socket_release(dest);
			return ECONNREFUSED;
		}

		if(pun->peer != NULL && pun->peer != so) {
			spinlock_unlock_irqrestore(&pun->lock, lflags);
			uio->uio_resid = total;
			m_freem(m);
			socket_release(dest);
			return EPERM;
		}

		if(pun->dg_count < UN_DGRAM_QMAX && pun->rcv.sb_cc + total <= UN_DGRAM_QBYTES) break;

		if(nonblock) {
			spinlock_unlock_irqrestore(&pun->lock, lflags);
			uio->uio_resid = total;
			m_freem(m);
			socket_release(dest);
			return EWOULDBLOCK;
		}

		waiter_sleep(&pun->wwait, &pun->lock, lflags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&pun->lock, lflags);
			uio->uio_resid = total;
			m_freem(m);
			socket_release(dest);
			return EINTR;
		}
	}

	sbappendrecord(&pun->rcv, m);
	pun->dg_count++;

	spinlock_unlock_irqrestore(&pun->lock, lflags);

	waiter_wakeup(&pun->rwait);
	selwakeup(&pun->sel_read);

	socket_release(dest);

	return 0;
}

static int un_send(struct socket* so, struct uio* uio, int nonblock, int flags, const struct sockaddr* addr, int addrlen) {
	if(flags & ~MSG_DONTWAIT) return EOPNOTSUPP;
	if(flags & MSG_DONTWAIT) nonblock = 1;

	if(un_is_dgram(so)) return un_send_dgram(so, uio, nonblock, addr, addrlen);

	if(addr != NULL) {
		struct unpcb* un = un_of(so);
		int	      connected;
		intr_flags_t  lflags = spinlock_lock_irqsave(&un->lock);

		connected = un->state == UN_CONNECTED;
		spinlock_unlock_irqrestore(&un->lock, lflags);

		return connected ? EISCONN : ENOTCONN;
	}

	return un_send_stream(so, uio, nonblock);
}

static int un_shutdown(struct socket* so, int how) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	struct mbuf*   m = NULL;
	intr_flags_t   flags;

	if(how != SHUT_RD && how != SHUT_WR && how != SHUT_RDWR) return EINVAL;

	flags = spinlock_lock_irqsave(&un->lock);

	if(un->state != UN_CONNECTED || un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return ENOTCONN;
	}

	if(how == SHUT_RD || how == SHUT_RDWR) {
		un->shut_rd  = 1;
		m	     = sbdetach(&un->rcv);
		un->dg_count = 0;
	}

	if(how == SHUT_WR || how == SHUT_RDWR) un->shut_wr = 1;

	peer = un->peer;
	if(peer != NULL) socket_ref(peer);

	spinlock_unlock_irqrestore(&un->lock, flags);

	un_free_records(m);

	waiter_wakeup(&un->rwait);
	waiter_wakeup(&un->wwait);
	selwakeup(&un->sel_read);
	selwakeup(&un->sel_write);

	if(peer != NULL) {
		if(!un_is_dgram(so)) un_wake_peer(peer, how == SHUT_WR || how == SHUT_RDWR, how == SHUT_RD || how == SHUT_RDWR);
		socket_release(peer);
	}

	return 0;
}

static void un_detach(struct socket* so) {
	struct unpcb*  un = un_of(so);
	struct socket* peer;
	struct socket* queue;
	struct mbuf*   m;
	intr_flags_t   flags = spinlock_lock_irqsave(&un->lock);

	if(un->closed) {
		spinlock_unlock_irqrestore(&un->lock, flags);
		return;
	}

	un->closed   = 1;
	peer	     = un->peer;
	un->peer     = NULL;
	queue	     = un->queue;
	un->queue    = NULL;
	un->qlen     = 0;
	m	     = sbdetach(&un->rcv);
	un->dg_count = 0;

	spinlock_unlock_irqrestore(&un->lock, flags);

	if(un->registered) un_unregister(so);

	un_free_records(m);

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
		if(!un_is_dgram(so)) un_wake_peer(peer, 1, 1);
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
		if(un->rcv.sb_cc > 0 || un->rcv.sb_mb != NULL || un->rd_eof || un->shut_rd || un->closed) ready |= SEL_READ;
		if(un->state == UN_LISTENING && un->queue != NULL) ready |= SEL_READ;
	}

	peer = un->peer;
	if(peer != NULL) socket_ref(peer);

	if((events & SEL_WRITE) && un->state == UN_CONNECTED && (un->wr_broken || un->shut_wr)) ready |= SEL_WRITE;
	if((events & SEL_WRITE) && un_is_dgram(so) && peer == NULL && !un->closed && !un->shut_wr) ready |= SEL_WRITE;

	spinlock_unlock_irqrestore(&un->lock, flags);

	if((events & SEL_WRITE) && peer != NULL) {
		struct unpcb* pun = un_of(peer);

		flags = spinlock_lock_irqsave(&pun->lock);
		if(un_is_dgram(so)) {
			if(pun->dg_count < UN_DGRAM_QMAX && pun->rcv.sb_cc < UN_DGRAM_QBYTES) ready |= SEL_WRITE;
			if(pun->closed || pun->shut_rd) ready |= SEL_WRITE;
		} else if(pun->rcv.sb_cc + pun->send_reserved < pun->rcv.sb_hiwat || pun->closed || pun->shut_rd) {
			ready |= SEL_WRITE;
		}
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

	full	    = sun.sun_path[0] != '\0' ? 2 + (int)strlen(sun.sun_path) + 1 : 2;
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
	int	      count = (int)un->rcv.sb_cc;

	if(un_is_dgram(so) && un->rcv.sb_mb != NULL) count = un->rcv.sb_mb->m_pkthdr.len;

	spinlock_unlock_irqrestore(&un->lock, flags);

	return count;
}

static int un_sockopt(struct socket* so, int level, int name, void* val, int* len, int set) {
	struct unpcb* un = un_of(so);
	int	      v;
	intr_flags_t  flags;

	if(level != SOL_SOCKET) return ENOPROTOOPT;
	if(set) {
		if(*len < (int)sizeof(int)) return EINVAL;
		memcpy(&v, val, sizeof(v));
		switch(name) {
		case SO_RCVBUF:
			if(v < 256) v = 256;
			if(v > 262144) v = 262144;
			flags = spinlock_lock_irqsave(&un->lock);
			sbreserve(&un->rcv, (u_int)v);
			spinlock_unlock_irqrestore(&un->lock, flags);
			return 0;
		case SO_REUSEADDR:
		case SO_KEEPALIVE:
		case SO_BROADCAST:
		case SO_DONTROUTE:
		case SO_OOBINLINE:
			return 0; /* accepted, no effect on AF_UNIX */
		default:
			return ENOPROTOOPT;
		}
	}
	switch(name) {
	case SO_TYPE:
		v = so->type;
		break;
	case SO_ERROR:
		v = 0;
		break;
	case SO_RCVBUF:
		flags = spinlock_lock_irqsave(&un->lock);
		v     = (int)un->rcv.sb_hiwat;
		spinlock_unlock_irqrestore(&un->lock, flags);
		break;
	case SO_SNDBUF:
		v = UN_BUFSIZE;
		break;
	case SO_REUSEADDR:
	case SO_KEEPALIVE:
	case SO_BROADCAST:
	case SO_DONTROUTE:
	case SO_OOBINLINE:
		v = 0;
		break;
	default:
		return ENOPROTOOPT;
	}
	if(*len > (int)sizeof(int)) *len = sizeof(int);
	if(*len > 0) memcpy(val, &v, (size_t)*len);
	*len = sizeof(int);
	return 0;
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
    un_size,
    un_sockopt};

int socket_create(int domain, int type, int protocol, struct socket** result) {
	struct socket* so;
	int	       error;

	if(domain != AF_UNIX && domain != AF_INET) return EAFNOSUPPORT;

	so = malloc(sizeof(*so));
	if(so == NULL) return ENOMEM;

	memset(so, 0, sizeof(*so));
	so->ops	   = domain == AF_INET ? &inet_sockops : &un_ops;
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
