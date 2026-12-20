#include <sys/types.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "in_pcb.h"
#include "tcp_var.h"

#include <stddef.h>

static unsigned long rto_ticks(struct tcpcb* tp) {
	unsigned long base  = (unsigned long)hz; /* 1s */
	int	      shift = tp->t_rxtshift;

	if(shift > 6) shift = 6;
	return base << shift;
}

static void arm_rxt(struct tcpcb* tp) {
	if(tp->t_rxttime == 0) tp->t_rxttime = ticks + rto_ticks(tp);
}

void tcp_output(struct tcpcb* tp) {
	struct inpcb* inp = tp->t_inpcb;
	int	      sendack;
	int	      guard;

	if(((unsigned long)inp & 3) != 0 || (unsigned long)inp >= 0x40000000UL ||
	   inp->inp_tcb != tp) {
		kprintf("tcp_output corrupt: tp 0x%lx inp 0x%lx state %d\r\n",
			(unsigned long)tp, (unsigned long)inp, tp->t_state);
		panic("tcp_output corrupt");
	}
	sendack = (tp->t_flags & TF_ACKNOW) != 0;

	tp->t_flags &= ~(TF_ACKNOW | TF_DELACK);
	tp->t_delacktime = 0;

	if(tp->t_state == TCPS_CLOSED || tp->t_state == TCPS_LISTEN) return;

	/* SYN (re)transmission */
	if(tp->t_state == TCPS_SYN_SENT || tp->t_state == TCPS_SYN_RECEIVED) {
		if(tp->snd_nxt == tp->iss) {
			int flags = TH_SYN;

			if(tp->t_state == TCPS_SYN_RECEIVED) flags |= TH_ACK;
			tcp_sendseg(tp, tp->iss, flags, 0, 0);
			tp->snd_nxt = tp->iss + 1;
			arm_rxt(tp);
		} else if(sendack) {
			tcp_sendseg(tp, tp->snd_nxt, TH_ACK, 0, 0);
		}
		return;
	}

	for(guard = 0; guard < 64; guard++) {
		u_int32_t data_end = tp->snd_bufseq + inp->inp_snd.sb_cc;
		u_int32_t win_end  = tp->snd_una + tp->snd_wnd;
		int	  flags	   = TH_ACK;
		int	  datalen  = 0;
		int	  fin	   = 0;

		if(TCP_SEQ_LT(tp->snd_nxt, data_end)) {
			u_int32_t can = data_end - tp->snd_nxt;

			if(tp->snd_wnd == 0) {
				can = 1; /* persist probe */
			} else if(TCP_SEQ_LT(tp->snd_nxt, win_end)) {
				u_int32_t wcan = win_end - tp->snd_nxt;

				if(can > wcan) can = wcan;
			} else {
				can = 0;
			}
			if(can > tp->t_maxseg) can = tp->t_maxseg;
			datalen = (int)can;
		}
		if(tp->t_fin_queued && tp->snd_nxt + (u_int32_t)datalen == data_end &&
		   tp->t_state != TCPS_TIME_WAIT && tp->t_state != TCPS_FIN_WAIT_2) {
			fin = 1;
		}
		if(datalen == 0 && !fin) break;
		if(datalen > 0) flags |= TH_PUSH;
		if(fin) flags |= TH_FIN;
		tcp_sendseg(tp, tp->snd_nxt, flags,
			    (int)(tp->snd_nxt - tp->snd_bufseq), datalen);
		tp->snd_nxt += (u_int32_t)datalen + (fin ? 1 : 0);
		if(tp->snd_nxt > tp->snd_max) tp->snd_max = tp->snd_nxt;
		sendack = 0;
		arm_rxt(tp);
		if(fin) {
			if(tp->t_state == TCPS_ESTABLISHED) tp->t_state = TCPS_FIN_WAIT_1;
			else if(tp->t_state == TCPS_CLOSE_WAIT)
				tp->t_state = TCPS_LAST_ACK;
			break;
		}
		if(datalen == 0) break;
	}

	if(sendack) tcp_sendseg(tp, tp->snd_nxt, TH_ACK, 0, 0);
}
