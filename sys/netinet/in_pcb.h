#ifndef __NETINET_IN_PCB_H__
#define __NETINET_IN_PCB_H__

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/waiter.h>
#include <sys/select.h>
#include <netinet/in.h>

struct tcpcb;

#define INP_REUSEADDR  0x01
#define INP_CONNECTED  0x02 /* UDP connected / TCP foreign set */
#define INP_LISTENING  0x04
#define INP_CLOSED     0x08 /* detach in progress */
#define INP_SHUT_RD    0x10
#define INP_SHUT_WR    0x20
#define INP_RD_EOF     0x40
#define INP_WR_BROKEN  0x80
#define INP_CONNECTING 0x100
#define INP_KEEPALIVE  0x200
#define INP_BROADCAST  0x400
#define INP_DONTROUTE  0x800
#define INP_OOBINLINE  0x1000
#define INP_LINGER     0x2000

struct inpcb {
	struct inpcb*  inp_next;
	struct socket* inp_socket;
	int	       inp_proto; /* IPPROTO_UDP / IPPROTO_TCP */
	u_int32_t      inp_laddr; /* host byte order, 0 = any */
	u_int32_t      inp_faddr; /* host byte order */
	u_short	       inp_lport; /* host byte order */
	u_short	       inp_fport; /* host byte order */
	int	       inp_flags;
	int	       inp_error;  /* pending async error */
	int	       inp_linger; /* SO_LINGER seconds */

	struct sockbuf inp_rcv;
	struct sockbuf inp_snd; /* TCP: unacked + unsent bytes */

	waiter_t       inp_rwait;
	waiter_t       inp_wwait;
	waiter_t       inp_cwait; /* connect / accept */
	struct selinfo inp_sel_read;
	struct selinfo inp_sel_write;

	/* listener accept queue (sockets, via inp_nextq) */
	struct socket* inp_queue;
	struct inpcb*  inp_nextq;
	struct inpcb*  inp_parent; /* listener, for queued conns */
	int	       inp_qlen;
	int	       inp_backlog;

	struct tcpcb* inp_tcb;
};

struct inpcbhead {
	struct inpcb* head;
};

#ifdef __KERNEL__
extern struct inpcbhead udb;
extern struct inpcbhead tcb;
extern struct inpcbhead ripcb;
struct inpcbhead*	in_pcbhead_of(int proto);

struct inpcb* in_pcblookup(struct inpcbhead* head, u_int32_t faddr, u_short fport, u_int32_t laddr, u_short lport);
int	      in_pcbbind(struct inpcb* inp, u_int32_t addr, u_short port);
int	      in_pcbconnect(struct inpcb* inp, u_int32_t addr, u_short port);
void	      in_pcbdetach(struct inpcb* inp);
int	      in_pcballoc(struct socket* so, struct inpcbhead* head, int proto);
u_short	      in_ephemeral_port(struct inpcbhead* head);
#endif

#endif
