#ifndef __SYS_NET_LWIPOPTS_H__
#define __SYS_NET_LWIPOPTS_H__

/*
 * lwIP configuration for the Marc kernel.
 *
 * The kernel uses the raw API from a single network thread; all entry
 * points are serialized by the net_lwip mutex.
 */

#define NO_SYS			 1
#define SYS_LIGHTWEIGHT_PROT	 0

#define LWIP_SOCKET		 0
#define LWIP_NETCONN		 0
#define LWIP_NETIF_API		 0
#define LWIP_COMPAT_SOCKETS	 0
#define LWIP_POSIX_SOCKETS_IO_NAMES 0

#define LWIP_TIMERS		 1
#define LWIP_IPV4		 1
#define LWIP_IPV6		 0
#define LWIP_ARP		 1
#define ETHARP_SUPPORT_STATIC_ENTRIES 1
#define LWIP_ETHERNET		 1
#define LWIP_ICMP		 1
#define LWIP_RAW		 1
#define LWIP_UDP		 1
#define LWIP_TCP		 1

#define LWIP_DHCP		 0
#define LWIP_AUTOIP		 0
#define LWIP_DNS		 0
#define LWIP_IGMP		 0
#define LWIP_IPV4_REASS		 1

#define LWIP_NETIF_LOOPBACK	 1
#define LWIP_HAVE_LOOPIF	 1
#define LWIP_NETIF_HOSTNAME	 1
#define LWIP_NETIF_STATUS_CALLBACK 0
#define LWIP_NETIF_LINK_CALLBACK 0
#define LWIP_NETIF_REMOVE_CALLBACK 0

#define LWIP_STATS		 0
#define LWIP_DEBUG		 0

#define MEM_ALIGNMENT		 4
#define MEM_SIZE		 (96 * 1024)
#define MEMP_NUM_PBUF		 32
#define MEMP_NUM_RAW_PCB	 4
#define MEMP_NUM_UDP_PCB	 8
#define MEMP_NUM_TCP_PCB	 16
#define MEMP_NUM_TCP_PCB_LISTEN	 8
#define MEMP_NUM_TCP_SEG	 32
#define MEMP_NUM_REASSDATA	 8
#define PBUF_POOL_SIZE		 32
#define PBUF_POOL_BUFSIZE	 1536
#define IP_REASS_MAX_PBUFS	 8

#define TCP_MSS			 1460
#define TCP_WND			 (4 * TCP_MSS)
#define TCP_SND_BUF		 (4 * TCP_MSS)
#define TCP_SND_QUEUELEN	 16
#define TCP_QUEUE_OOSEQ		 0
#define LWIP_TCP_KEEPALIVE	 0
#define LWIP_WND_SCALE		 0

#define LWIP_CALLBACK_API	 1
#define LWIP_NETIF_TX_SINGLE_PBUF 0

#define LWIP_SO_RCVTIMEO	 0
#define LWIP_SO_SNDTIMEO	 0
#define LWIP_SO_REUSE		 0
#define LWIP_SO_RCVBUF		 0
#define LWIP_SO_LINGER		 0
#define LWIP_SO_BROADCAST	 0

#define LWIP_CHKSUM_ALGORITHM	 3

#endif
