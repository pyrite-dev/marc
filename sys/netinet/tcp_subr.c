#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/inet_glue.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "in_pcb.h"
#include "ip_var.h"
#include "tcp_var.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static u_int32_t iss_counter;

u_int32_t tcp_iss_next(void) {
	iss_counter += 0x10000 + (u_int32_t)(ticks & 0xffff);
	return iss_counter + (u_int32_t)ticks * 250000;
}

struct tcpcb* tcp_newtcpcb(struct inpcb* inp) {
	struct tcpcb* tp = malloc(sizeof(*tp));

	if(tp == NULL) return NULL;
	memset(tp, 0, sizeof(*tp));
	tp->t_inpcb  = inp;
	tp->t_state  = TCPS_CLOSED;
	tp->t_maxseg = TCP_MSS_DEFAULT;
	tp->snd_wnd  = TCP_WND_DEFAULT;
	inp->inp_tcb = tp;
	return tp;
}

void tcp_freetcpcb(struct tcpcb* tp) {
	if(tp == NULL) return;
	if(tp->t_inpcb != NULL) tp->t_inpcb->inp_tcb = NULL;
	free(tp);
}

void tcp_sendseg(struct tcpcb* tp, u_int32_t seq, int flags, int dataoff, int datalen) {
	struct inpcb*  inp = tp->t_inpcb;
	struct mbuf*   m;
	struct tcphdr* th;
	int	       hlen = TCP_HDR_LEN;
	int	       win;

	MGETHDR(m, M_DONTWAIT, MT_DATA);
	if(m == NULL) return;
	if(datalen + hlen + 64 > MHLEN && !m_clget(m, M_DONTWAIT)) {
		m_freem(m);
		return;
	}
	m->m_data += 64; /* IP + ether headroom */
	th = mtod(m, struct tcphdr*);
	memset(th, 0, TCP_HDR_LEN);
	th->th_sport = htons(inp->inp_lport);
	th->th_dport = htons(inp->inp_fport);
	th->th_seq   = htonl(seq);
	if(flags & TH_ACK) th->th_ack = htonl(tp->rcv_nxt);
	th->th_flags = (unsigned char)flags;

	if(flags & TH_SYN) {
		unsigned char* opt = (unsigned char*)th + TCP_HDR_LEN;

		opt[0] = 2; /* MSS */
		opt[1] = 4;
		opt[2] = 1460 >> 8;
		opt[3] = 1460 & 0xff;
		hlen += 4;
	}
	th->th_offx2 = (unsigned char)((hlen / 4) << 4);

	win = (int)inp->inp_rcv.sb_hiwat - (int)inp->inp_rcv.sb_cc;
	if(win < 0) win = 0;
	if(win > 65535) win = 65535;
	th->th_win = htons((unsigned short)win);

	if(datalen > 0) {
		m_copydata(inp->inp_snd.sb_mb, dataoff, datalen, (char*)th + hlen);
	}
	m->m_len	= hlen + datalen;
	m->m_pkthdr.len = hlen + datalen;
	th->th_sum	= 0;
	{
		unsigned short sum = in_cksum_pseudo(m, hlen + datalen, inp->inp_laddr, inp->inp_faddr, IPPROTO_TCP);

		th->th_sum = htons(sum == 0 ? 0xffff : sum);
	}
	ip_output(m, inp->inp_laddr, inp->inp_faddr, IPPROTO_TCP);
	tp->t_idletime = ticks;
}

void tcp_respond(struct inpcb* inp, u_int32_t src, u_int32_t dst, u_short sport, u_short dport, u_int32_t seq, u_int32_t ack, int flags) {
	struct mbuf*   m;
	struct tcphdr* th;

	MGETHDR(m, M_DONTWAIT, MT_DATA);
	if(m == NULL) return;
	m->m_data += 64;
	th = mtod(m, struct tcphdr*);
	memset(th, 0, TCP_HDR_LEN);
	th->th_sport	= htons(dport);
	th->th_dport	= htons(sport);
	th->th_seq	= htonl(seq);
	th->th_ack	= htonl(ack);
	th->th_offx2	= (TCP_HDR_LEN / 4) << 4;
	th->th_flags	= (unsigned char)flags;
	m->m_len	= TCP_HDR_LEN;
	m->m_pkthdr.len = TCP_HDR_LEN;
	th->th_sum	= 0;
	{
		unsigned short sum = in_cksum_pseudo(m, TCP_HDR_LEN, dst, src, IPPROTO_TCP);

		th->th_sum = htons(sum == 0 ? 0xffff : sum);
	}
	ip_output(m, dst, src, IPPROTO_TCP);
}

void tcp_drop(struct tcpcb* tp, int error) {
	struct inpcb* inp = tp->t_inpcb;

	if(tp->t_state != TCPS_CLOSED && tp->t_state != TCPS_LISTEN &&
	   tp->t_state != TCPS_SYN_SENT && error != 0) {
		tcp_sendseg(tp, tp->snd_nxt, TH_RST | TH_ACK, 0, 0);
	}
	tp->t_state	 = TCPS_CLOSED;
	tp->t_rxttime	 = 0;
	tp->t_delacktime = 0;
	if(error != 0 && inp->inp_error == 0) inp->inp_error = error;
	inp->inp_flags |= INP_RD_EOF | INP_WR_BROKEN;
	inp->inp_flags &= ~INP_CONNECTING;
	inp_wakeup_read(inp);
	inp_wakeup_write(inp);
	inp_wakeup_conn(inp);
	if(inp->inp_parent != NULL) inp_wakeup_conn(inp->inp_parent);
	if(inp->inp_socket == NULL) {
		/* orphaned (TIME_WAIT/CLOSED after close): reap */
		struct socket* so = NULL;

		tcp_freetcpcb(tp);
		in_pcbdetach(inp);
	}
}

void tcp_close(struct tcpcb* tp) {
	struct inpcb* inp = tp->t_inpcb;

	tp->t_state = TCPS_CLOSED;
	if(inp->inp_socket == NULL) {
		tcp_freetcpcb(tp);
		in_pcbdetach(inp);
	}
}
