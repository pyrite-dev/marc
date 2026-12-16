#ifndef __NET_IF_H__
#define __NET_IF_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/spinlock.h>
#include <sys/ioctl.h>

#define IFNAMSIZ 16

/* if_flags */
#define IFF_UP		0x0001 /* interface is up */
#define IFF_BROADCAST	0x0002 /* broadcast address valid */
#define IFF_LOOPBACK	0x0008 /* is a loopback net */
#define IFF_POINTOPOINT 0x0010 /* interface is point-to-point link */
#define IFF_RUNNING	0x0040 /* resources allocated */
#define IFF_MULTICAST	0x8000 /* supports multicast */

#define IFQ_MAXLEN 50 /* default send queue limit, as Lite2 */

struct mbuf;
struct ifnet;
struct rtentry;

struct ifqueue {
	struct mbuf* ifq_head;
	struct mbuf* ifq_tail;
	int	     ifq_len;
	int	     ifq_maxlen;
	int	     ifq_drops;
	spinlock_t   ifq_lock;
};

struct ifaddr {
	struct ifaddr*	 ifa_next;
	struct ifnet*	 ifa_ifp;
	struct sockaddr* ifa_addr;    /* interface address */
	struct sockaddr* ifa_dstaddr; /* broadcast / peer address */
	struct sockaddr* ifa_netmask; /* subnet mask */
};

struct ifnet {
	struct ifnet* if_next;		 /* list of all interfaces */
	char	      if_name[IFNAMSIZ]; /* e.g. "lo", "ne" */
	int	      if_unit;		 /* unit number */
	int	      if_index;		 /* 1-based, if_attach order */
	int	      if_mtu;
	int	      if_flags;	  /* IFF_* */
	int	      if_type;	  /* IFT_* */
	int	      if_hdrlen;  /* link header length */
	int	      if_addrlen; /* link address length */
	int	      if_metric;

	struct ifqueue if_snd;	    /* output queue */
	struct ifaddr* if_addrlist; /* addresses */

	int (*if_output)(struct ifnet* ifp, struct mbuf* m, struct sockaddr* dst, struct rtentry* rt);
	void (*if_start)(struct ifnet* ifp);
	int (*if_ioctl)(struct ifnet* ifp, unsigned long cmd, void* data);

	void* if_softc;

	unsigned char if_enaddr[6];

	unsigned long if_ipackets;
	unsigned long if_opackets;
	unsigned long if_ierrors;
	unsigned long if_oerrors;
	unsigned long if_collisions;
	unsigned long if_ibytes;
	unsigned long if_obytes;
};

#define IFT_ETHER 0x6
#define IFT_LOOP  0x18

struct ifreq {
	char ifr_name[IFNAMSIZ];
	union {
		struct sockaddr ifru_addr;
		struct sockaddr ifru_dstaddr;
		struct sockaddr ifru_broadaddr;
		struct sockaddr ifru_netmask;
		struct sockaddr ifru_hwaddr;
		int		ifru_flags;
		int		ifru_metric;
		int		ifru_mtu;
	} ifr_ifru;
};
#define ifr_addr      ifr_ifru.ifru_addr
#define ifr_dstaddr   ifr_ifru.ifru_dstaddr
#define ifr_broadaddr ifr_ifru.ifru_broadaddr
#define ifr_netmask   ifr_ifru.ifru_netmask
#define ifr_hwaddr    ifr_ifru.ifru_hwaddr
#define ifr_flags     ifr_ifru.ifru_flags
#define ifr_metric    ifr_ifru.ifru_metric
#define ifr_mtu	      ifr_ifru.ifru_mtu

struct ifconf {
	int ifc_len; /* size of buffer / bytes filled */
	union {
		char*	      ifcu_buf;
		struct ifreq* ifcu_req;
	} ifc_ifcu;
};
#define ifc_buf ifc_ifcu.ifcu_buf
#define ifc_req ifc_ifcu.ifcu_req

#define SIOCGIFADDR    _IOWR('i', 12, struct ifreq)
#define SIOCSIFADDR    _IOW('i', 13, struct ifreq)
#define SIOCGIFFLAGS   _IOWR('i', 14, struct ifreq)
#define SIOCSIFFLAGS   _IOW('i', 15, struct ifreq)
#define SIOCGIFNETMASK _IOWR('i', 16, struct ifreq)
#define SIOCSIFNETMASK _IOW('i', 17, struct ifreq)
#define SIOCSIFGW      _IOW('i', 18, struct ifreq) /* default gw via if */
#define SIOCGIFCONF    _IOWR('i', 19, struct ifconf)
#define SIOCGIFMTU     _IOWR('i', 20, struct ifreq)
#define SIOCGIFHWADDR  _IOWR('i', 21, struct ifreq)
#define SIOCGIFBRDADDR _IOWR('i', 22, struct ifreq)

struct ifdatareq {
	char	      ifdr_name[IFNAMSIZ];
	int	      ifdr_flags; /* IFF_* */
	int	      ifdr_mtu;
	unsigned long ifdr_ipackets;
	unsigned long ifdr_opackets;
	unsigned long ifdr_ierrors;
	unsigned long ifdr_oerrors;
	unsigned long ifdr_collisions;
	unsigned long ifdr_ibytes;
	unsigned long ifdr_obytes;
};

#define SIOCGIFDATA _IOWR('i', 26, struct ifdatareq)

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct ifnet* ifnet; /* head of interface list */

void	      if_init(void); /* call once, before device attach */
void	      if_attach(struct ifnet* ifp);
struct ifnet* ifunit(const char* name);
struct ifnet* if_by_index(int index);

int	     if_enqueue(struct ifnet* ifp, struct mbuf* m);
struct mbuf* if_dequeue(struct ifnet* ifp);
int	     if_qempty(struct ifnet* ifp);
#endif

__END_EXTERN_C__

#endif
