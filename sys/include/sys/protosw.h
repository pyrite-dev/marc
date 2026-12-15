#ifndef __SYS_PROTOSW_H__
#define __SYS_PROTOSW_H__

struct mbuf;
struct socket;
struct sockaddr;
struct uio;

#define PR_ATOMIC	0x01
#define PR_ADDR		0x02
#define PR_CONNREQUIRED 0x04
#define PR_WANTRCVD	0x08
#define PR_RIGHTS	0x10

struct protosw {
	int pr_type;	 /* SOCK_STREAM / SOCK_DGRAM */
	int pr_protocol; /* IPPROTO_* */
	int pr_flags;
	int (*pr_usrreq)(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control);
	void (*pr_input)(struct mbuf* m, int iphlen, unsigned int src, unsigned int dst);
	void (*pr_init)(void);
};

/* pr_usrreq request codes (Lite2 numbering, subset) */
#define PRU_ATTACH     0
#define PRU_DETACH     1
#define PRU_BIND       2
#define PRU_LISTEN     3
#define PRU_CONNECT    4
#define PRU_ACCEPT     5
#define PRU_DISCONNECT 6
#define PRU_SHUTDOWN   7
#define PRU_SEND       8
#define PRU_ABORT      9
#define PRU_SOCKADDR   10
#define PRU_PEERADDR   11

#ifdef __KERNEL__
extern struct protosw inetsw[];
extern int	      inetsw_count;
struct protosw*	      inet_proto(int type, int protocol);
#endif

#endif
