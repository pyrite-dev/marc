#include <sys/socket.h>
#include <sys/select.h>
#include <sys/spinlock.h>
#include <sys/sched.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/uio.h>
#include <sys/uaccess.h>
#include <sys/time.h>
#include <sys/sockio.h>

#include <net/if.h>
#include <net/if_arp.h>
#include <net/route.h>
#include <netinet/in.h>

#include <lwip/err.h>
#include <lwip/etharp.h>
#include <lwip/ip.h>
#include <lwip/ip4_addr.h>
#include <lwip/netif.h>
#include <lwip/pbuf.h>
#include <lwip/raw.h>
#include <lwip/tcp.h>
#include <lwip/udp.h>

#include "lwip_glue.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define INET_FREE	0
#define INET_BOUND	1
#define INET_LISTEN	2
#define INET_CONNECTING 3
#define INET_CONNECTED	4

#define INET_RX_PBUF 1600
#define INET_TCP_CHUNK 1460
#define INET_MAX_UDP 65507

struct inet_socket {
	struct socket* so;

	int type;
	int protocol;
	int state;
	int err;
	int eof;
	int connected;

	struct tcp_pcb* tcp;
	struct udp_pcb* udp;
	struct raw_pcb* raw;

	struct inet_socket* next;
	int listening;

	ip_addr_t laddr;
	ip_addr_t raddr;
	u16_t	  lport;
	u16_t	  rport;

	spinlock_t lock;

	struct pbuf* rx_head;
	struct pbuf* rx_tail;
	u16_t	     rx_offset;
	struct sockaddr_in rx_from;
	int		   rx_from_valid;

	struct inet_socket* accept_head;
	struct inet_socket* accept_tail;

	struct selinfo sel_read;
	struct selinfo sel_write;

	int so_debug;
	int so_reuseaddr;
	int so_keepalive;
	int so_dontroute;
	int so_broadcast;
	int so_rcvbuf;
	int so_sndbuf;
	int so_linger;
	int so_linger_on;
	int tcp_nodelay;
};

static int inet_err(err_t err) {
	switch(err) {
	case ERR_OK:
		return 0;
	case ERR_MEM:
		return ENOMEM;
	case ERR_BUF:
		return ENOBUFS;
	case ERR_TIMEOUT:
		return ETIMEDOUT;
	case ERR_RTE:
		return ENETUNREACH;
	case ERR_INPROGRESS:
		return EINPROGRESS;
	case ERR_VAL:
		return EINVAL;
	case ERR_WOULDBLOCK:
		return EWOULDBLOCK;
	case ERR_USE:
		return EADDRINUSE;
	case ERR_ALREADY:
		return EALREADY;
	case ERR_ISCONN:
		return EISCONN;
	case ERR_CONN:
		return ENOTCONN;
	case ERR_IF:
		return EIO;
	case ERR_ABRT:
		return ECONNABORTED;
	case ERR_RST:
		return ECONNRESET;
	case ERR_CLSD:
		return ECONNRESET;
	default:
		return EIO;
	}
}

static void inet_sleep(void) {
	unsigned long delay = ticktime(10);

	if(delay == 0) delay = 1;

	sched_sleep_until(ticks + delay);
}

static struct inet_socket* inet_alloc_ins(int type, int protocol) {
	struct inet_socket* ins = malloc(sizeof(*ins));

	if(ins == NULL) return NULL;

	memset(ins, 0, sizeof(*ins));

	ins->type     = type;
	ins->protocol = protocol;
	ins->state    = INET_FREE;

	spinlock_init(&ins->lock);

	return ins;
}

static struct socket* inet_wrap_ins(struct inet_socket* ins) {
	struct socket* so = malloc(sizeof(*so));

	if(so == NULL) return NULL;

	memset(so, 0, sizeof(*so));

	so->ops	   = &inet_ops;
	so->domain = AF_INET;
	so->type   = ins->type;
	so->ref	   = 1;
	so->data   = ins;

	ins->so = so;

	return so;
}

static int inet_addr_from_sockaddr(const struct sockaddr* addr, int len, ip_addr_t* ip, u16_t* port) {
	struct sockaddr_in sin;

	if(addr == NULL || len < (int)sizeof(sin)) return EINVAL;

	memcpy(&sin, addr, sizeof(sin));

	if(sin.sin_family != AF_INET) return EAFNOSUPPORT;

	if(ip != NULL) ip_addr_set_ip4_u32(ip, sin.sin_addr.s_addr);
	if(port != NULL) *port = ntohs(sin.sin_port);

	return 0;
}

static void inet_fill_sockaddr(struct sockaddr* addr, int* len, const ip_addr_t* ip, u16_t port, int peer) {
	struct sockaddr_in sin;
	int		   n;

	(void)peer;

	memset(&sin, 0, sizeof(sin));

	sin.sin_len	 = sizeof(sin);
	sin.sin_family	 = AF_INET;
	sin.sin_port	 = htons(port);
	sin.sin_addr.s_addr = ip != NULL ? ip_addr_get_ip4_u32(ip) : 0;

	n = *len < (int)sizeof(sin) ? *len : (int)sizeof(sin);
	memcpy(addr, &sin, n);
	*len = sizeof(sin);
}

static void inet_rx_from(struct inet_socket* ins, const ip_addr_t* addr, u16_t port) {
	memset(&ins->rx_from, 0, sizeof(ins->rx_from));
	ins->rx_from.sin_len	= sizeof(ins->rx_from);
	ins->rx_from.sin_family = AF_INET;
	ins->rx_from.sin_port	= htons(port);
	ins->rx_from.sin_addr.s_addr = addr != NULL ? ip_addr_get_ip4_u32(addr) : 0;
	ins->rx_from_valid = 1;
}

static struct pbuf* inet_pbuf_flatten(struct pbuf* p) {
	struct pbuf* q;

	if(p == NULL) return NULL;

	q = pbuf_coalesce(p, PBUF_RAW);
	if(q == NULL) {
		pbuf_free(p);
		return NULL;
	}

	if(q->next != NULL) {
		pbuf_free(q);
		return NULL;
	}

	q->next = NULL;

	return q;
}

static err_t inet_tcp_recv(void* arg, struct tcp_pcb* pcb, struct pbuf* p, err_t err) {
	struct inet_socket* ins = arg;

	(void)pcb;

	if(err != ERR_OK) {
		if(p != NULL) pbuf_free(p);

		spinlock_lock(&ins->lock);
		ins->err = inet_err(err);
		spinlock_unlock(&ins->lock);

		selwakeup(&ins->sel_read);
		selwakeup(&ins->sel_write);

		return ERR_OK;
	}

	if(p == NULL) {
		spinlock_lock(&ins->lock);
		ins->eof = 1;
		spinlock_unlock(&ins->lock);

		selwakeup(&ins->sel_read);

		return ERR_OK;
	}

	p = inet_pbuf_flatten(p);
	if(p == NULL) {
		spinlock_lock(&ins->lock);
		ins->err = ENOMEM;
		spinlock_unlock(&ins->lock);
		selwakeup(&ins->sel_read);
		return ERR_OK;
	}

	spinlock_lock(&ins->lock);

	if(ins->rx_tail != NULL)
		ins->rx_tail->next = p;
	else
		ins->rx_head = p;

	ins->rx_tail = p;

	spinlock_unlock(&ins->lock);

	selwakeup(&ins->sel_read);

	return ERR_OK;
}

static err_t inet_tcp_sent(void* arg, struct tcp_pcb* pcb, u16_t len) {
	struct inet_socket* ins = arg;

	(void)pcb;
	(void)len;

	selwakeup(&ins->sel_write);

	return ERR_OK;
}

static void inet_tcp_err(void* arg, err_t err) {
	struct inet_socket* ins = arg;

	spinlock_lock(&ins->lock);

	ins->err = inet_err(err);
	ins->tcp = NULL;

	spinlock_unlock(&ins->lock);

	selwakeup(&ins->sel_read);
	selwakeup(&ins->sel_write);
}

static err_t inet_tcp_accept(void* arg, struct tcp_pcb* pcb, err_t err) {
	struct inet_socket* listener = arg;
	struct inet_socket* acc;

	if(err != ERR_OK || pcb == NULL) {
		spinlock_lock(&listener->lock);
		listener->err = inet_err(err);
		spinlock_unlock(&listener->lock);

		selwakeup(&listener->sel_read);

		return ERR_OK;
	}

	acc = inet_alloc_ins(SOCK_STREAM, IPPROTO_TCP);
	if(acc == NULL) {
		tcp_abort(pcb);
		return ERR_MEM;
	}

	acc->tcp	  = pcb;
	acc->state	  = INET_CONNECTED;
	acc->connected	  = 1;
	acc->laddr	  = pcb->local_ip;
	acc->raddr	  = pcb->remote_ip;
	acc->lport	  = pcb->local_port;
	acc->rport	  = pcb->remote_port;

	tcp_arg(pcb, acc);
	tcp_recv(pcb, inet_tcp_recv);
	tcp_sent(pcb, inet_tcp_sent);
	tcp_err(pcb, inet_tcp_err);

	spinlock_lock(&listener->lock);

	acc->next = NULL;
	if(listener->accept_tail != NULL)
		listener->accept_tail->next = acc;
	else
		listener->accept_head = acc;

	listener->accept_tail = acc;

	spinlock_unlock(&listener->lock);

	selwakeup(&listener->sel_read);

	return ERR_OK;
}

static void inet_udp_recv(void* arg, struct udp_pcb* pcb, struct pbuf* p, const ip_addr_t* addr, u16_t port) {
	struct inet_socket* ins = arg;

	(void)pcb;

	if(p == NULL) return;

	p = inet_pbuf_flatten(p);
	if(p == NULL) return;

	spinlock_lock(&ins->lock);

	inet_rx_from(ins, addr, port);

	if(ins->rx_tail != NULL)
		ins->rx_tail->next = p;
	else
		ins->rx_head = p;

	ins->rx_tail = p;

	spinlock_unlock(&ins->lock);

	selwakeup(&ins->sel_read);
}

static u8_t inet_raw_recv(void* arg, struct raw_pcb* pcb, struct pbuf* p, const ip_addr_t* addr) {
	struct inet_socket* ins = arg;

	(void)pcb;

	if(p == NULL) return 0;

	p = inet_pbuf_flatten(p);
	if(p == NULL) return 0;

	spinlock_lock(&ins->lock);

	inet_rx_from(ins, addr, 0);

	if(ins->rx_tail != NULL)
		ins->rx_tail->next = p;
	else
		ins->rx_head = p;

	ins->rx_tail = p;

	spinlock_unlock(&ins->lock);

	selwakeup(&ins->sel_read);

	return 1;
}

static err_t inet_connect_cb(void* arg, struct tcp_pcb* pcb, err_t err) {
	struct inet_socket* ins = arg;

	spinlock_lock(&ins->lock);

	if(err == ERR_OK) {
		ins->state     = INET_CONNECTED;
		ins->connected = 1;
		ins->laddr     = pcb->local_ip;
		ins->raddr     = pcb->remote_ip;
		ins->lport     = pcb->local_port;
		ins->rport     = pcb->remote_port;
	} else {
		ins->err = inet_err(err);
	}

	spinlock_unlock(&ins->lock);

	selwakeup(&ins->sel_write);
	selwakeup(&ins->sel_read);

	return ERR_OK;
}

static int inet_attach(struct socket* so, int type, int protocol) {
	struct inet_socket* ins;
	int		  error = 0;

	if(type != SOCK_STREAM && type != SOCK_DGRAM && type != SOCK_RAW) return EPROTONOSUPPORT;

	if(type == SOCK_STREAM && protocol != 0 && protocol != IPPROTO_TCP) return EPROTONOSUPPORT;
	if(type == SOCK_DGRAM && protocol != 0 && protocol != IPPROTO_UDP) return EPROTONOSUPPORT;
	if(type == SOCK_RAW && protocol == 0) protocol = IPPROTO_ICMP;

	ins = inet_alloc_ins(type, protocol);
	if(ins == NULL) return ENOMEM;

	so->data = ins;

	error = net_lwip_init();
	if(error != 0) {
		free(ins);
		so->data = NULL;
		return error;
	}

	net_lwip_start();

	net_lwip_lock();

	switch(type) {
	case SOCK_STREAM:
		ins->tcp = tcp_new();
		if(ins->tcp == NULL) {
			error = ENOMEM;
			break;
		}

		tcp_arg(ins->tcp, ins);
		tcp_recv(ins->tcp, inet_tcp_recv);
		tcp_sent(ins->tcp, inet_tcp_sent);
		tcp_err(ins->tcp, inet_tcp_err);
		break;
	case SOCK_DGRAM:
		ins->udp = udp_new();
		if(ins->udp == NULL) {
			error = ENOMEM;
			break;
		}

		udp_recv(ins->udp, inet_udp_recv, ins);
		break;
	case SOCK_RAW:
		ins->raw = raw_new((u8_t)protocol);
		if(ins->raw == NULL) {
			error = ENOMEM;
			break;
		}

		raw_recv(ins->raw, inet_raw_recv, ins);
		break;
	}

	net_lwip_unlock();

	if(error != 0) {
		free(ins);
		so->data = NULL;
	}

	return error;
}

static int inet_bind(struct socket* so, const struct sockaddr* addr, int len) {
	struct inet_socket* ins = so->data;
	ip_addr_t	    ip;
	u16_t		    port;
	err_t		    err;
	int		    error;

	if(ins == NULL) return EINVAL;
	if(ins->state != INET_FREE) return EINVAL;

	error = inet_addr_from_sockaddr(addr, len, &ip, &port);
	if(error != 0) return error;

	if(port == 0) {
		static u16_t next_port = 40000;

		port = next_port++;
		if(next_port < 40000) next_port = 40000;
	}

	net_lwip_lock();

	switch(ins->type) {
	case SOCK_STREAM:
		err = tcp_bind(ins->tcp, &ip, port);
		break;
	case SOCK_DGRAM:
		err = udp_bind(ins->udp, &ip, port);
		break;
	case SOCK_RAW:
		err = raw_bind(ins->raw, &ip);
		break;
	default:
		err = ERR_VAL;
		break;
	}

	net_lwip_unlock();

	if(err != ERR_OK) return inet_err(err);

	ins->laddr = ip;
	ins->lport = port;
	ins->state = INET_BOUND;

	return 0;
}

static int inet_listen(struct socket* so, int backlog) {
	struct inet_socket* ins = so->data;
	struct tcp_pcb*	    pcb;
	int		    error = 0;

	if(ins == NULL || ins->type != SOCK_STREAM) return EOPNOTSUPP;
	if(ins->state != INET_BOUND && ins->state != INET_LISTEN) return EINVAL;

	if(backlog <= 0) backlog = SOMAXCONN;

	net_lwip_lock();

	pcb = tcp_listen_with_backlog(ins->tcp, (u8_t)(backlog > 255 ? 255 : backlog));
	if(pcb == NULL) {
		error = ENOMEM;
	} else {
		ins->tcp      = pcb;
		ins->state    = INET_LISTEN;
		ins->listening = 1;

		tcp_arg(pcb, ins);
		tcp_accept(pcb, inet_tcp_accept);
	}

	net_lwip_unlock();

	return error;
}

static int inet_accept(struct socket* so, struct socket** result, int nonblock) {
	struct inet_socket* ins = so->data;
	struct inet_socket* acc;
	struct socket*	    newso;

	if(ins == NULL || ins->type != SOCK_STREAM) return EOPNOTSUPP;
	if(ins->state != INET_LISTEN) return EINVAL;

	for(;;) {
		spinlock_lock(&ins->lock);

		acc = ins->accept_head;
		if(acc != NULL) {
			ins->accept_head = acc->next;
			if(ins->accept_head == NULL) ins->accept_tail = NULL;
			acc->next = NULL;
			spinlock_unlock(&ins->lock);

			newso = inet_wrap_ins(acc);
			if(newso == NULL) {
				net_lwip_lock();
				if(acc->tcp != NULL) {
					tcp_arg(acc->tcp, NULL);
					tcp_recv(acc->tcp, NULL);
					tcp_sent(acc->tcp, NULL);
					tcp_err(acc->tcp, NULL);
					tcp_abort(acc->tcp);
				}
				if(acc->rx_head != NULL) {
					pbuf_free(acc->rx_head);
					acc->rx_head = NULL;
					acc->rx_tail = NULL;
				}
				net_lwip_unlock();
				free(acc);
				return ENOMEM;
			}

			*result = newso;
			return 0;
		}

		if(ins->err != 0) {
			int error = ins->err;
			spinlock_unlock(&ins->lock);
			return error;
		}

		spinlock_unlock(&ins->lock);

		if(nonblock) return EWOULDBLOCK;
		if(signal_pending_eintr(proc_current())) return EINTR;

		inet_sleep();
	}
}

static int inet_connect(struct socket* so, const struct sockaddr* addr, int len) {
	struct inet_socket* ins = so->data;
	ip_addr_t	    ip;
	u16_t		    port;
	err_t		    err;
	int		    error;
	unsigned long	    start;

	if(ins == NULL) return EINVAL;
	if(ins->state == INET_CONNECTED && ins->type != SOCK_DGRAM && ins->type != SOCK_RAW) return EISCONN;
	if(ins->state == INET_LISTEN) return EINVAL;

	error = inet_addr_from_sockaddr(addr, len, &ip, &port);
	if(error != 0) return error;
	if(port == 0) return EINVAL;

	ins->raddr = ip;
	ins->rport = port;

	if(ins->type == SOCK_DGRAM) {
		net_lwip_lock();
		err = udp_connect(ins->udp, &ip, port);
		net_lwip_unlock();

		if(err != ERR_OK) return inet_err(err);

		ins->connected = 1;
		ins->state     = INET_CONNECTED;
		return 0;
	}

	if(ins->type == SOCK_RAW) {
		net_lwip_lock();
		err = raw_connect(ins->raw, &ip);
		net_lwip_unlock();

		if(err != ERR_OK) return inet_err(err);

		ins->connected = 1;
		ins->state     = INET_CONNECTED;
		return 0;
	}

	net_lwip_lock();

	if(ins->tcp == NULL) {
		net_lwip_unlock();
		return ENOTCONN;
	}

	ins->state = INET_CONNECTING;
	ins->err   = 0;

	err = tcp_connect(ins->tcp, &ip, port, inet_connect_cb);

	net_lwip_unlock();

	if(err != ERR_OK) {
		ins->state = INET_BOUND;
		return inet_err(err);
	}

	start = ticks;

	for(;;) {
		int state;
		int serr;

		spinlock_lock(&ins->lock);
		state = ins->state;
		serr  = ins->err;
		spinlock_unlock(&ins->lock);

		if(state == INET_CONNECTED) return 0;
		if(serr != 0) return serr;

		if(ticks - start > ticktime(30000)) {
			net_lwip_lock();
			if(ins->tcp != NULL) {
				tcp_arg(ins->tcp, NULL);
				tcp_recv(ins->tcp, NULL);
				tcp_sent(ins->tcp, NULL);
				tcp_err(ins->tcp, NULL);
				tcp_abort(ins->tcp);
				ins->tcp = NULL;
			}
			net_lwip_unlock();
			return ETIMEDOUT;
		}

		if(signal_pending_eintr(proc_current())) return EINTR;

		inet_sleep();
	}
}

static int inet_uio_copy(void* dst, size_t len, const struct uio* uio, struct uio* result) {
	struct uio tmp = *uio;
	int	   error;

	error = uiomove(dst, len, &tmp);
	if(error != 0) return error;

	*result = tmp;

	return 0;
}

static int inet_send_tcp(struct inet_socket* ins, struct uio* uio, int nonblock, int flags) {
	unsigned char buf[INET_TCP_CHUNK];

	(void)flags;

	while(uio->uio_resid > 0) {
		struct uio tmp;
		unsigned int n;
		unsigned int space;
		err_t err;

		if(uio->uio_resid < sizeof(buf))
			n = (unsigned int)uio->uio_resid;
		else
			n = sizeof(buf);

		net_lwip_lock();

		if(ins->err != 0) {
			int error = ins->err;
			net_lwip_unlock();
			return error;
		}

		if(ins->state != INET_CONNECTED || ins->tcp == NULL) {
			net_lwip_unlock();
			return ENOTCONN;
		}

		space = tcp_sndbuf(ins->tcp);
		if(space == 0) {
			net_lwip_unlock();

			if(nonblock) return EWOULDBLOCK;
			if(signal_pending_eintr(proc_current())) return EINTR;

			inet_sleep();
			continue;
		}

		if(n > space) n = space;

		net_lwip_unlock();

		if(inet_uio_copy(buf, n, uio, &tmp) != 0) return EFAULT;

		net_lwip_lock();

		if(ins->err != 0) {
			int error = ins->err;
			net_lwip_unlock();
			return error;
		}

		if(ins->tcp == NULL || tcp_sndbuf(ins->tcp) < n) {
			net_lwip_unlock();
			continue;
		}

		err = tcp_write(ins->tcp, buf, n, TCP_WRITE_FLAG_COPY);
		if(err == ERR_OK) tcp_output(ins->tcp);

		net_lwip_unlock();

		if(err == ERR_MEM) {
			if(nonblock) return EWOULDBLOCK;
			inet_sleep();
			continue;
		}

		if(err != ERR_OK) return inet_err(err);

		*uio = tmp;
	}

	return 0;
}

static int inet_send_dgram(struct inet_socket* ins, struct uio* uio, int nonblock, const struct sockaddr* addr, int addrlen) {
	struct pbuf* p;
	struct uio tmp;
	ip_addr_t  dst;
	u16_t	   dport = 0;
	void*	   buf;
	size_t	   len = uio->uio_resid;
	err_t	   err;
	int	   error;

	(void)nonblock;

	if(len > INET_MAX_UDP) return EMSGSIZE;
	if(len == 0) return 0;

	if(addr != NULL) {
		error = inet_addr_from_sockaddr(addr, addrlen, &dst, &dport);
		if(error != 0) return error;
	} else if(ins->connected) {
		dst   = ins->raddr;
		dport = ins->rport;
	} else {
		return EDESTADDRREQ;
	}

	buf = malloc(len);
	if(buf == NULL) return ENOMEM;

	error = inet_uio_copy(buf, len, uio, &tmp);
	if(error != 0) {
		free(buf);
		return error;
	}

	net_lwip_lock();

	p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)len, PBUF_RAM);
	if(p == NULL) {
		net_lwip_unlock();
		free(buf);
		return ENOMEM;
	}

	if(pbuf_take(p, buf, (u16_t)len) != ERR_OK) {
		pbuf_free(p);
		net_lwip_unlock();
		free(buf);
		return ENOMEM;
	}

	free(buf);

	if(ins->type == SOCK_RAW)
		err = raw_sendto(ins->raw, p, &dst);
	else
		err = udp_sendto(ins->udp, p, &dst, dport);

	pbuf_free(p);

	net_lwip_unlock();

	if(err != ERR_OK) return inet_err(err);

	*uio = tmp;

	return 0;
}

static int inet_send(struct socket* so, struct uio* uio, int nonblock, int flags, const struct sockaddr* addr, int addrlen) {
	struct inet_socket* ins = so->data;

	if(ins == NULL) return EINVAL;

	if(flags & MSG_DONTWAIT) nonblock = 1;

	if(ins->type == SOCK_STREAM) return inet_send_tcp(ins, uio, nonblock, flags);

	return inet_send_dgram(ins, uio, nonblock, addr, addrlen);
}

static int inet_recv_dgram(struct inet_socket* ins, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	for(;;) {
		struct pbuf* p;
		struct sockaddr_in from;
		int from_valid;
		size_t n;
		char buf[INET_RX_PBUF];
		int error;

		spinlock_lock(&ins->lock);

		p = ins->rx_head;
		if(p != NULL) {
			from	 = ins->rx_from;
			from_valid = ins->rx_from_valid;

			if(!(flags & MSG_PEEK)) {
				ins->rx_head = p->next;
				if(ins->rx_head == NULL) ins->rx_tail = NULL;
				p->next = NULL;
			}

			spinlock_unlock(&ins->lock);

			if(msgflags != NULL && p->tot_len > uio->uio_resid) *msgflags |= MSG_TRUNC;

			n = p->tot_len < uio->uio_resid ? p->tot_len : uio->uio_resid;
			if(n > sizeof(buf)) n = sizeof(buf);

			pbuf_copy_partial(p, buf, (u16_t)n, 0);

			if(!(flags & MSG_PEEK)) {
				net_lwip_lock();
				pbuf_free(p);
				net_lwip_unlock();
			}

			if(addr != NULL && addrlen != NULL && from_valid) {
				int alen = *addrlen < (int)sizeof(from) ? *addrlen : (int)sizeof(from);

				memcpy(addr, &from, alen);
				*addrlen = sizeof(from);
			}

			error = uiomove(buf, n, uio);
			if(error != 0) return error;

			return 0;
		}

		error = ins->err;
		spinlock_unlock(&ins->lock);

		if(error != 0) return error;
		if(nonblock) return EWOULDBLOCK;
		if(signal_pending_eintr(proc_current())) return EINTR;

		inet_sleep();
	}
}

static int inet_recv_stream(struct inet_socket* ins, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	for(;;) {
		struct pbuf* p;
		struct pbuf* consumed = NULL;
		char	     buf[INET_RX_PBUF];
		unsigned int avail;
		unsigned int n;
		int	     error;

		if(msgflags != NULL) *msgflags = 0;

		spinlock_lock(&ins->lock);

		p = ins->rx_head;
		if(p != NULL) {
			avail = p->tot_len - ins->rx_offset;

			n = avail;
			if(n > uio->uio_resid) n = (unsigned int)uio->uio_resid;
			if(n > sizeof(buf)) n = sizeof(buf);

			pbuf_copy_partial(p, buf, (u16_t)n, ins->rx_offset);

			if(!(flags & MSG_PEEK)) {
				ins->rx_offset += n;

				if(ins->rx_offset >= p->tot_len) {
					ins->rx_head = p->next;
					if(ins->rx_head == NULL) ins->rx_tail = NULL;
					ins->rx_offset = 0;
					p->next = NULL;
					consumed = p;
				}
			}

			spinlock_unlock(&ins->lock);

			if(!(flags & MSG_PEEK)) {
				net_lwip_lock();
				if(ins->tcp != NULL) tcp_recved(ins->tcp, consumed != NULL ? consumed->tot_len : (u16_t)n);
				if(consumed != NULL) pbuf_free(consumed);
				net_lwip_unlock();
			}

			if(addr != NULL && addrlen != NULL) {
				int peer = 1;

				inet_fill_sockaddr(addr, addrlen, &ins->raddr, ins->rport, peer);
			}

			error = uiomove(buf, n, uio);
			if(error != 0) return error;

			return 0;
		}

		error = ins->err;
		if(error != 0 || ins->eof) {
			int eof = ins->eof;
			spinlock_unlock(&ins->lock);
			if(error != 0) return error;
			if(eof) return 0;
		}

		spinlock_unlock(&ins->lock);

		if(nonblock) return EWOULDBLOCK;
		if(signal_pending_eintr(proc_current())) return EINTR;

		inet_sleep();
	}
}

static int inet_recv(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	struct inet_socket* ins = so->data;

	if(ins == NULL) return EINVAL;
	if(flags & ~(MSG_PEEK | MSG_DONTWAIT | MSG_TRUNC)) return EOPNOTSUPP;
	if(flags & MSG_DONTWAIT) nonblock = 1;
	if(msgflags != NULL) *msgflags = 0;

	if(ins->type == SOCK_STREAM) return inet_recv_stream(ins, uio, nonblock, flags, addr, addrlen, msgflags);

	return inet_recv_dgram(ins, uio, nonblock, flags, addr, addrlen, msgflags);
}

static int inet_shutdown(struct socket* so, int how) {
	struct inet_socket* ins = so->data;
	err_t		    err = ERR_OK;
	int		    shut_rx;
	int		    shut_tx;

	if(ins == NULL || ins->type != SOCK_STREAM) return ENOTCONN;

	shut_rx = how == SHUT_RD || how == SHUT_RDWR;
	shut_tx = how == SHUT_WR || how == SHUT_RDWR;

	net_lwip_lock();

	if(ins->tcp != NULL) err = tcp_shutdown(ins->tcp, shut_rx, shut_tx);

	net_lwip_unlock();

	if(shut_rx) {
		spinlock_lock(&ins->lock);
		ins->eof = 1;
		spinlock_unlock(&ins->lock);
		selwakeup(&ins->sel_read);
	}

	return inet_err(err);
}

static void inet_free_ins(struct inet_socket* ins) {
	struct pbuf*	  p;
	struct inet_socket* acc;
	struct inet_socket* next;

	net_lwip_lock();

	if(ins->tcp != NULL) {
		tcp_arg(ins->tcp, NULL);
		tcp_recv(ins->tcp, NULL);
		tcp_sent(ins->tcp, NULL);
		tcp_err(ins->tcp, NULL);
		tcp_accept(ins->tcp, NULL);

		if(tcp_close(ins->tcp) != ERR_OK) tcp_abort(ins->tcp);

		ins->tcp = NULL;
	}

	if(ins->udp != NULL) {
		udp_remove(ins->udp);
		ins->udp = NULL;
	}

	if(ins->raw != NULL) {
		raw_remove(ins->raw);
		ins->raw = NULL;
	}

	p = ins->rx_head;
	ins->rx_head = NULL;
	ins->rx_tail = NULL;
	if(p != NULL) pbuf_free(p);

	acc = ins->accept_head;
	while(acc != NULL) {
		next = acc->next;

		if(acc->tcp != NULL) {
			tcp_arg(acc->tcp, NULL);
			tcp_recv(acc->tcp, NULL);
			tcp_sent(acc->tcp, NULL);
			tcp_err(acc->tcp, NULL);
			tcp_abort(acc->tcp);
		}

		if(acc->rx_head != NULL) {
			pbuf_free(acc->rx_head);
			acc->rx_head = NULL;
			acc->rx_tail = NULL;
		}

		free(acc);
		acc = next;
	}

	net_lwip_unlock();

	free(ins);
}

static void inet_detach(struct socket* so) {
	struct inet_socket* ins = so->data;

	if(ins == NULL) return;

	so->data = NULL;
	inet_free_ins(ins);
}

static int inet_poll(struct socket* so, int events) {
	struct inet_socket* ins = so->data;
	int		    ready = 0;

	if(ins == NULL) return 0;

	spinlock_lock(&ins->lock);

	if(ins->rx_head != NULL || ins->eof || ins->err != 0 || ins->accept_head != NULL) ready |= SEL_READ;
	if(ins->state == INET_CONNECTED || ins->state == INET_LISTEN || ins->err != 0) ready |= SEL_WRITE;

	spinlock_unlock(&ins->lock);

	return ready & events;
}

static struct selinfo* inet_selinfo(struct socket* so, int write) {
	struct inet_socket* ins = so->data;

	if(ins == NULL) return NULL;

	return write ? &ins->sel_write : &ins->sel_read;
}

static int inet_sockname(struct socket* so, struct sockaddr* addr, int* len, int peer) {
	struct inet_socket* ins = so->data;

	if(ins == NULL) return EINVAL;

	if(peer) {
		if(ins->state != INET_CONNECTED && ins->type == SOCK_STREAM) return ENOTCONN;
		inet_fill_sockaddr(addr, len, &ins->raddr, ins->rport, peer);
	} else {
		inet_fill_sockaddr(addr, len, &ins->laddr, ins->lport, peer);
	}

	return 0;
}

static int inet_size(struct socket* so) {
	struct inet_socket* ins = so->data;
	int		    size = 0;

	if(ins == NULL) return 0;

	spinlock_lock(&ins->lock);

	if(ins->rx_head != NULL) {
		if(ins->type == SOCK_STREAM) {
			struct pbuf* p = ins->rx_head;
			size = p->tot_len - ins->rx_offset;
		} else {
			size = ins->rx_head->tot_len;
		}
	}

	spinlock_unlock(&ins->lock);

	return size;
}

static int inet_setsockopt(struct socket* so, int level, int optname, const void* optval, int optlen) {
	struct inet_socket* ins = so->data;
	int		    value;

	if(ins == NULL) return EINVAL;
	if(optlen < (int)sizeof(int)) return EINVAL;

	memcpy(&value, optval, sizeof(value));

	if(level == SOL_SOCKET) {
		switch(optname) {
		case SO_DEBUG:
			ins->so_debug = value;
			return 0;
		case SO_REUSEADDR:
			ins->so_reuseaddr = value;
			return 0;
		case SO_KEEPALIVE:
			ins->so_keepalive = value;
			return 0;
		case SO_DONTROUTE:
			ins->so_dontroute = value;
			return 0;
		case SO_BROADCAST:
			ins->so_broadcast = value;
			return 0;
		case SO_RCVBUF:
			ins->so_rcvbuf = value;
			return 0;
		case SO_SNDBUF:
			ins->so_sndbuf = value;
			return 0;
		case SO_LINGER:
			if(optlen < (int)sizeof(struct linger)) return EINVAL;
			memcpy(&ins->so_linger_on, optval, sizeof(int));
			memcpy(&ins->so_linger, (const char*)optval + sizeof(int), sizeof(int));
			return 0;
		case SO_RCVTIMEO:
		case SO_SNDTIMEO:
			return 0;
		default:
			return ENOPROTOOPT;
		}
	}

	if(level == IPPROTO_TCP && optname == 1) {
		ins->tcp_nodelay = value;
		return 0;
	}

	if(level == IPPROTO_IP) {
		switch(optname) {
		case IP_TOS:
		case IP_TTL:
			return 0;
		default:
			return ENOPROTOOPT;
		}
	}

	return ENOPROTOOPT;
}

static int inet_getsockopt(struct socket* so, int level, int optname, void* optval, int* optlen) {
	struct inet_socket* ins = so->data;
	int		    value;

	if(ins == NULL) return EINVAL;
	if(*optlen < (int)sizeof(int)) return EINVAL;

	if(level == SOL_SOCKET) {
		switch(optname) {
		case SO_DEBUG:
			value = ins->so_debug;
			break;
		case SO_REUSEADDR:
			value = ins->so_reuseaddr;
			break;
		case SO_KEEPALIVE:
			value = ins->so_keepalive;
			break;
		case SO_DONTROUTE:
			value = ins->so_dontroute;
			break;
		case SO_BROADCAST:
			value = ins->so_broadcast;
			break;
		case SO_RCVBUF:
			value = ins->so_rcvbuf;
			break;
		case SO_SNDBUF:
			value = ins->so_sndbuf;
			break;
		case SO_ERROR:
			value	  = ins->err;
			ins->err = 0;
			break;
		default:
			return ENOPROTOOPT;
		}

		memcpy(optval, &value, sizeof(value));
		*optlen = sizeof(value);

		return 0;
	}

	if(level == IPPROTO_TCP && optname == 1) {
		value = ins->tcp_nodelay;
	} else if(level == IPPROTO_IP) {
		value = 0;
	} else {
		return ENOPROTOOPT;
	}

	memcpy(optval, &value, sizeof(value));
	*optlen = sizeof(value);

	return 0;
}

static struct netif* inet_if_find(const char* name) {
	struct netif* netif;
	char	      buf[IFNAMSIZ];

	NETIF_FOREACH(netif) {
		snprintf(buf, sizeof(buf), "%c%c%d", netif->name[0], netif->name[1], netif->num);
		if(strcmp(buf, name) == 0) return netif;
	}

	return NULL;
}

static void inet_if_name(struct netif* netif, char* name, size_t size) {
	snprintf(name, size, "%c%c%d", netif->name[0], netif->name[1], netif->num);
}

static int inet_if_getaddr(struct netif* netif, struct ifreq* ifr, int which) {
	struct sockaddr_in* sin;

	switch(which) {
	case 0:
		sin = (struct sockaddr_in*)&ifr->ifr_addr;
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	   = sizeof(*sin);
		sin->sin_family	   = AF_INET;
		sin->sin_addr.s_addr = ip_addr_get_ip4_u32(&netif->ip_addr);
		break;
	case 1:
		sin = (struct sockaddr_in*)&ifr->ifr_addr;
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	   = sizeof(*sin);
		sin->sin_family	   = AF_INET;
		sin->sin_addr.s_addr = ip_addr_get_ip4_u32(&netif->netmask);
		break;
	case 2:
		sin = (struct sockaddr_in*)&ifr->ifr_addr;
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	   = sizeof(*sin);
		sin->sin_family	   = AF_INET;
		sin->sin_addr.s_addr = htonl(ntohl(ip_addr_get_ip4_u32(&netif->ip_addr)) | ~ntohl(ip_addr_get_ip4_u32(&netif->netmask)));
		break;
	case 3:
		sin = (struct sockaddr_in*)&ifr->ifr_dstaddr;
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	 = sizeof(*sin);
		sin->sin_family	 = AF_INET;
		sin->sin_addr.s_addr = 0;
		break;
	case 4:
		sin = (struct sockaddr_in*)&ifr->ifr_addr;
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	   = sizeof(*sin);
		sin->sin_family	   = AF_INET;
		sin->sin_addr.s_addr = ip_addr_get_ip4_u32(&netif->gw);
		break;
	}

	return 0;
}

static void inet_if_flags(struct netif* netif, short* flags) {
	short value = 0;

	if(netif_is_up(netif)) value |= IFF_UP;
	if(netif_is_link_up(netif)) value |= IFF_RUNNING;
	if(netif->flags & NETIF_FLAG_BROADCAST) value |= IFF_BROADCAST;
	if(netif->flags & NETIF_FLAG_IGMP) value |= IFF_MULTICAST;
	if(netif->name[0] == 'l' && netif->name[1] == 'o') value |= IFF_LOOPBACK;

	*flags = value;
}

static int inet_if_setaddr(struct netif* netif, const struct sockaddr* addr, int mask) {
	struct sockaddr_in sin;
	ip_addr_t	   ip;

	if(addr == NULL) return EINVAL;

	memcpy(&sin, addr, sizeof(sin));
	if(sin.sin_family != AF_INET) return EAFNOSUPPORT;

	ip_addr_set_ip4_u32(&ip, sin.sin_addr.s_addr);

	net_lwip_lock();

	if(mask)
		netif_set_netmask(netif, &ip);
	else
		netif_set_ipaddr(netif, &ip);

	net_lwip_unlock();

	return 0;
}


static void inet_arp_fill(struct arpreq* req, const ip4_addr_t* ip, const struct eth_addr* eth) {
	struct sockaddr_in* sin = (struct sockaddr_in*)&req->arp_pa;

	memset(req, 0, sizeof(*req));
	sin->sin_len	 = sizeof(*sin);
	sin->sin_family	 = AF_INET;
	sin->sin_addr.s_addr = ip_addr_get_ip4_u32(ip);

	req->arp_ha.sa_len    = sizeof(struct sockaddr);
	req->arp_ha.sa_family = AF_LINK;
	memcpy(req->arp_ha.sa_data, eth->addr, 6);

	req->arp_flags = ATF_INUSE | ATF_COM;
}

static int inet_arp_get(struct arpreq* req) {
	struct sockaddr_in* sin = (struct sockaddr_in*)&req->arp_pa;
	struct eth_addr*    eth;
	ip4_addr_t*	    ip;
	struct netif*	    netif;
	size_t		    i;

	for(i = 0; i < ARP_TABLE_MAX; i++) {
		if(!etharp_get_entry(i, &ip, &netif, &eth)) continue;
		if(ip_addr_get_ip4_u32(ip) != sin->sin_addr.s_addr) continue;

		inet_arp_fill(req, ip, eth);

		return 0;
	}

	return ENXIO;
}

static int inet_arp_set(struct arpreq* req, int add) {
	struct eth_addr eth;
	ip_addr_t	ip;
	err_t		err;

	if(req->arp_pa.sa_family != AF_INET) return EAFNOSUPPORT;
	if(req->arp_ha.sa_family != AF_LINK && req->arp_ha.sa_family != AF_UNSPEC) return EAFNOSUPPORT;

	memcpy(eth.addr, req->arp_ha.sa_data, 6);
	ip_addr_set_ip4_u32(&ip, ((struct sockaddr_in*)&req->arp_pa)->sin_addr.s_addr);

	net_lwip_lock();

	if(add)
		err = etharp_add_static_entry(&ip, &eth);
	else
		err = etharp_remove_static_entry(&ip);

	net_lwip_unlock();

	if(err == ERR_OK) return 0;
	if(err == ERR_MEM) return ENOMEM;
	return EINVAL;
}

static int inet_arp_table(struct arptable* table) {
	struct eth_addr* eth;
	ip4_addr_t*	 ip;
	struct netif*	 netif;
	int		 count = 0;
	size_t		 i;

	memset(table, 0, sizeof(*table));

	net_lwip_lock();

	for(i = 0; i < ARP_TABLE_MAX && count < ARP_TABLE_MAX; i++) {
		if(!etharp_get_entry(i, &ip, &netif, &eth)) continue;

		inet_arp_fill(&table->arp_entry[count], ip, eth);
		count++;
	}

	net_lwip_unlock();

	table->count = count;

	return 0;
}

static int inet_ifioctl(unsigned long cmd, void* data, int flags) {
	struct ifreq*	   ifr = data;
	struct ifconf*	   ifc = data;
	struct ifaliasreq* ifa = data;
	struct ortentry*   rt = data;
	struct netif*	   netif;
	char		   name[IFNAMSIZ];

	(void)flags;

	switch(cmd) {
	case SIOCGIFCONF: {
		char*	   buf = ifc->ifc_buf;
		int	   used = 0;
		struct netif* n;

		NETIF_FOREACH(n) {
			struct ifreq req;

			if(used + (int)sizeof(req) > ifc->ifc_len) break;

			memset(&req, 0, sizeof(req));
			inet_if_name(n, name, sizeof(name));
			strncpy(req.ifr_name, name, IFNAMSIZ - 1);
			inet_if_getaddr(n, &req, 0);

			if(buf != NULL && copyout(buf + used, &req, sizeof(req)) != 0) return EFAULT;

			used += sizeof(req);
		}

		ifc->ifc_len = used;
		return 0;
	}
	case SIOCGIFFLAGS:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;
		inet_if_flags(netif, &ifr->ifr_flags);
		return 0;
	case SIOCSIFFLAGS:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;

		net_lwip_lock();
		if(ifr->ifr_flags & IFF_UP)
			netif_set_up(netif);
		else
			netif_set_down(netif);
		net_lwip_unlock();
		return 0;
	case SIOCGIFADDR:
	case SIOCGIFNETMASK:
	case SIOCGIFBRDADDR:
	case SIOCGIFDSTADDR:
	case SIOCGIFGW:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;

		if(cmd == SIOCGIFADDR) return inet_if_getaddr(netif, ifr, 0);
		if(cmd == SIOCGIFNETMASK) return inet_if_getaddr(netif, ifr, 1);
		if(cmd == SIOCGIFBRDADDR) return inet_if_getaddr(netif, ifr, 2);
		if(cmd == SIOCGIFGW) return inet_if_getaddr(netif, ifr, 4);

		return inet_if_getaddr(netif, ifr, 3);
	case SIOCSIFADDR:
	case SIOCSIFNETMASK:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;

		if(cmd == SIOCSIFADDR)
			return inet_if_setaddr(netif, &ifr->ifr_addr, 0);

		return inet_if_setaddr(netif, &ifr->ifr_addr, 1);
	case SIOCSIFBRDADDR:
	case SIOCSIFDSTADDR:
		return 0;
	case SIOCGIFMETRIC:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;
		ifr->ifr_metric = 0;
		return 0;
	case SIOCSIFMETRIC:
		return 0;
	case SIOCGIFMTU:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;
		ifr->ifr_mtu = netif->mtu;
		return 0;
	case SIOCSIFMTU:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;
		if(ifr->ifr_mtu < 68 || ifr->ifr_mtu > 1500) return EINVAL;
		netif->mtu = ifr->ifr_mtu;
		return 0;
	case SIOCAIFADDR:
		netif = inet_if_find(ifa->ifra_name);
		if(netif == NULL) return ENXIO;

		inet_if_setaddr(netif, &ifa->ifra_addr, 0);
		inet_if_setaddr(netif, &ifa->ifra_mask, 1);

		return 0;
	case SIOCDIFADDR:
		netif = inet_if_find(ifr->ifr_name);
		if(netif == NULL) return ENXIO;

		{
			ip_addr_t any;
			ip_addr_set_zero(&any);
			net_lwip_lock();
			netif_set_ipaddr(netif, &any);
			net_lwip_unlock();
		}

		return 0;
	case SIOCSARP:
		return inet_arp_set(data, 1);
	case SIOCDARP:
		return inet_arp_set(data, 0);
	case SIOCGARP:
		net_lwip_lock();
		{
			int error = inet_arp_get(data);
			net_lwip_unlock();
			return error;
		}
	case SIOCGARPT:
		return inet_arp_table(data);
	case SIOCADDRT:
	case SIOCDELRT: {
		struct sockaddr_in* dst;
		struct sockaddr_in* gw;

		dst = (struct sockaddr_in*)&rt->rt_dst;
		gw  = (struct sockaddr_in*)&rt->rt_gateway;

		if(dst->sin_family != AF_INET) return EAFNOSUPPORT;

		netif = netif_default;
		if(netif == NULL) return ENETDOWN;

		net_lwip_lock();

		if(dst->sin_addr.s_addr == 0) {
			if(cmd == SIOCDELRT) {
				ip_addr_t any;
				ip_addr_set_zero(&any);
				netif_set_gw(netif, &any);
			} else if(rt->rt_flags & RTF_GATEWAY) {
				ip_addr_t ip;
				ip_addr_set_ip4_u32(&ip, gw->sin_addr.s_addr);
				netif_set_gw(netif, &ip);
				netif_set_default(netif);
			}
		}

		net_lwip_unlock();

		return 0;
	}
	default:
		return ENOTTY;
	}
}

static int inet_ioctl(struct socket* so, unsigned long cmd, void* data, int flags) {
	(void)so;

	switch(cmd) {
	case SIOCGIFCONF:
	case SIOCGIFFLAGS:
	case SIOCSIFFLAGS:
	case SIOCGIFADDR:
	case SIOCGIFNETMASK:
	case SIOCGIFBRDADDR:
	case SIOCGIFDSTADDR:
	case SIOCSIFADDR:
	case SIOCSIFNETMASK:
	case SIOCSIFBRDADDR:
	case SIOCSIFDSTADDR:
	case SIOCGIFMETRIC:
	case SIOCSIFMETRIC:
	case SIOCGIFGW:
	case SIOCGIFMTU:
	case SIOCSIFMTU:
	case SIOCAIFADDR:
	case SIOCDIFADDR:
	case SIOCSARP:
	case SIOCGARP:
	case SIOCDARP:
	case SIOCGARPT:
	case SIOCADDRT:
	case SIOCDELRT:
		return inet_ifioctl(cmd, data, flags);
	default:
		return ENOTTY;
	}
}

const struct sockops inet_ops = {
    inet_attach,
    inet_bind,
    inet_listen,
    inet_accept,
    inet_connect,
    NULL,
    inet_send,
    inet_recv,
    inet_shutdown,
    inet_detach,
    inet_poll,
    inet_selinfo,
    inet_sockname,
    inet_size,
    inet_setsockopt,
    inet_getsockopt,
    inet_ioctl};
