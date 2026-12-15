#ifndef __SYS_MBUF_H__
#define __SYS_MBUF_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <stddef.h>

#ifdef __KERNEL__
#define MSIZE	 256
#define MCLBYTES 2048
#define MCLSHIFT 11

#define M_WAIT	   0
#define M_DONTWAIT 1

/* mbuf types */
#define MT_FREE	   0
#define MT_DATA	   1
#define MT_HEADER  2
#define MT_SOCKET  3
#define MT_PCB	   4
#define MT_RTABLE  5
#define MT_HTABLE  6
#define MT_ATABLE  7
#define MT_SONAME  8
#define MT_ZOMBIE  9
#define MT_SOOPTS  10
#define MT_RIGHTS  11
#define MT_IFADDR  12
#define MT_CONTROL 13
#define MT_OOBDATA 14

/* mbuf flags */
#define M_EXT	 0x0001
#define M_PKTHDR 0x0002
#define M_EOR	 0x0004
#define M_PROTO1 0x0010
#define M_PROTO2 0x0020
#define M_PROTO3 0x0040
#define M_PROTO4 0x0080
#define M_BCAST	 0x0100
#define M_MCAST	 0x0200

struct mbuf;
struct ifnet;

struct m_hdr {
	struct mbuf* mh_next;
	struct mbuf* mh_nextpkt;
	int	     mh_len;
	char*	     mh_data;
	int	     mh_type;
	int	     mh_flags;
};

struct pkthdr {
	int	      len;
	struct ifnet* rcvif;
};

struct m_ext {
	char* ext_buf;
	u_int ext_size;
	void (*ext_free)(char* buf, u_int size); /* NULL: plain free */
	char* ext_arg;
};

#define MLEN  (MSIZE - (int)sizeof(struct m_hdr))
#define MHLEN (MLEN - (int)sizeof(struct pkthdr))

struct mbuf {
	struct m_hdr m_hdr;
	union {
		struct {
			struct pkthdr MH_pkthdr;
			union {
				char	     MH_databuf[MHLEN];
				struct m_ext MH_ext;
			} MH_dat;
		} MH;
		char M_databuf[MLEN];
	} M_dat;
};

#define m_next	  m_hdr.mh_next
#define m_nextpkt m_hdr.mh_nextpkt
#define m_len	  m_hdr.mh_len
#define m_data	  m_hdr.mh_data
#define m_type	  m_hdr.mh_type
#define m_flags	  m_hdr.mh_flags

#define m_pkthdr M_dat.MH.MH_pkthdr
#define m_ext	 M_dat.MH.MH_dat.MH_ext
#define m_pktdat M_dat.MH.MH_dat.MH_databuf
#define m_dat	 M_dat.M_databuf

#define MINCLSIZE (MHLEN + 1)

#define mtod(m, t) ((t)((m)->m_data))

#define M_LEADINGSPACE(m) \
	(((m)->m_flags & M_EXT)	     ? (int)((m)->m_data - (m)->m_ext.ext_buf) \
	 : ((m)->m_flags & M_PKTHDR) ? (int)((m)->m_data - (m)->m_pktdat) \
				     : (int)((m)->m_data - (m)->m_dat))
#define M_TRAILINGSPACE(m) \
	(((m)->m_flags & M_EXT)	     ? (int)((m)->m_ext.ext_buf + (m)->m_ext.ext_size - ((m)->m_data + (m)->m_len)) \
	 : ((m)->m_flags & M_PKTHDR) ? (int)((m)->m_pktdat + MHLEN - ((m)->m_data + (m)->m_len)) \
				     : (int)((m)->m_dat + MLEN - ((m)->m_data + (m)->m_len)))

__BEGIN_EXTERN_C__

struct mbuf* m_get(int how, int type);
struct mbuf* m_gethdr(int how, int type);
struct mbuf* m_free(struct mbuf* m);
void	     m_freem(struct mbuf* m);
int	     m_clget(struct mbuf* m, int how);
void	     m_adj(struct mbuf* m, int req_len);
struct mbuf* m_pullup(struct mbuf* m, int len);
void	     m_copydata(struct mbuf* m, int off, int len, char* cp);
void	     m_cat(struct mbuf* m, struct mbuf* n);
int	     m_length(struct mbuf* m);

__END_EXTERN_C__

#define MGET(m, how, type)    ((m) = m_get(how, type))
#define MGETHDR(m, how, type) ((m) = m_gethdr(how, type))
#define MFREE(m, n)	      ((n) = m_free(m))
#define MCLGET(m, how)	      m_clget(m, how)

#endif

#endif
