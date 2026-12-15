#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/time.h>
#include <sys/inet_glue.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "in_pcb.h"
#include "ip_var.h"
#include "tcp_var.h"

#include <stddef.h>
#include <string.h>

static int parse_mss(struct mbuf* m, int off, int hlen) {
	unsigned char opt[40];
	int	      i, n = hlen - TCP_HDR_LEN;

	if(n <= 0) return 0;
	if(n > 40) n = 40;
	m_copydata(m, off + TCP_HDR_LEN, n, (char*)opt);
	for(i = 0; i + 1 < n;) {
		if(opt[i] == 0) break;
		if(opt[i] == 1) {
			i++;
			continue;
		}
		if(i + opt[i + 1] > n || opt[i + 1] < 2) break;
		if(opt[i] == 2 && opt[i + 1] == 4) {
			return (opt[i + 2] << 8) | opt[i + 3];
		}
		i += opt[i + 1];
	}
	return 0;
}

static void tcp_ack_advance(struct tcpcb* tp, u_int32_t ack) {
	struct inpcb* inp = tp->t_inpcb;

	if(TCP_SEQ_GT(ack, tp->snd_una) && TCP_SEQ_LEQ(ack, tp->snd_max)) {
		if(TCP_SEQ_GT(ack, tp->snd_bufseq)) {
			int drop = (int)(ack - tp->snd_bufseq);

			if(drop > (int)inp->inp_snd.sb_cc) drop = (int)inp->inp_snd.sb_cc;
			if(drop > 0) {
				sbdrop(&inp->inp_snd, drop);
				tp->snd_bufseq += (u_int32_t)drop;
			}
		}
		tp->snd_una    = ack;
		tp->t_dupacks  = 0;
		tp->t_rxtshift = 0;
		if(tp->snd_una == tp->snd_max) {
			tp->t_rxttime = 0;
		} else {
			tp->t_rxttime = ticks + (unsigned long)hz;
		}
		inp_wakeup_write(inp);
	} else if(ack == tp->snd_una && tp->snd_una != tp->snd_max) {
		if(++tp->t_dupacks >= 3) {
			tp->t_dupacks = 0;
			tp->snd_nxt   = tp->snd_una;
			tcp_output(tp);
		}
	}
}

static struct inpcb* tcp_newconn(struct inpcb* listener, u_int32_t src, u_short sport, u_int32_t dst, u_short dport, u_int32_t irs, int mss) {
	struct socket* so;
	struct inpcb*  inp;
	struct tcpcb*  tp;

	if(listener->inp_qlen >= listener->inp_backlog + 8) return NULL;
	so = inet_new_tcp_socket();
	if(so == NULL) return NULL;
	inp	       = (struct inpcb*)so->data;
	inp->inp_laddr = dst;
	inp->inp_lport = dport;
	inp->inp_faddr = src;
	inp->inp_fport = sport;
	inp->inp_flags |= INP_CONNECTED;
	inp->inp_parent = listener;

	tp = tcp_newtcpcb(inp);
	if(tp == NULL) {
		inet_close_socket_locked(so);
		return NULL;
	}
	tp->t_state    = TCPS_SYN_RECEIVED;
	tp->irs	       = irs;
	tp->rcv_nxt    = irs + 1;
	tp->iss	       = tcp_iss_next();
	tp->snd_una    = tp->iss;
	tp->snd_nxt    = tp->iss;
	tp->snd_max    = tp->iss + 1;
	tp->snd_bufseq = tp->iss + 1;
	if(mss > 0 && mss < tp->t_maxseg) tp->t_maxseg = (u_short)mss;
	if(mss > 1460) tp->t_maxseg = 1460;
	else if(mss > 0)
		tp->t_maxseg = (u_short)mss;

	inp->inp_nextq = NULL;
	if(listener->inp_queue == NULL) {
		listener->inp_queue = so;
	} else {
		struct inpcb* q = (struct inpcb*)listener->inp_queue->data;

		while(q->inp_nextq != NULL) q = q->inp_nextq;
		q->inp_nextq = inp;
	}
	listener->inp_qlen++;
	return inp;
}

void tcp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst) {
	struct tcphdr th;
	struct inpcb* inp;
	struct tcpcb* tp;
	int	      len = m->m_pkthdr.len - iphlen;
	int	      hlen, datalen, mss;
	u_int32_t     seq, ack;
	u_short	      sport, dport;

	if(len < TCP_HDR_LEN) {
		m_freem(m);
		return;
	}
	m_copydata(m, iphlen, TCP_HDR_LEN, (char*)&th);
	hlen = TH_OFF(&th) * 4;
	if(hlen < TCP_HDR_LEN || hlen > len) {
		m_freem(m);
		return;
	}
	{
		struct mbuf* seg = m;

		m_adj(m, iphlen);
		if(in_cksum_pseudo(m, len, src, dst, IPPROTO_TCP) != 0) {
			m_freem(m);
			return;
		}
	}
	sport	= ntohs(th.th_sport);
	dport	= ntohs(th.th_dport);
	seq	= ntohl(th.th_seq);
	ack	= ntohl(th.th_ack);
	datalen = len - hlen;
	mss	= parse_mss(m, 0, hlen);

	inp = in_pcblookup(&tcb, src, sport, dst, dport);
	if(inp == NULL || inp->inp_tcb == NULL) {
		if(!(th.th_flags & TH_RST)) {
			if(th.th_flags & TH_ACK) {
				tcp_respond(NULL, src, dst, sport, dport, ack, 0, TH_RST);
			} else {
				tcp_respond(NULL, src, dst, sport, dport, 0, seq + datalen + ((th.th_flags & TH_SYN) ? 1 : 0) + ((th.th_flags & TH_FIN) ? 1 : 0), TH_RST | TH_ACK);
			}
		}
		m_freem(m);
		return;
	}
	tp	       = inp->inp_tcb;
	tp->t_idletime = ticks;
	if(th.th_flags & TH_ACK) {
		tp->snd_wnd = ntohs(th.th_win);
	}

	/* listener: new SYN */
	if(tp->t_state == TCPS_LISTEN) {
		if(th.th_flags & TH_RST) {
			m_freem(m);
			return;
		}
		if(th.th_flags & TH_ACK) {
			tcp_respond(NULL, src, dst, sport, dport, ack, 0, TH_RST);
			m_freem(m);
			return;
		}
		if(!(th.th_flags & TH_SYN)) {
			m_freem(m);
			return;
		}
		{
			struct inpcb* ninp = tcp_newconn(inp, src, sport, dst, dport, seq, mss);

			m_freem(m);
			if(ninp != NULL) tcp_output(ninp->inp_tcb);
			return;
		}
	}

	if(th.th_flags & TH_RST) {
		m_freem(m);
		if(tp->t_state == TCPS_SYN_SENT) {
			if((th.th_flags & TH_ACK) && ack == tp->iss + 1) {
				tcp_drop(tp, ECONNREFUSED);
			}
			return;
		}
		if(tp->t_state == TCPS_SYN_RECEIVED && inp->inp_parent != NULL) {
			struct inpcb*  parent = inp->inp_parent;
			struct socket* so     = inp->inp_socket;

			/* unlink from queue */
			{
				struct inpcb** pp;
				struct socket* qso = parent->inp_queue;

				if(qso != NULL && (struct inpcb*)qso->data == inp) {
					parent->inp_queue = inp->inp_nextq ? inp->inp_nextq->inp_socket : NULL;
					parent->inp_qlen--;
				} else if(qso != NULL) {
					for(pp = &((struct inpcb*)qso->data)->inp_nextq; *pp != NULL; pp = &(*pp)->inp_nextq) {
						if(*pp == inp) {
							*pp = inp->inp_nextq;
							parent->inp_qlen--;
							break;
						}
					}
				}
			}
			inp->inp_parent = NULL;
			tp->t_state	= TCPS_CLOSED;
			if(so != NULL) inet_close_socket_locked(so);
			return;
		}
		tcp_drop(tp, ECONNRESET);
		return;
	}

	/* SYN in synchronized states: challenge ACK / ignore */
	if((th.th_flags & TH_SYN) && tp->t_state != TCPS_SYN_SENT) {
		if(tp->t_state == TCPS_SYN_RECEIVED && seq == tp->irs) {
			tp->snd_nxt = tp->iss;
			tcp_output(tp);
		} else {
			tp->t_flags |= TF_ACKNOW;
			tcp_output(tp);
		}
		m_freem(m);
		return;
	}

	if(tp->t_state == TCPS_SYN_SENT) {
		if(th.th_flags & TH_ACK) {
			if(ack != tp->iss + 1) {
				tcp_respond(NULL, src, dst, sport, dport, ack, 0, TH_RST);
				m_freem(m);
				return;
			}
			tp->snd_una = ack;
		}
		if(th.th_flags & TH_SYN) {
			tp->irs	    = seq;
			tp->rcv_nxt = seq + 1;
			if(mss > 0) tp->t_maxseg = (u_short)(mss > 1460 ? 1460 : mss);
			if(th.th_flags & TH_ACK) {
				tp->t_state    = TCPS_ESTABLISHED;
				tp->t_rxttime  = 0;
				tp->t_rxtshift = 0;
				inp->inp_flags &= ~INP_CONNECTING;
				inp_wakeup_conn(inp);
				tp->t_flags |= TF_ACKNOW;
				tcp_output(tp);
			} else {
				tp->t_state = TCPS_SYN_RECEIVED;
				tp->snd_nxt = tp->iss;
				tcp_output(tp);
			}
		}
		m_freem(m);
		return;
	}

	if(tp->t_state == TCPS_SYN_RECEIVED) {
		if((th.th_flags & TH_ACK) && ack == tp->iss + 1) {
			tp->snd_una    = ack;
			tp->t_state    = TCPS_ESTABLISHED;
			tp->t_rxttime  = 0;
			tp->t_rxtshift = 0;
			if(inp->inp_parent != NULL) inp_wakeup_conn(inp->inp_parent);
			/* fall through for data */
		} else {
			m_freem(m);
			return;
		}
	}

	if(th.th_flags & TH_ACK) {
		u_int32_t finseq = tp->snd_bufseq + inp->inp_snd.sb_cc + (tp->t_fin_queued ? 1 : 0);

		tcp_ack_advance(tp, ack);
		if(tp->t_fin_queued && ack == finseq) {
			if(tp->t_state == TCPS_FIN_WAIT_1) tp->t_state = TCPS_FIN_WAIT_2;
			else if(tp->t_state == TCPS_CLOSING) {
				tp->t_state    = TCPS_TIME_WAIT;
				tp->t_2msltime = ticks + 10 * (unsigned long)hz;
				tp->t_rxttime  = 0;
			} else if(tp->t_state == TCPS_LAST_ACK) {
				m_freem(m);
				tcp_drop(tp, 0);
				return;
			}
		}
	}

	if(datalen > 0) {
		if(TCP_SEQ_LT(seq, tp->rcv_nxt)) {
			int trim = (int)(tp->rcv_nxt - seq);

			if(trim >= datalen) {
				datalen = 0;
			} else {
				seq += (u_int32_t)trim;
				datalen -= trim;
				m_adj(m, hlen + trim);
				hlen = 0;
			}
		}
		if(datalen > 0 && seq == tp->rcv_nxt &&
		   tp->t_state != TCPS_CLOSE_WAIT && tp->t_state != TCPS_LAST_ACK &&
		   tp->t_state != TCPS_TIME_WAIT) {
			int space = (int)inp->inp_rcv.sb_hiwat - (int)inp->inp_rcv.sb_cc;
			int take  = datalen;

			if(hlen > 0) m_adj(m, hlen);
			if(take > space) take = space;
			if(take < 0) take = 0;
			if(take < datalen) m_adj(m, take - datalen);
			m->m_pkthdr.len = take;
			if(inp->inp_flags & INP_SHUT_RD) {
				m_freem(m);
			} else if(take > 0) {
				/* sbappend expects MT_DATA chain */
				struct mbuf* n;

				for(n = m; n != NULL; n = n->m_next) n->m_type = MT_DATA;
				sbappend(&inp->inp_rcv, m);
				m = NULL;
				inp_wakeup_read(inp);
			} else {
				m_freem(m);
			}
			tp->rcv_nxt += (u_int32_t)take;
			if(take == datalen) {
				/* delayed ACK unless PUSH/full */
				if(th.th_flags & TH_PUSH) {
					tp->t_flags |= TF_ACKNOW;
				} else {
					tp->t_flags |= TF_DELACK;
					if(tp->t_delacktime == 0) tp->t_delacktime = ticks + (unsigned long)hz / 5;
				}
			} else {
				tp->t_flags |= TF_ACKNOW;
			}
			datalen = 0;
		} else if(datalen > 0) {
			/* out of order or closed: ACK current */
			tp->t_flags |= TF_ACKNOW;
		}
	}

	if(th.th_flags & TH_FIN) {
		u_int32_t finseq = seq + (u_int32_t)(len - hlen > 0 && datalen == 0 ? 0 : datalen);

		finseq = ntohl(th.th_seq) + (u_int32_t)(len - (TH_OFF(&th) * 4));
		if(finseq == tp->rcv_nxt) {
			tp->rcv_nxt++;
			inp->inp_flags |= INP_RD_EOF;
			inp_wakeup_read(inp);
			switch(tp->t_state) {
			case TCPS_ESTABLISHED:
				tp->t_state = TCPS_CLOSE_WAIT;
				break;
			case TCPS_FIN_WAIT_1:
				/* FIN acked? */
				if(tp->snd_una == tp->snd_bufseq + inp->inp_snd.sb_cc + 1) {
					tp->t_state    = TCPS_TIME_WAIT;
					tp->t_2msltime = ticks + 10 * (unsigned long)hz;
					tp->t_rxttime  = 0;
				} else {
					tp->t_state = TCPS_CLOSING;
				}
				break;
			case TCPS_FIN_WAIT_2:
				tp->t_state    = TCPS_TIME_WAIT;
				tp->t_2msltime = ticks + 10 * (unsigned long)hz;
				tp->t_rxttime  = 0;
				break;
			default:
				break;
			}
			tp->t_flags |= TF_ACKNOW;
		} else if(TCP_SEQ_LT(finseq, tp->rcv_nxt)) {
			tp->t_flags |= TF_ACKNOW; /* retransmitted FIN */
		}
	}

	if(m != NULL) m_freem(m);
	if(tp->t_flags & TF_ACKNOW) tcp_output(tp);
	else if(inp->inp_snd.sb_cc > 0)
		tcp_output(tp);
}
