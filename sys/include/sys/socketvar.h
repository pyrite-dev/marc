#ifndef __SYS_SOCKETVAR_H__
#define __SYS_SOCKETVAR_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/mbuf.h>

#ifdef __KERNEL__
struct sockbuf {
	struct mbuf* sb_mb;
	struct mbuf* sb_mbtail;
	u_int	     sb_cc;
	u_int	     sb_hiwat;
	u_int	     sb_lowat;
	u_int	     sb_mbcnt;
	u_int	     sb_mbmax;
};

#define sbspace(sb) ((int)((sb)->sb_hiwat - (sb)->sb_cc))

__BEGIN_EXTERN_C__

void	     sbreserve(struct sockbuf* sb, u_int cc);
void	     sbappend(struct sockbuf* sb, struct mbuf* m);
void	     sbappendrecord(struct sockbuf* sb, struct mbuf* m);
void	     sbdrop(struct sockbuf* sb, int len);
void	     sbdroprecord(struct sockbuf* sb);
struct mbuf* sbdetachrecord(struct sockbuf* sb);
void	     sbprependrecord(struct sockbuf* sb, struct mbuf* m);
struct mbuf* sbdetach(struct sockbuf* sb);
void	     sbflush(struct sockbuf* sb);

__END_EXTERN_C__

#endif

#endif
