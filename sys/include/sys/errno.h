#ifndef __SYS_ERRNO_H__
#define __SYS_ERRNO_H__

#define EPERM	1
#define ENOENT	2
#define ESRCH	3
#define EINTR	4
#define EIO	5
#define ENXIO	6
#define E2BIG	7
#define ENOEXEC 8
#define EBADF	9
#define ECHILD	10
#define EDEADLK 11
#define ENOMEM	12
#define EACCES	13
#define EFAULT	14
#define ENOTBLK 15
#define EBUSY	16
#define EEXIST	17
#define EXDEV	18
#define ENODEV	19
#define ENOTDIR 20
#define EISDIR	21
#define EINVAL	22
#define ENFILE	23
#define EMFILE	24
#define ENOTTY	25
#define ETXTBSY 26
#define EFBIG	27
#define ENOSPC	28
#define ESPIPE	29
#define EROFS	30
#define EMLINK	31
#define EPIPE	32

/* Math software */
#define EDOM   33
#define ERANGE 34

/* Non-blocking I/O */
#define EAGAIN	    35
#define EWOULDBLOCK 36
#define EINPROGRESS 37
#define EALREADY    38

/* IPC/Network: Argument errors */
#define ENOTSOCK	39
#define EDESTADDRREQ	40
#define EMSGSIZE	41
#define EPROTOTYPE	42
#define ENOPROTOOPT	43
#define EPROTONOSUPPORT 44
#define ESOCKTNOSUPPORT 45
#define EOPNOTSUPP	46
#define EPFNOSUPPORT	47
#define EAFNOSUPPORT	48
#define EADDRINUSE	49
#define EADDRNOTAVAIL	50

/* IPC/Network: Operational errors */
#define ENETDOWN     51
#define ENETUNREACH  52
#define ENETRESET    53
#define ECONNABORTED 54
#define ECONNRESET   55
#define ENOBUFS	     56
#define EISCONN	     57
#define ENOTCONN     58
#define ESHUTDOWN    59
#define ETOOMANYREFS 60
#define ETIMEDOUT    61
#define ECONNREFUSED 62

#define ELOOP	     63
#define ENAMETOOLONG 64

#define ENOLCK	  65
#define ENOSYS	  66
#define ENOTEMPTY 67
#define EFTYPE	  68

/* SysV IPC */
#define EIDRM		69
#define ENOMSG		70
#define EOVERFLOW	71
#define EHOSTUNREACH	72
#define EILSEQ		73
#define ENOTSUP		EOPNOTSUPP
#define ECANCELED	74
#define EOWNERDEAD	75
#define ENOTRECOVERABLE 76

#define EHOSTDOWN 77

#endif
