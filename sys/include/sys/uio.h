#ifndef __SYS_UIO_H__
#define __SYS_UIO_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <stddef.h>

#ifndef IOV_MAX
#define IOV_MAX 1024
#endif

enum uio_seg {
	UIO_USERSPACE,
	UIO_SYSSPACE
};

/*
 * UIO_READ: Kernel -> UIO
 * UIO_WRITE: UIO -> Kernel
 */
enum uio_rw {
	UIO_READ = 0,
	UIO_WRITE
};

struct iovec {
	void*  iov_base;
	size_t iov_len;
};

struct uio {
	struct iovec* uio_iov;
	int	      uio_iovcnt;

	off_t  uio_offset;
	size_t uio_resid;

	enum uio_seg uio_segflg;
	enum uio_rw  uio_rw;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
int uio_init(struct uio* uio, struct iovec* iov, int iovcnt, off_t offset, int rw, int seg);

int uiomove(void* buffer, size_t n, struct uio* uio);
#endif

ssize_t readv(int fd, const struct iovec* iov, int iovcnt);
ssize_t writev(int fd, const struct iovec* iov, int iovcnt);

__END_EXTERN_C__

#endif
