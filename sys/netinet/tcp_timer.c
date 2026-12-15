#include <sys/types.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <sys/time.h>
#include "in_pcb.h"
#include "tcp_var.h"

#include <stddef.h>

#define TCP_TIME_WAIT_SECS 10
#define TCP_MAX_RXT_SHIFT  12

void tcp_timer(void) {
	struct inpcb* inp = tcb.head;

	while(inp != NULL) {
		struct inpcb* next = inp->inp_next;
		struct tcpcb* tp   = inp->inp_tcb;

		inp = next;
		if(tp == NULL) continue;

		if(tp->t_delacktime != 0 && (long)(ticks - tp->t_delacktime) >= 0) {
			tp->t_delacktime = 0;
			tp->t_flags |= TF_ACKNOW;
			tcp_output(tp);
			continue;
		}
		if(tp->t_state == TCPS_TIME_WAIT) {
			if(tp->t_2msltime != 0 && (long)(ticks - tp->t_2msltime) >= 0) {
				tcp_close(tp);
			}
			continue;
		}
		if(tp->t_rxttime != 0 && (long)(ticks - tp->t_rxttime) >= 0) {
			tp->t_rxttime = 0;
			if(tp->t_rxtshift >= TCP_MAX_RXT_SHIFT) {
				tcp_drop(tp, ETIMEDOUT);
				continue;
			}
			tp->t_rxtshift++;
			/* resend from oldest unacked */
			tp->snd_nxt = tp->snd_una;
			if(tp->t_state == TCPS_SYN_SENT || tp->t_state == TCPS_SYN_RECEIVED) {
				tp->snd_nxt = tp->iss;
			}
			tcp_output(tp);
			if(tp->t_rxttime == 0 && tp->t_state != TCPS_CLOSED &&
			   tp->snd_una != tp->snd_max) {
				tp->t_flags |= TF_ACKNOW;
				tcp_output(tp);
				tp->t_rxttime = ticks + ((unsigned long)hz << (tp->t_rxtshift > 6 ? 6 : tp->t_rxtshift));
			}
		}
	}
}
