#ifndef __NETINET_TCP_VAR_H__
#define __NETINET_TCP_VAR_H__

#include <sys/types.h>
#include "tcp_fsm.h"

struct inpcb;
struct mbuf;

#define TCP_MSS_DEFAULT 536
#define TCP_WND_DEFAULT 16384
#define TCP_SNDBUF	16384
#define TCP_RCVBUF	16384

struct tcpcb {
	struct inpcb* t_inpcb;
	int	      t_state;
	int	      t_flags;
#define TF_ACKNOW  0x01
#define TF_DELACK  0x02
#define TF_NODELAY 0x04

	u_int32_t snd_una; /* oldest unacknowledged */
	u_int32_t snd_nxt; /* next to send */
	u_int32_t snd_max; /* highest byte queued (exclusive) */
	u_int32_t snd_wnd; /* peer receive window */
	u_int32_t snd_wl1;
	u_int32_t snd_wl2;
	u_int32_t snd_bufseq; /* seq of inp_snd head byte */
	int	  t_fin_queued;
	int	  t_dupacks;
	u_int32_t iss;

	u_int32_t rcv_nxt; /* next expected */
	u_int32_t irs;
	u_short	  t_maxseg;

	int	      t_rxtshift;
	unsigned long t_rxttime; /* deadline tick, 0 = off */
	unsigned long t_delacktime;
	unsigned long t_2msltime;
	unsigned long t_idletime; /* last activity, for TIME_WAIT reap */
};

#define TCP_SEQ_LT(a, b)  ((int)((a) - (b)) < 0)
#define TCP_SEQ_LEQ(a, b) ((int)((a) - (b)) <= 0)
#define TCP_SEQ_GT(a, b)  ((int)((a) - (b)) > 0)
#define TCP_SEQ_GEQ(a, b) ((int)((a) - (b)) >= 0)

#ifdef __KERNEL__
void	      tcp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst);
void	      tcp_output(struct tcpcb* tp);
void	      tcp_timer(void); /* called by net thread, net_lock held */
void	      tcp_close(struct tcpcb* tp);
void	      tcp_sendseg(struct tcpcb* tp, u_int32_t seq, int flags, int dataoff, int datalen);
void	      tcp_respond(struct inpcb* inp, u_int32_t src, u_int32_t dst, u_short sport, u_short dport, u_int32_t seq, u_int32_t ack, int flags);
void	      tcp_drop(struct tcpcb* tp, int error);
struct tcpcb* tcp_newtcpcb(struct inpcb* inp);
void	      tcp_freetcpcb(struct tcpcb* tp);
u_int32_t     tcp_iss_next(void);
#endif

#endif
