#include <sys/types.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <netinet/in.h>
#include "in_pcb.h"
#include "in_var.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct inpcbhead udb;
struct inpcbhead tcb;
struct inpcbhead ripcb;

struct inpcbhead* in_pcbhead_of(int proto) {
	if(proto == IPPROTO_TCP) return &tcb;
	if(proto == IPPROTO_UDP) return &udb;
	return &ripcb;
}

static u_short next_ephemeral = 49152;

int in_pcballoc(struct socket* so, struct inpcbhead* head, int proto) {
	struct inpcb* inp = malloc(sizeof(*inp));

	if(inp == NULL) return ENOMEM;
	memset(inp, 0, sizeof(*inp));
	inp->inp_socket = so;
	inp->inp_proto	= proto;
	waiter_init(&inp->inp_rwait);
	waiter_init(&inp->inp_wwait);
	waiter_init(&inp->inp_cwait);
	sbreserve(&inp->inp_rcv, proto == IPPROTO_TCP ? 16384 : 16384);
	sbreserve(&inp->inp_snd, 16384);
	inp->inp_next = head->head;
	head->head    = inp;
	so->data      = inp;
	return 0;
}

void in_pcbdetach(struct inpcb* inp) {
	struct inpcbhead* head = in_pcbhead_of(inp->inp_proto);
	struct inpcb**	  pp;

	for(pp = &head->head; *pp != NULL; pp = &(*pp)->inp_next) {
		if(*pp == inp) {
			*pp = inp->inp_next;
			break;
		}
	}
	sbflush(&inp->inp_rcv);
	sbflush(&inp->inp_snd);
	free(inp);
}

struct inpcb* in_pcblookup(struct inpcbhead* head, u_int32_t faddr, u_short fport, u_int32_t laddr, u_short lport) {
	struct inpcb* inp;
	struct inpcb* wildcard = NULL;

	for(inp = head->head; inp != NULL; inp = inp->inp_next) {
		if(inp->inp_lport != lport) continue;
		if(inp->inp_laddr != 0 && inp->inp_laddr != laddr) continue;
		if(inp->inp_fport != 0) {
			if(inp->inp_fport == fport && inp->inp_faddr == faddr) return inp;
			continue;
		}
		if(wildcard == NULL) wildcard = inp;
	}
	return wildcard;
}

static int port_inuse(struct inpcb* self, u_int32_t addr, u_short port) {
	struct inpcbhead* head = in_pcbhead_of(self->inp_proto);
	struct inpcb*	  inp;

	for(inp = head->head; inp != NULL; inp = inp->inp_next) {
		if(inp == self || inp->inp_lport != port) continue;
		if(inp->inp_laddr == 0 || addr == 0 || inp->inp_laddr == addr) {
			/* TIME_WAIT pcbs do not block rebind */
			if(inp->inp_proto == IPPROTO_TCP && inp->inp_tcb != NULL &&
			   inp->inp_socket == NULL) continue;
			if((self->inp_flags & INP_REUSEADDR) && (inp->inp_flags & INP_REUSEADDR)) continue;
			return 1;
		}
	}
	return 0;
}

u_short in_ephemeral_port(struct inpcbhead* head) {
	int i;

	for(i = 0; i < 16384; i++) {
		u_short p = next_ephemeral++;

		if(next_ephemeral < 49152) next_ephemeral = 49152;
		{
			struct inpcb* inp;
			int	      used = 0;

			for(inp = udb.head; inp != NULL; inp = inp->inp_next)
				if(inp->inp_lport == p) used = 1;
			for(inp = tcb.head; inp != NULL; inp = inp->inp_next)
				if(inp->inp_lport == p) used = 1;
			if(!used) return p;
		}
	}
	return 0;
}

int in_pcbbind(struct inpcb* inp, u_int32_t addr, u_short port) {
	if(inp->inp_lport != 0) return EINVAL;
	if(addr != 0 && in_localaddr(addr) == NULL && addr != INADDR_BROADCAST) return EADDRNOTAVAIL;
	if(port == 0) {
		port = in_ephemeral_port(NULL);
		if(port == 0) return EADDRNOTAVAIL;
	} else if(port_inuse(inp, addr, port)) {
		return EADDRINUSE;
	}
	inp->inp_laddr = addr;
	inp->inp_lport = port;
	return 0;
}

int in_pcbconnect(struct inpcb* inp, u_int32_t addr, u_short port) {
	if(port == 0) return EADDRNOTAVAIL;
	if(inp->inp_lport == 0) {
		int error = in_pcbbind(inp, 0, 0);

		if(error != 0) return error;
	}
	if(inp->inp_laddr == 0) {
		inp->inp_laddr = in_selectsrc(addr);
		if(inp->inp_laddr == 0) return EADDRNOTAVAIL;
	}
	inp->inp_faddr = addr;
	inp->inp_fport = port;
	inp->inp_flags |= INP_CONNECTED;
	return 0;
}
