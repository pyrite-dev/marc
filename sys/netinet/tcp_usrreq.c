#include <sys/types.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <sys/protosw.h>
#include <netinet/in.h>
#include "in_pcb.h"
#include "tcp_var.h"

#include <stddef.h>

int tcp_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control) {
	struct inpcb* inp = (struct inpcb*)so->data;
	struct tcpcb* tp  = inp != NULL ? inp->inp_tcb : NULL;

	switch(req) {
	case PRU_ATTACH:
	{
		int error = in_pcballoc(so, &tcb, IPPROTO_TCP);

		if(error != 0) return error;
		inp = (struct inpcb*)so->data;
		if(tcp_newtcpcb(inp) == NULL) {
			so->data = NULL;
			in_pcbdetach(inp);
			return ENOMEM;
		}
		return 0;
	}
	case PRU_BIND:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)nam;

		return in_pcbbind(inp, ntohl(sin->sin_addr.s_addr), ntohs(sin->sin_port));
	}
	case PRU_LISTEN:
		if(tp->t_state != TCPS_CLOSED) return EINVAL;
		if(inp->inp_lport == 0) {
			int error = in_pcbbind(inp, 0, 0);

			if(error != 0) return error;
		}
		tp->t_state = TCPS_LISTEN;
		inp->inp_flags |= INP_LISTENING;
		return 0;
	case PRU_CONNECT:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)nam;
		int		    error;

		if(tp->t_state != TCPS_CLOSED) return EISCONN;
		error = in_pcbconnect(inp, ntohl(sin->sin_addr.s_addr), ntohs(sin->sin_port));
		if(error != 0) return error;
		tp->iss	       = tcp_iss_next();
		tp->snd_una    = tp->iss;
		tp->snd_nxt    = tp->iss;
		tp->snd_max    = tp->iss + 1;
		tp->snd_bufseq = tp->iss + 1;
		tp->t_state    = TCPS_SYN_SENT;
		inp->inp_flags |= INP_CONNECTING;
		inp->inp_error = 0;
		tcp_output(tp);
		return 0;
	}
	case PRU_SHUTDOWN:
		if(tp->t_state == TCPS_ESTABLISHED || tp->t_state == TCPS_CLOSE_WAIT ||
		   tp->t_state == TCPS_SYN_SENT || tp->t_state == TCPS_SYN_RECEIVED) {
			tp->t_fin_queued = 1;
			if(tp->t_state == TCPS_ESTABLISHED || tp->t_state == TCPS_CLOSE_WAIT) {
				tcp_output(tp);
			}
		}
		return 0;
	case PRU_ABORT:
		tcp_drop(tp, ECONNABORTED);
		return 0;
	default:
		return EOPNOTSUPP;
	}
}
