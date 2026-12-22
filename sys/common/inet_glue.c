#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/protosw.h>
#include <sys/inet_glue.h>
#include <sys/proc.h>
#include <sys/sched.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/waiter.h>
#include <net/if.h>
#include <net/if_ether.h>
#include <net/if_arp.h>
#include <sys/uaccess.h>
#include <netinet/in.h>
#include <netinet/in_pcb.h>
#include <netinet/tcp.h>
#include <netinet/ip.h>
#include "../netinet/in_pcb.h"
#include "../netinet/in_var.h"
#include "../netinet/ip_var.h"
#include "../netinet/tcp_var.h"
#include "../net/route.h"
#include "../net/if_ether_var.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

spinlock_t	    net_lock;
static spinlock_t   queue_lock;
static waiter_t	    net_waiter;
static struct mbuf* ip_queue;
static struct mbuf* ip_queue_tail;
static struct mbuf* arp_queue;
static struct mbuf* arp_queue_tail;
static int	    net_lock_ready;

int udp_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control);
int tcp_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control);
int rip_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control);

struct protosw inetsw[] = {
    {SOCK_DGRAM, IPPROTO_UDP, PR_ATOMIC | PR_ADDR, udp_usrreq, udp_input, NULL},
    {SOCK_STREAM, IPPROTO_TCP, PR_CONNREQUIRED | PR_WANTRCVD, tcp_usrreq, tcp_input, NULL},
    {SOCK_RAW, IPPROTO_ICMP, PR_ATOMIC | PR_ADDR, rip_usrreq, rip_input, NULL},
};
int inetsw_count = 3;

struct protosw* inet_proto(int type, int protocol) {
	int i;

	for(i = 0; i < inetsw_count; i++) {
		if(inetsw[i].pr_type != type) continue;
		if(protocol == 0 || protocol == inetsw[i].pr_protocol) return &inetsw[i];
	}
	return NULL;
}

void inp_wakeup_read(struct inpcb* inp) {
	waiter_wakeup(&inp->inp_rwait);
	selwakeup(&inp->inp_sel_read);
}

void inp_wakeup_write(struct inpcb* inp) {
	waiter_wakeup(&inp->inp_wwait);
	selwakeup(&inp->inp_sel_write);
}

void inp_wakeup_conn(struct inpcb* inp) {
	waiter_wakeup(&inp->inp_cwait);
	selwakeup(&inp->inp_sel_read);
	selwakeup(&inp->inp_sel_write);
}

static void queue_append(struct mbuf** head, struct mbuf** tail, struct mbuf* m) {
	m->m_nextpkt = NULL;
	if(*tail != NULL) (*tail)->m_nextpkt = m;
	else
		*head = m;
	*tail = m;
}

void ipintr_enqueue(struct mbuf* m) {
	intr_flags_t flags = spinlock_lock_irqsave(&queue_lock);

	queue_append(&ip_queue, &ip_queue_tail, m);
	spinlock_unlock_irqrestore(&queue_lock, flags);
	waiter_wakeup(&net_waiter);
}

void arpintr_enqueue(struct ifnet* ifp, struct mbuf* m) {
	intr_flags_t flags;

	m->m_pkthdr.rcvif = ifp;
	flags		  = spinlock_lock_irqsave(&queue_lock);
	queue_append(&arp_queue, &arp_queue_tail, m);
	spinlock_unlock_irqrestore(&queue_lock, flags);
	waiter_wakeup(&net_waiter);
}

static void ether_ip_handler(struct ifnet* ifp, struct mbuf* m) {
	m->m_pkthdr.rcvif = ifp;
	ipintr_enqueue(m);
}

static void ether_arp_handler(struct ifnet* ifp, struct mbuf* m) {
	arpintr_enqueue(ifp, m);
}

static struct mbuf* queue_pop(struct mbuf** head, struct mbuf** tail) {
	intr_flags_t flags = spinlock_lock_irqsave(&queue_lock);
	struct mbuf* m	   = *head;

	if(m != NULL) {
		*head = m->m_nextpkt;
		if(*head == NULL) *tail = NULL;
		m->m_nextpkt = NULL;
	}
	spinlock_unlock_irqrestore(&queue_lock, flags);
	return m;
}

static int queues_empty(void) {
	intr_flags_t flags = spinlock_lock_irqsave(&queue_lock);
	int	     empty = ip_queue == NULL && arp_queue == NULL;

	spinlock_unlock_irqrestore(&queue_lock, flags);
	return empty;
}

static void net_thread(void* arg) {
	for(;;) {
		intr_flags_t flags = spinlock_lock_irqsave(&net_lock);
		struct mbuf* m;

		while((m = queue_pop(&arp_queue, &arp_queue_tail)) != NULL) {
			arp_input(m->m_pkthdr.rcvif, m);
		}
		while((m = queue_pop(&ip_queue, &ip_queue_tail)) != NULL) {
			ip_input(m->m_pkthdr.rcvif, m);
		}
		tcp_timer();

		if(queues_empty()) {
			sched_timeout_arm(ticks + (unsigned long)(hz / 20 > 0 ? hz / 20 : 1));
			waiter_sleep(&net_waiter, &net_lock, flags);
			sched_timeout_disarm();
			waiter_unsleep(&net_waiter);
		}
		spinlock_unlock_irqrestore(&net_lock, flags);
	}
}

void inet_init(void) {
	struct ifnet* lo;
	intr_flags_t  flags;

	if(!net_lock_ready) {
		spinlock_init(&net_lock);
		spinlock_init(&queue_lock);
		waiter_init(&net_waiter);
		net_lock_ready = 1;
	}
	ether_register_input(ETHERTYPE_IP, ether_ip_handler);
	ether_register_input(ETHERTYPE_ARP, ether_arp_handler);

	flags = spinlock_lock_irqsave(&net_lock);
	lo    = ifunit("lo0");
	if(lo != NULL) in_setaddr(lo, INADDR_LOOPBACK, 0xff000000);
	spinlock_unlock_irqrestore(&net_lock, flags);

	proc_spawn(net_thread, NULL);
}

int inet_chain_from_uio(struct uio* uio, size_t n, struct mbuf** result) {
	struct mbuf*  head = NULL;
	struct mbuf** tail = &head;

	*result = NULL;
	while(n > 0) {
		struct mbuf* m;
		size_t	     seg, before;
		int	     error;

		m = head == NULL ? m_gethdr(M_DONTWAIT, MT_DATA) : m_get(M_DONTWAIT, MT_DATA);
		if(m == NULL) {
			*result = head;
			return ENOBUFS;
		}
		if(head == NULL) m->m_data += 64; /* header headroom */
		seg = n;
		{
			int space = M_TRAILINGSPACE(m);

			if(seg > (size_t)space) {
				if(!m_clget(m, M_DONTWAIT)) {
					m_free(m);
					*result = head;
					return ENOBUFS;
				}
				/* cluster replaces buffer; keep headroom */
				if(head == NULL) m->m_data += 64;
				space = M_TRAILINGSPACE(m);
				if(seg > (size_t)space) seg = (size_t)space;
			}
		}
		before	 = uio->uio_resid;
		error	 = uiomove(m->m_data, seg, uio);
		m->m_len = (int)(before - uio->uio_resid);
		seg	 = (size_t)m->m_len;
		n -= seg;
		if(seg == 0) m_free(m);
		else {
			*tail = m;
			tail  = &m->m_next;
		}
		if(error != 0) {
			*result = head;
			return error;
		}
		if(seg == 0) break;
	}
	if(head != NULL) {
		struct mbuf* m;
		int	     len = 0;

		for(m = head; m != NULL; m = m->m_next) len += m->m_len;
		head->m_pkthdr.len = len;
	}
	*result = head;
	return 0;
}

static struct inpcb* inp_of(struct socket* so) {
	return (struct inpcb*)so->data;
}

static int parse_sin(const struct sockaddr* addr, int len, u_int32_t* ip, u_short* port) {
	const struct sockaddr_in* sin = (const struct sockaddr_in*)addr;

	if(addr == NULL || len < (int)sizeof(struct sockaddr_in)) return EINVAL;
	if(sin->sin_family != AF_INET) return EAFNOSUPPORT;
	*ip   = ntohl(sin->sin_addr.s_addr);
	*port = ntohs(sin->sin_port);
	return 0;
}

static void fill_sin(struct sockaddr* addr, int* len, u_int32_t ip, u_short port) {
	struct sockaddr_in sin;
	int		   n;

	if(addr == NULL || len == NULL) return;
	memset(&sin, 0, sizeof(sin));
	sin.sin_len	    = sizeof(sin);
	sin.sin_family	    = AF_INET;
	sin.sin_port	    = htons(port);
	sin.sin_addr.s_addr = htonl(ip);
	n		    = *len;
	if(n > (int)sizeof(sin)) n = sizeof(sin);
	if(n > 0) memcpy(addr, &sin, (size_t)n);
	*len = sizeof(sin);
}

static int inet_attach_locked(struct socket* so, int type, int protocol) {
	struct protosw* pr = inet_proto(type, protocol);
	proc_t*		proc;

	if(pr == NULL) {
		if(type != SOCK_STREAM && type != SOCK_DGRAM && type != SOCK_RAW) return ESOCKTNOSUPPORT;
		return EPROTONOSUPPORT;
	}
	if(type == SOCK_RAW) {
		proc = proc_current();
		if(proc != NULL && proc->euid != 0) return EPERM;
	}
	so->type = type;
	return pr->pr_usrreq(so, PRU_ATTACH, NULL, NULL, NULL);
}

static int inet_attach(struct socket* so, int type, int protocol) {
	intr_flags_t flags = spinlock_lock_irqsave(&net_lock);
	int	     error = inet_attach_locked(so, type, protocol);

	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

struct socket* inet_new_tcp_socket(void) {
	struct socket* so = malloc(sizeof(*so));

	if(so == NULL) return NULL;
	memset(so, 0, sizeof(*so));
	so->ops	   = &inet_sockops;
	so->domain = AF_INET;
	so->type   = SOCK_STREAM;
	so->ref	   = 1;
	if(inet_attach_locked(so, SOCK_STREAM, IPPROTO_TCP) != 0) {
		free(so);
		return NULL;
	}
	return so;
}

static void inet_detach_locked(struct socket* so);

void inet_close_socket_locked(struct socket* so) {
	inet_detach_locked(so);
	free(so);
}

static int inet_bind(struct socket* so, const struct sockaddr* addr, int len) {
	u_int32_t	   ip;
	u_short		   port;
	struct sockaddr_in sin;
	intr_flags_t	   flags;
	int		   error;

	error = parse_sin(addr, len, &ip, &port);
	if(error != 0) return error;
	memset(&sin, 0, sizeof(sin));
	sin.sin_family	    = AF_INET;
	sin.sin_addr.s_addr = htonl(ip);
	sin.sin_port	    = htons(port);
	flags		    = spinlock_lock_irqsave(&net_lock);
	error		    = inet_proto(so->type, 0)->pr_usrreq(so, PRU_BIND, NULL, (struct sockaddr*)&sin, NULL);
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

static int inet_listen(struct socket* so, int backlog) {
	struct inpcb* inp = inp_of(so);
	intr_flags_t  flags;
	int	      error;

	if(so->type != SOCK_STREAM) return EOPNOTSUPP;
	if(backlog < 0) backlog = 0;
	if(backlog > SOMAXCONN) backlog = SOMAXCONN;
	flags		 = spinlock_lock_irqsave(&net_lock);
	inp->inp_backlog = backlog;
	error		 = tcp_usrreq(so, PRU_LISTEN, NULL, NULL, NULL);
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

static int inet_connect(struct socket* so, const struct sockaddr* addr, int len, int nonblock) {
	u_int32_t	   ip;
	u_short		   port;
	struct sockaddr_in sin;
	struct inpcb*	   inp = inp_of(so);
	intr_flags_t	   flags;
	int		   error;

	if((so->type == SOCK_DGRAM || so->type == SOCK_RAW) && len >= 2 && addr->sa_family == AF_UNSPEC) {
		flags = spinlock_lock_irqsave(&net_lock);
		error = so->type == SOCK_RAW ? rip_usrreq(so, PRU_DISCONNECT, NULL, NULL, NULL)
					     : udp_usrreq(so, PRU_DISCONNECT, NULL, NULL, NULL);
		spinlock_unlock_irqrestore(&net_lock, flags);
		return error;
	}
	error = parse_sin(addr, len, &ip, &port);
	if(error != 0) return error;
	if(ip == 0) ip = INADDR_LOOPBACK;
	memset(&sin, 0, sizeof(sin));
	sin.sin_family	    = AF_INET;
	sin.sin_addr.s_addr = htonl(ip);
	sin.sin_port	    = htons(port);

	flags = spinlock_lock_irqsave(&net_lock);
	if(so->type == SOCK_RAW) {
		error = rip_usrreq(so, PRU_CONNECT, NULL, (struct sockaddr*)&sin, NULL);
		spinlock_unlock_irqrestore(&net_lock, flags);
		return error;
	}
	if(so->type == SOCK_DGRAM) {
		error = udp_usrreq(so, PRU_CONNECT, NULL, (struct sockaddr*)&sin, NULL);
		spinlock_unlock_irqrestore(&net_lock, flags);
		return error;
	}
	if(inp->inp_tcb->t_state == TCPS_ESTABLISHED) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return EISCONN;
	}
	if(inp->inp_flags & INP_CONNECTING) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return EALREADY;
	}
	error = tcp_usrreq(so, PRU_CONNECT, NULL, (struct sockaddr*)&sin, NULL);
	if(error != 0) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return error;
	}
	if(nonblock) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return EINPROGRESS;
	}
	while(inp->inp_flags & INP_CONNECTING) {
		waiter_sleep(&inp->inp_cwait, &net_lock, flags);
		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return EINTR;
		}
	}
	error = inp->inp_error;
	if(inp->inp_tcb->t_state == TCPS_ESTABLISHED) error = 0;
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

static int inet_accept(struct socket* so, struct socket** result, int nonblock) {
	struct inpcb* inp = inp_of(so);
	intr_flags_t  flags;

	if(so->type != SOCK_STREAM) return EOPNOTSUPP;
	flags = spinlock_lock_irqsave(&net_lock);
	if(!(inp->inp_flags & INP_LISTENING)) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return EINVAL;
	}
	for(;;) {
		struct socket* qso;
		struct inpcb*  qinp;

		/* RST after ESTABLISHED leaves a CLOSED child queued
		 * forever, eating backlog; reap it here */
		while(inp->inp_queue != NULL &&
		      inp_of(inp->inp_queue)->inp_tcb->t_state == TCPS_CLOSED) {
			struct socket* dead = inp->inp_queue;
			struct inpcb*  dinp = inp_of(dead);

			inp->inp_queue	 = dinp->inp_nextq != NULL ? dinp->inp_nextq->inp_socket : NULL;
			dinp->inp_nextq	 = NULL;
			dinp->inp_parent = NULL;
			inp->inp_qlen--;
			inet_close_socket_locked(dead);
		}

		qso  = inp->inp_queue;
		qinp = qso != NULL ? inp_of(qso) : NULL;

		/* find first established */
		while(qinp != NULL && qinp->inp_tcb->t_state != TCPS_ESTABLISHED &&
		      qinp->inp_tcb->t_state != TCPS_CLOSE_WAIT) {
			qinp = qinp->inp_nextq;
		}
		if(qinp != NULL) {
			/* unlink qinp */
			if(inp_of(inp->inp_queue) == qinp) {
				inp->inp_queue = qinp->inp_nextq != NULL ? qinp->inp_nextq->inp_socket : NULL;
			} else {
				struct inpcb* p = inp_of(inp->inp_queue);

				while(p->inp_nextq != qinp) p = p->inp_nextq;
				p->inp_nextq = qinp->inp_nextq;
			}
			qinp->inp_nextq	 = NULL;
			qinp->inp_parent = NULL;
			inp->inp_qlen--;
			*result = qinp->inp_socket;
			spinlock_unlock_irqrestore(&net_lock, flags);
			return 0;
		}
		if(nonblock) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return EWOULDBLOCK;
		}
		waiter_sleep(&inp->inp_cwait, &net_lock, flags);
		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return EINTR;
		}
	}
}

static int inet_socketpair(struct socket* so1, struct socket* so2) {
	return EOPNOTSUPP;
}

static int inet_send_udp(struct socket* so, struct uio* uio, int nonblock, const struct sockaddr* addr, int addrlen) {
	struct inpcb* inp = inp_of(so);
	u_int32_t     dst;
	u_short	      dport;
	struct mbuf*  m;
	size_t	      total = uio->uio_resid;
	intr_flags_t  flags;
	int	      error;

	if(total > 65507) return EMSGSIZE;
	if(addr != NULL) {
		error = parse_sin(addr, addrlen, &dst, &dport);
		if(error != 0) return error;
		if(dst == 0) dst = INADDR_LOOPBACK;
	} else {
		flags = spinlock_lock_irqsave(&net_lock);
		dst   = inp->inp_faddr;
		dport = inp->inp_fport;
		spinlock_unlock_irqrestore(&net_lock, flags);
		if(dport == 0) return EDESTADDRREQ;
	}
	error = inet_chain_from_uio(uio, total, &m);
	if(error != 0) {
		uio->uio_resid = total;
		m_freem(m);
		return error;
	}
	if(m == NULL) { /* zero-length datagram */
		MGETHDR(m, M_DONTWAIT, MT_DATA);
		if(m == NULL) return ENOBUFS;
		m->m_data += 64;
		m->m_len	= 0;
		m->m_pkthdr.len = 0;
	}
	flags = spinlock_lock_irqsave(&net_lock);
	if(inp->inp_flags & (INP_CLOSED | INP_SHUT_WR)) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		m_freem(m);
		uio->uio_resid = total;
		return EPIPE;
	}
	if(inp->inp_lport == 0) {
		error = in_pcbbind(inp, 0, 0);
		if(error != 0) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			m_freem(m);
			uio->uio_resid = total;
			return error;
		}
	}
	error = udp_output(inp, m, dst, dport);
	spinlock_unlock_irqrestore(&net_lock, flags);
	if(error != 0) uio->uio_resid = total;
	return error;
}

static int inet_send_tcp(struct socket* so, struct uio* uio, int nonblock) {
	struct inpcb* inp   = inp_of(so);
	size_t	      total = uio->uio_resid;
	int	      error = 0;

	while(uio->uio_resid > 0) {
		intr_flags_t  flags = spinlock_lock_irqsave(&net_lock);
		struct tcpcb* tp    = inp->inp_tcb;
		size_t	      n;
		struct mbuf*  m;

		while(inp->inp_snd.sb_cc >= inp->inp_snd.sb_hiwat) {
			if(inp->inp_flags & (INP_WR_BROKEN | INP_SHUT_WR) ||
			   tp->t_state == TCPS_CLOSED) {
				spinlock_unlock_irqrestore(&net_lock, flags);
				return uio->uio_resid == total ? EPIPE : 0;
			}
			if(nonblock) {
				spinlock_unlock_irqrestore(&net_lock, flags);
				return uio->uio_resid == total ? EWOULDBLOCK : 0;
			}
			waiter_sleep(&inp->inp_wwait, &net_lock, flags);
			if(uio->uio_resid == total && signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&net_lock, flags);
				return EINTR;
			}
		}
		if(inp->inp_flags & (INP_WR_BROKEN | INP_SHUT_WR)) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return uio->uio_resid == total ? EPIPE : 0;
		}
		if(tp->t_state == TCPS_CLOSED || tp->t_state == TCPS_LISTEN) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return uio->uio_resid == total ? ENOTCONN : 0;
		}
		n = inp->inp_snd.sb_hiwat - inp->inp_snd.sb_cc;
		if(n > uio->uio_resid) n = uio->uio_resid;
		spinlock_unlock_irqrestore(&net_lock, flags);

		error = inet_chain_from_uio(uio, n, &m);
		if(m != NULL) {
			flags = spinlock_lock_irqsave(&net_lock);
			sbappend(&inp->inp_snd, m);
			tcp_output(inp->inp_tcb);
			spinlock_unlock_irqrestore(&net_lock, flags);
		}
		if(error != 0) break;
		if(m == NULL) break;
	}
	return error;
}

static int inet_send_raw(struct socket* so, struct uio* uio, const struct sockaddr* addr, int addrlen) {
	struct inpcb* inp = inp_of(so);
	u_int32_t     dst;
	u_short	      dport;
	struct mbuf*  m;
	size_t	      total = uio->uio_resid;
	intr_flags_t  flags;
	int	      error;

	if(total > 65515) return EMSGSIZE;
	if(addr != NULL) {
		error = parse_sin(addr, addrlen, &dst, &dport);
		if(error != 0) return error;
		if(dst == 0) dst = INADDR_LOOPBACK;
	} else {
		flags = spinlock_lock_irqsave(&net_lock);
		dst   = inp->inp_faddr;
		spinlock_unlock_irqrestore(&net_lock, flags);
		if(dst == 0) return EDESTADDRREQ;
	}
	error = inet_chain_from_uio(uio, total, &m);
	if(error != 0 || m == NULL) {
		uio->uio_resid = total;
		m_freem(m);
		return error != 0 ? error : EINVAL;
	}
	flags = spinlock_lock_irqsave(&net_lock);
	if(inp->inp_flags & (INP_CLOSED | INP_SHUT_WR)) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		m_freem(m);
		uio->uio_resid = total;
		return EPIPE;
	}
	error = ip_output(m, inp->inp_laddr, dst, IPPROTO_ICMP);
	spinlock_unlock_irqrestore(&net_lock, flags);
	if(error != 0) uio->uio_resid = total;
	return error;
}

static int inet_send(struct socket* so, struct uio* uio, int nonblock, int flags, const struct sockaddr* addr, int addrlen) {
	if(flags & ~MSG_DONTWAIT) return EOPNOTSUPP;
	if(flags & MSG_DONTWAIT) nonblock = 1;
	if(so->type == SOCK_DGRAM) return inet_send_udp(so, uio, nonblock, addr, addrlen);
	if(so->type == SOCK_RAW) return inet_send_raw(so, uio, addr, addrlen);
	if(addr != NULL) return EISCONN;
	return inet_send_tcp(so, uio, nonblock);
}

static int inet_recv_udp(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	struct inpcb* inp    = inp_of(so);
	intr_flags_t  lflags = spinlock_lock_irqsave(&net_lock);
	struct mbuf*  m;
	int	      error = 0;

	while(inp->inp_rcv.sb_mb == NULL) {
		if(inp->inp_flags & (INP_SHUT_RD | INP_RD_EOF | INP_CLOSED)) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			fill_sin(addr, addrlen, 0, 0);
			return 0;
		}
		if(nonblock) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			return EWOULDBLOCK;
		}
		waiter_sleep(&inp->inp_rwait, &net_lock, lflags);
		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			return EINTR;
		}
	}
	m = inp->inp_rcv.sb_mb;
	{
		struct sockaddr_in* sin = mtod(m, struct sockaddr_in*);

		fill_sin(addr, addrlen, ntohl(sin->sin_addr.s_addr), ntohs(sin->sin_port));
		if(msgflags != NULL && (size_t)m->m_pkthdr.len > uio->uio_resid) *msgflags |= MSG_TRUNC;
	}
	if(flags & MSG_PEEK) {
		struct mbuf* data;

		for(data = m->m_next; data != NULL && uio->uio_resid > 0; data = data->m_next) {
			size_t seg = (size_t)data->m_len;

			if(seg > uio->uio_resid) seg = uio->uio_resid;
			error = uiomove(data->m_data, seg, uio);
			if(error != 0) break;
		}
		spinlock_unlock_irqrestore(&net_lock, lflags);
		return error;
	}
	m = sbdetachrecord(&inp->inp_rcv);
	spinlock_unlock_irqrestore(&net_lock, lflags);
	{
		struct mbuf* data;

		for(data = m->m_next; data != NULL && uio->uio_resid > 0; data = data->m_next) {
			size_t seg = (size_t)data->m_len;

			if(seg > uio->uio_resid) seg = uio->uio_resid;
			error = uiomove(data->m_data, seg, uio);
			if(error != 0) break;
		}
	}
	m_freem(m);
	return error;
}

static int inet_recv_tcp(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen) {
	struct inpcb* inp    = inp_of(so);
	intr_flags_t  lflags = spinlock_lock_irqsave(&net_lock);
	int	      error  = 0;
	int	      copied = 0;
	struct mbuf*  m;

	if(inp->inp_tcb->t_state == TCPS_LISTEN) {
		spinlock_unlock_irqrestore(&net_lock, lflags);
		return EINVAL;
	}
	while(inp->inp_rcv.sb_cc == 0) {
		if(inp->inp_error != 0) {
			error	       = inp->inp_error;
			inp->inp_error = 0;
			spinlock_unlock_irqrestore(&net_lock, lflags);
			return error;
		}
		if(inp->inp_flags & (INP_SHUT_RD | INP_RD_EOF | INP_CLOSED)) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			fill_sin(addr, addrlen, inp->inp_faddr, inp->inp_fport);
			return 0;
		}
		if(nonblock) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			return EWOULDBLOCK;
		}
		waiter_sleep(&inp->inp_rwait, &net_lock, lflags);
		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&net_lock, lflags);
			return EINTR;
		}
	}
	for(m = inp->inp_rcv.sb_mb; m != NULL && uio->uio_resid > 0; m = m->m_next) {
		size_t seg = (size_t)m->m_len;

		if(seg > uio->uio_resid) seg = uio->uio_resid;
		error = uiomove(m->m_data, seg, uio);
		copied += (int)seg;
		if(error != 0) break;
	}
	if(!(flags & MSG_PEEK)) {
		int was_full = inp->inp_rcv.sb_cc >= inp->inp_rcv.sb_hiwat;

		sbdrop(&inp->inp_rcv, copied);
		if(was_full || copied > 0) {
			inp->inp_tcb->t_flags |= TF_ACKNOW;
			tcp_output(inp->inp_tcb);
		}
	}
	fill_sin(addr, addrlen, inp->inp_faddr, inp->inp_fport);
	spinlock_unlock_irqrestore(&net_lock, lflags);
	return error;
}

static int inet_recv(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	if(flags & ~(MSG_PEEK | MSG_DONTWAIT)) return EOPNOTSUPP;
	if(flags & MSG_DONTWAIT) nonblock = 1;
	if(msgflags != NULL) *msgflags = 0;
	if(so->type == SOCK_DGRAM || so->type == SOCK_RAW) return inet_recv_udp(so, uio, nonblock, flags, addr, addrlen, msgflags);
	return inet_recv_tcp(so, uio, nonblock, flags, addr, addrlen);
}

static int inet_shutdown(struct socket* so, int how) {
	struct inpcb* inp = inp_of(so);
	intr_flags_t  flags;

	if(how != SHUT_RD && how != SHUT_WR && how != SHUT_RDWR) return EINVAL;
	flags = spinlock_lock_irqsave(&net_lock);
	if(how == SHUT_RD || how == SHUT_RDWR) {
		inp->inp_flags |= INP_SHUT_RD;
		sbflush(&inp->inp_rcv);
	}
	if(how == SHUT_WR || how == SHUT_RDWR) {
		inp->inp_flags |= INP_SHUT_WR;
		if(so->type == SOCK_STREAM) tcp_usrreq(so, PRU_SHUTDOWN, NULL, NULL, NULL);
	}
	inp_wakeup_read(inp);
	inp_wakeup_write(inp);
	spinlock_unlock_irqrestore(&net_lock, flags);
	return 0;
}

static void inet_detach_locked(struct socket* so) {
	struct inpcb* inp = inp_of(so);

	if(inp == NULL) return;
	so->data = NULL;
	inp->inp_flags |= INP_CLOSED;
	inp_wakeup_read(inp);
	inp_wakeup_write(inp);
	inp_wakeup_conn(inp);

	if(so->type == SOCK_DGRAM || so->type == SOCK_RAW) {
		inp->inp_socket = NULL;
		in_pcbdetach(inp);
		return;
	}
	/* TCP */
	{
		struct tcpcb* tp = inp->inp_tcb;

		/* close accept queue */
		while(inp->inp_queue != NULL) {
			struct socket* qso  = inp->inp_queue;
			struct inpcb*  qinp = inp_of(qso);

			inp->inp_queue	 = qinp->inp_nextq != NULL ? qinp->inp_nextq->inp_socket : NULL;
			qinp->inp_nextq	 = NULL;
			qinp->inp_parent = NULL;
			inp->inp_qlen--;
			inet_close_socket_locked(qso);
		}
		if(tp == NULL || tp->t_state == TCPS_CLOSED || tp->t_state == TCPS_LISTEN ||
		   tp->t_state == TCPS_SYN_SENT) {
			inp->inp_socket = NULL;
			if(tp != NULL) tcp_freetcpcb(tp);
			in_pcbdetach(inp);
			return;
		}
		/* orphan the pcb since FIN + timers reaps it */
		inp->inp_socket = NULL;
		if(tp->t_state == TCPS_TIME_WAIT) return;
		tp->t_fin_queued = 1;
		tcp_output(tp);
		if(tp->t_state == TCPS_CLOSE_WAIT) {
			/* FIN sent by tcp_output -> LAST_ACK */
		}
	}
}

static void inet_detach(struct socket* so) {
	intr_flags_t  flags = spinlock_lock_irqsave(&net_lock);
	struct inpcb* inp   = inp_of(so);

	/* udp detach path needs so->data intact for usrreq; handle UDP here directly instead */
	if((so->type == SOCK_DGRAM || so->type == SOCK_RAW) && inp != NULL) {
		so->data	= NULL;
		inp->inp_socket = NULL;
		inp_wakeup_read(inp);
		inp_wakeup_write(inp);
		in_pcbdetach(inp);
		spinlock_unlock_irqrestore(&net_lock, flags);
		return;
	}
	inet_detach_locked(so);
	spinlock_unlock_irqrestore(&net_lock, flags);
}

static int inet_poll(struct socket* so, int events) {
	struct inpcb* inp   = inp_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&net_lock);
	int	      ready = 0;

	if(events & SEL_READ) {
		if(inp->inp_rcv.sb_cc > 0 || inp->inp_rcv.sb_mb != NULL) ready |= SEL_READ;
		if(inp->inp_flags & (INP_RD_EOF | INP_SHUT_RD | INP_CLOSED)) ready |= SEL_READ;
		if(inp->inp_error != 0) ready |= SEL_READ;
		if(inp->inp_flags & INP_LISTENING) {
			struct inpcb* q = inp->inp_queue != NULL ? inp_of(inp->inp_queue) : NULL;

			while(q != NULL) {
				if(q->inp_tcb->t_state == TCPS_ESTABLISHED || q->inp_tcb->t_state == TCPS_CLOSE_WAIT) {
					ready |= SEL_READ;
					break;
				}
				q = q->inp_nextq;
			}
		}
	}
	if(events & SEL_WRITE) {
		if(so->type == SOCK_DGRAM || so->type == SOCK_RAW) ready |= SEL_WRITE;
		else if(inp->inp_tcb->t_state == TCPS_ESTABLISHED || inp->inp_tcb->t_state == TCPS_CLOSE_WAIT) {
			if(inp->inp_snd.sb_cc < inp->inp_snd.sb_hiwat) ready |= SEL_WRITE;
		} else if(inp->inp_error != 0 || inp->inp_tcb->t_state == TCPS_CLOSED) {
			ready |= SEL_WRITE;
		}
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	return ready;
}

static struct selinfo* inet_selinfo(struct socket* so, int write) {
	struct inpcb* inp = inp_of(so);

	return write ? &inp->inp_sel_write : &inp->inp_sel_read;
}

static int inet_sockname(struct socket* so, struct sockaddr* addr, int* len, int peer) {
	struct inpcb* inp   = inp_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&net_lock);

	if(peer) {
		if(inp->inp_fport == 0) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return ENOTCONN;
		}
		fill_sin(addr, len, inp->inp_faddr, inp->inp_fport);
	} else {
		fill_sin(addr, len, inp->inp_laddr, inp->inp_lport);
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	return 0;
}

static int inet_size(struct socket* so) {
	struct inpcb* inp   = inp_of(so);
	intr_flags_t  flags = spinlock_lock_irqsave(&net_lock);
	int	      n	    = (int)inp->inp_rcv.sb_cc;

	if((so->type == SOCK_DGRAM || so->type == SOCK_RAW) && inp->inp_rcv.sb_mb != NULL) n = inp->inp_rcv.sb_mb->m_pkthdr.len;

	spinlock_unlock_irqrestore(&net_lock, flags);
	return n;
}

static int inet_sockopt(struct socket* so, int level, int name, void* val, int* len, int set) {
	struct inpcb* inp = inp_of(so);
	intr_flags_t  flags;
	int	      v	    = 0;
	int	      error = 0;

	flags = spinlock_lock_irqsave(&net_lock);
	if(level == IPPROTO_TCP) {
		if(so->type != SOCK_STREAM || inp->inp_tcb == NULL) error = ENOPROTOOPT;
		else if(name != TCP_NODELAY)
			error = ENOPROTOOPT;
		else if(set) {
			if(*len < (int)sizeof(int)) error = EINVAL;
			else {
				memcpy(&v, val, sizeof(v));
				if(v) inp->inp_tcb->t_flags |= TF_NODELAY;
				else
					inp->inp_tcb->t_flags &= ~TF_NODELAY;
			}
		} else {
			v = (inp->inp_tcb->t_flags & TF_NODELAY) != 0;
		}
	} else if(level != SOL_SOCKET) {
		error = ENOPROTOOPT;
	} else if(set) {
		if(name == SO_LINGER) {
			struct linger lg;

			if(*len < (int)sizeof(lg)) error = EINVAL;
			else {
				memcpy(&lg, val, sizeof(lg));
				if(lg.l_onoff) inp->inp_flags |= INP_LINGER;
				else
					inp->inp_flags &= ~INP_LINGER;
				inp->inp_linger = lg.l_linger;
			}
		} else if(*len < (int)sizeof(int)) {
			error = EINVAL;
		} else {
			memcpy(&v, val, sizeof(v));
			switch(name) {
			case SO_REUSEADDR:
				if(v) inp->inp_flags |= INP_REUSEADDR;
				else
					inp->inp_flags &= ~INP_REUSEADDR;
				break;
			case SO_KEEPALIVE:
				if(v) inp->inp_flags |= INP_KEEPALIVE;
				else
					inp->inp_flags &= ~INP_KEEPALIVE;
				break;
			case SO_BROADCAST:
				if(v) inp->inp_flags |= INP_BROADCAST;
				else
					inp->inp_flags &= ~INP_BROADCAST;
				break;
			case SO_DONTROUTE:
				if(v) inp->inp_flags |= INP_DONTROUTE;
				else
					inp->inp_flags &= ~INP_DONTROUTE;
				break;
			case SO_OOBINLINE:
				if(v) inp->inp_flags |= INP_OOBINLINE;
				else
					inp->inp_flags &= ~INP_OOBINLINE;
				break;
			case SO_RCVBUF:
				if(v < 256) v = 256;
				if(v > 262144) v = 262144;
				sbreserve(&inp->inp_rcv, (u_int)v);
				break;
			case SO_SNDBUF:
				if(v < 256) v = 256;
				if(v > 262144) v = 262144;
				sbreserve(&inp->inp_snd, (u_int)v);
				break;
			case SO_RCVLOWAT:
				if(v < 1) v = 1;
				inp->inp_rcv.sb_lowat = (u_int)v;
				break;
			case SO_SNDLOWAT:
				if(v < 1) v = 1;
				inp->inp_snd.sb_lowat = (u_int)v;
				break;
			default:
				error = ENOPROTOOPT;
				break;
			}
		}
	} else {
		switch(name) {
		case SO_TYPE:
			v = so->type;
			break;
		case SO_ERROR:
			v	       = inp->inp_error;
			inp->inp_error = 0;
			break;
		case SO_REUSEADDR:
			v = (inp->inp_flags & INP_REUSEADDR) != 0;
			break;
		case SO_KEEPALIVE:
			v = (inp->inp_flags & INP_KEEPALIVE) != 0;
			break;
		case SO_BROADCAST:
			v = (inp->inp_flags & INP_BROADCAST) != 0;
			break;
		case SO_DONTROUTE:
			v = (inp->inp_flags & INP_DONTROUTE) != 0;
			break;
		case SO_OOBINLINE:
			v = (inp->inp_flags & INP_OOBINLINE) != 0;
			break;
		case SO_RCVBUF:
			v = (int)inp->inp_rcv.sb_hiwat;
			break;
		case SO_SNDBUF:
			v = (int)inp->inp_snd.sb_hiwat;
			break;
		case SO_RCVLOWAT:
			v = (int)inp->inp_rcv.sb_lowat;
			break;
		case SO_SNDLOWAT:
			v = (int)inp->inp_snd.sb_lowat;
			break;
		case SO_LINGER:
		{
			struct linger lg;
			int	      n = *len;

			lg.l_onoff  = (inp->inp_flags & INP_LINGER) != 0;
			lg.l_linger = inp->inp_linger;
			if(n > (int)sizeof(lg)) n = sizeof(lg);
			if(n > 0) memcpy(val, &lg, (size_t)n);
			*len = sizeof(lg);
			spinlock_unlock_irqrestore(&net_lock, flags);
			return 0;
		}
		default:
			error = ENOPROTOOPT;
			break;
		}
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	if(error != 0 || set) return error;
	if(*len > (int)sizeof(int)) *len = sizeof(int);
	if(*len > 0) memcpy(val, &v, (size_t)*len);
	*len = sizeof(int);
	return 0;
}

const struct sockops inet_sockops = {
    inet_attach,
    inet_bind,
    inet_listen,
    inet_accept,
    inet_connect,
    inet_socketpair,
    inet_send,
    inet_recv,
    inet_shutdown,
    inet_detach,
    inet_poll,
    inet_selinfo,
    inet_sockname,
    inet_size,
    inet_sockopt};

static int inet_arp_ioctl(unsigned long cmd, struct arpreq* req) {
	struct sockaddr_in* sin = (struct sockaddr_in*)&req->arp_pa;
	u_int32_t	    addr;
	struct ifnet*	    ifp = NULL;
	intr_flags_t	    flags;
	int		    error = 0;

	req->arp_dev[IFNAMSIZ - 1] = '\0';
	addr			   = req->arp_pa.sa_family == AF_INET ? ntohl(sin->sin_addr.s_addr) : 0;
	flags			   = spinlock_lock_irqsave(&net_lock);
	if(req->arp_dev[0] != '\0') {
		ifp = ifunit(req->arp_dev);
		if(ifp == NULL) error = ENXIO;
	}
	if(error == 0) {
		switch(cmd) {
		case SIOCGARP:
		{
			u_int32_t     out_addr = 0;
			unsigned char mac[6];
			int	      aflags  = 0;
			struct ifnet* out_ifp = NULL;
			int	      l;

			error = arp_get(addr, ifp, req->arp_flags, &out_addr, mac, &aflags, &out_ifp);
			if(error == 0) {
				l = sizeof(struct sockaddr_in);
				fill_sin(&req->arp_pa, &l, out_addr, 0);
				memset(&req->arp_ha, 0, sizeof(req->arp_ha));
				req->arp_ha.sa_len    = 6;
				req->arp_ha.sa_family = AF_LINK;
				memcpy(req->arp_ha.sa_data, mac, 6);
				req->arp_flags = aflags;
				if(out_ifp != NULL) {
					snprintf(req->arp_dev, IFNAMSIZ, "%s%d", out_ifp->if_name, out_ifp->if_unit);
				}
			}
			break;
		}
		case SIOCSARP:
			if(addr == 0) error = EINVAL;
			else if(ifp == NULL)
				error = ENXIO;
			else
				error = arp_set(addr, (unsigned char*)req->arp_ha.sa_data, ifp,
						(req->arp_flags & ATF_PERM) != 0);
			break;
		case SIOCDARP:
			if(addr == 0) error = EINVAL;
			else
				error = arp_delete(addr, ifp);
			break;
		default:
			error = ENOTTY;
			break;
		}
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

int inet_ifconf(struct ifconf* ifc) {
	struct ifnet* ifp;
	intr_flags_t  flags;
	int	      count  = 0;
	int	      filled = 0;
	int	      error  = 0;

	flags = spinlock_lock_irqsave(&net_lock);
	for(ifp = ifnet; ifp != NULL; ifp = ifp->if_next) count++;
	if(ifc->ifc_buf == NULL) {
		ifc->ifc_len = count * (int)sizeof(struct ifreq);
		spinlock_unlock_irqrestore(&net_lock, flags);
		return 0;
	}
	for(ifp = ifnet; ifp != NULL; ifp = ifp->if_next) {
		struct ifreq	  ifr;
		struct in_ifaddr* ia = in_ifaddr_of(ifp);
		int		  l;

		if(filled + (int)sizeof(ifr) > ifc->ifc_len) break;
		memset(&ifr, 0, sizeof(ifr));
		snprintf(ifr.ifr_name, IFNAMSIZ, "%s%d", ifp->if_name, ifp->if_unit);
		if(ia != NULL) {
			l = sizeof(struct sockaddr_in);
			fill_sin(&ifr.ifr_addr, &l, ia->ia_addr, 0);
		} else {
			ifr.ifr_addr.sa_family = AF_UNSPEC;
		}
		error = copyout(ifc->ifc_buf + filled, &ifr, sizeof(ifr));
		if(error != 0) break;
		filled += (int)sizeof(ifr);
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	if(error == 0) ifc->ifc_len = filled;
	return error;
}

static int rt_addr(const struct sockaddr* addr, u_int32_t* ip) {
	if(addr->sa_family == AF_UNSPEC) {
		*ip = 0;
		return 0;
	}
	if(addr->sa_family != AF_INET) return EAFNOSUPPORT;
	*ip = ntohl(((const struct sockaddr_in*)addr)->sin_addr.s_addr);
	return 0;
}

static int inet_route_ioctl(unsigned long cmd, struct rtireq* req) {
	u_int32_t     dst, gw, mask;
	struct ifnet* ifp = NULL;
	intr_flags_t  flags;
	int	      error;

	req->rt_dev[IFNAMSIZ - 1] = '\0';
	flags			  = spinlock_lock_irqsave(&net_lock);
	if(cmd == SIOCGRT) {
		struct rtentry* rt = rt_get(req->rt_index);
		int		l;

		if(rt == NULL) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return ESRCH;
		}
		l = sizeof(struct sockaddr_in);
		fill_sin(&req->rt_dst, &l, rt->rt_dst, 0);
		l = sizeof(struct sockaddr_in);
		fill_sin(&req->rt_gateway, &l, rt->rt_gateway, 0);
		l = sizeof(struct sockaddr_in);
		fill_sin(&req->rt_netmask, &l, rt->rt_mask, 0);
		req->rt_flags = rt->rt_flags;
		if(rt->rt_ifp != NULL) {
			snprintf(req->rt_dev, IFNAMSIZ, "%s%d", rt->rt_ifp->if_name,
				 rt->rt_ifp->if_unit);
		} else {
			req->rt_dev[0] = '\0';
		}
		spinlock_unlock_irqrestore(&net_lock, flags);
		return 0;
	}
	error = rt_addr(&req->rt_dst, &dst);
	if(error == 0) error = rt_addr(&req->rt_gateway, &gw);
	if(error == 0) error = rt_addr(&req->rt_netmask, &mask);
	if(error == 0 && req->rt_dev[0] != '\0') {
		ifp = ifunit(req->rt_dev);
		if(ifp == NULL) error = ENXIO;
	}
	if(error == 0 && cmd == SIOCADDRT) {
		if(ifp == NULL) {
			/* interface holding the route to the gateway */
			struct rtentry* rt = rtalloc(gw != 0 ? gw : dst);

			if(rt != NULL) {
				ifp = rt->rt_ifp;
				rtfree(rt);
			}
		}
		if(ifp == NULL) error = ENETUNREACH;
		else
			error = rt_add(dst, mask, gw, ifp,
				       req->rt_flags & (RTF_GATEWAY | RTF_HOST | RTF_LOCAL));
	} else if(error == 0 && cmd == SIOCDELRT) {
		error = rt_delete(dst, mask, ifp);
	} else if(error == 0) {
		error = ENOTTY;
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}

static int inet_pcb_ioctl(struct inpcbreq* req) {
	struct inpcbhead* head;
	struct inpcb*	  inp;
	intr_flags_t	  flags;
	int		  i;

	if(req->inpr_proto != IPPROTO_TCP && req->inpr_proto != IPPROTO_UDP &&
	   req->inpr_proto != IPPROTO_ICMP)
		return EPROTONOSUPPORT;
	if(req->inpr_index < 0) return EINVAL;
	head  = in_pcbhead_of(req->inpr_proto);
	flags = spinlock_lock_irqsave(&net_lock);
	inp   = head->head;
	for(i = 0; inp != NULL && i < req->inpr_index; i++) inp = inp->inp_next;
	if(inp == NULL) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return ESRCH;
	}
	req->inpr_laddr = inp->inp_laddr;
	req->inpr_faddr = inp->inp_faddr;
	req->inpr_lport = inp->inp_lport;
	req->inpr_fport = inp->inp_fport;
	req->inpr_state = inp->inp_tcb != NULL ? inp->inp_tcb->t_state : -1;
	req->inpr_flags = 0;
	if((inp->inp_flags & INP_LISTENING) != 0) req->inpr_flags |= INPR_LISTENING;
	if((inp->inp_flags & INP_CONNECTED) != 0) req->inpr_flags |= INPR_CONNECTED;
	req->inpr_rcvcc = (int)inp->inp_rcv.sb_cc;
	req->inpr_sndcc = (int)inp->inp_snd.sb_cc;
	spinlock_unlock_irqrestore(&net_lock, flags);
	return 0;
}

int inet_ioctl(unsigned long cmd, void* data) {
	struct ifreq*	  ifr = (struct ifreq*)data;
	struct ifnet*	  ifp;
	struct in_ifaddr* ia;
	intr_flags_t	  flags;
	int		  error = 0;

	if(cmd == SIOCSIFADDR || cmd == SIOCSIFNETMASK || cmd == SIOCSIFFLAGS || cmd == SIOCSIFGW || cmd == SIOCADDRT || cmd == SIOCDELRT || cmd == SIOCSARP || cmd == SIOCDARP) {
		proc_t* proc = proc_current();

		if(proc == NULL || proc->euid != 0) return EPERM;
	}

	if(cmd == SIOCGARP || cmd == SIOCSARP || cmd == SIOCDARP) {
		return inet_arp_ioctl(cmd, (struct arpreq*)data);
	}
	if(cmd == SIOCADDRT || cmd == SIOCDELRT || cmd == SIOCGRT) {
		return inet_route_ioctl(cmd, (struct rtireq*)data);
	}
	if(cmd == SIOCGPCB) {
		return inet_pcb_ioctl((struct inpcbreq*)data);
	}
	if(cmd == SIOCGIFDATA) {
		struct ifdatareq* req = (struct ifdatareq*)data;
		struct ifnet*	  ifp;

		req->ifdr_name[IFNAMSIZ - 1] = '\0';
		flags			     = spinlock_lock_irqsave(&net_lock);
		ifp			     = ifunit(req->ifdr_name);
		if(ifp == NULL) {
			spinlock_unlock_irqrestore(&net_lock, flags);
			return ENXIO;
		}
		req->ifdr_flags	     = ifp->if_flags;
		req->ifdr_mtu	     = ifp->if_mtu;
		req->ifdr_ipackets   = ifp->if_ipackets;
		req->ifdr_opackets   = ifp->if_opackets;
		req->ifdr_ierrors    = ifp->if_ierrors;
		req->ifdr_oerrors    = ifp->if_oerrors;
		req->ifdr_collisions = ifp->if_collisions;
		req->ifdr_ibytes     = ifp->if_ibytes;
		req->ifdr_obytes     = ifp->if_obytes;
		spinlock_unlock_irqrestore(&net_lock, flags);
		return 0;
	}
	ifr->ifr_name[IFNAMSIZ - 1] = '\0';
	flags			    = spinlock_lock_irqsave(&net_lock);
	ifp			    = ifunit(ifr->ifr_name);
	if(ifp == NULL) {
		spinlock_unlock_irqrestore(&net_lock, flags);
		return ENXIO;
	}
	ia = in_ifaddr_of(ifp);
	switch(cmd) {
	case SIOCGIFADDR:
		if(ia == NULL) error = EADDRNOTAVAIL;
		else {
			int l = sizeof(struct sockaddr_in);
			fill_sin(&ifr->ifr_addr, &l, ia->ia_addr, 0);
		}
		break;
	case SIOCSIFADDR:
	{
		struct sockaddr_in* sin	 = (struct sockaddr_in*)&ifr->ifr_addr;
		u_int32_t	    mask = ia != NULL ? ia->ia_mask : 0;

		error = in_setaddr(ifp, ntohl(sin->sin_addr.s_addr), mask);
		break;
	}
	case SIOCGIFNETMASK:
		if(ia == NULL) error = EADDRNOTAVAIL;
		else {
			int l = sizeof(struct sockaddr_in);
			fill_sin(&ifr->ifr_netmask, &l, ia->ia_mask, 0);
		}
		break;
	case SIOCSIFNETMASK:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)&ifr->ifr_netmask;

		if(ia == NULL) error = EADDRNOTAVAIL;
		else
			error = in_setaddr(ifp, ia->ia_addr, ntohl(sin->sin_addr.s_addr));
		break;
	}
	case SIOCGIFBRDADDR:
		if(ia == NULL) error = EADDRNOTAVAIL;
		else {
			int l = sizeof(struct sockaddr_in);
			fill_sin(&ifr->ifr_broadaddr, &l, ia->ia_broadaddr, 0);
		}
		break;
	case SIOCGIFFLAGS:
		ifr->ifr_flags = ifp->if_flags;
		break;
	case SIOCSIFFLAGS:
		ifp->if_flags = (ifp->if_flags & ~IFF_UP) | (ifr->ifr_flags & IFF_UP);
		break;
	case SIOCGIFMTU:
		ifr->ifr_mtu = ifp->if_mtu;
		break;
	case SIOCGIFHWADDR:
		memset(&ifr->ifr_hwaddr, 0, sizeof(ifr->ifr_hwaddr));
		ifr->ifr_hwaddr.sa_len	  = 6;
		ifr->ifr_hwaddr.sa_family = AF_LINK;
		memcpy(ifr->ifr_hwaddr.sa_data, ifp->if_enaddr, 6);
		break;
	case SIOCSIFGW:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)&ifr->ifr_addr;

		error = rt_add(0, 0, ntohl(sin->sin_addr.s_addr), ifp, RTF_GATEWAY);
		break;
	}
	default:
		error = ENOTTY;
		break;
	}
	spinlock_unlock_irqrestore(&net_lock, flags);
	return error;
}
