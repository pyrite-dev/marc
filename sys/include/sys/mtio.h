#ifndef __SYS_MTIO_H__
#define __SYS_MTIO_H__

/* stub... */

#include <sys/ioctl.h>
#include <sys/types.h>

struct mtop {
	short mt_op;
	int   mt_count;
};

struct mtget {
	long mt_type;
	long mt_dsreg;
	long mt_erreg;
	long mt_resid;
	long mt_fileno;
	long mt_blkno;
};

#define MTFSR 1 /* forward space record */
#define MTBSR 2 /* backward space record */

#define MTIOCTOP _IOW('m', 1, struct mtop)
#define MTIOCGET _IOR('m', 2, struct mtget)

#endif
