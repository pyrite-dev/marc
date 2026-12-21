/* Marc configuration for libarchive. */
#ifndef _LIBARCHIVE_MARC_CONFIG_H_
#define _LIBARCHIVE_MARC_CONFIG_H_

#define LIBARCHIVE_VERSION_NUMBER 3003000
#define LIBARCHIVE_VERSION_STRING "3.3.0"
#define BSDTAR_VERSION_STRING	  "3.3.0"
#define BSDCPIO_VERSION_STRING	  "3.3.0"
#define BSDCAT_VERSION_STRING	  "3.3.0"
#define BSDUNZIP_VERSION_STRING	  "3.3.0"
#define VERSION			  "3.3.0"

/* Standard integer types are provided by Marc's <stdint.h>/<inttypes.h>. */
#define HAVE_INT16_T		    1
#define HAVE_INT32_T		    1
#define HAVE_INT64_T		    1
#define HAVE_INTMAX_T		    1
#define HAVE_UINT8_T		    1
#define HAVE_UINT16_T		    1
#define HAVE_UINT32_T		    1
#define HAVE_UINT64_T		    1
#define HAVE_UINTMAX_T		    1
#define SIZEOF_SHORT		    2
#define SIZEOF_INT		    4
#define SIZEOF_LONG		    4
#define SIZEOF_LONG_LONG	    8
#define SIZEOF_UNSIGNED_SHORT	    2
#define SIZEOF_UNSIGNED		    4
#define SIZEOF_UNSIGNED_LONG	    4
#define SIZEOF_UNSIGNED_LONG_LONG   8
#define SIZEOF_WCHAR_T		    4
#define HAVE_LONG_LONG_INT	    1
#define HAVE_UNSIGNED_LONG_LONG	    1
#define HAVE_UNSIGNED_LONG_LONG_INT 1
#define HAVE_WCHAR_T		    1

/* Header availability. */
#define HAVE_CTYPE_H	   1
#define HAVE_DIRENT_H	   1
#define HAVE_DLFCN_H	   1
#define HAVE_ERRNO_H	   1
#define HAVE_FCNTL_H	   1
#define HAVE_FNMATCH_H	   1
#define HAVE_GRP_H	   1
#define HAVE_INTTYPES_H	   1
#define HAVE_LIMITS_H	   1
#define HAVE_LOCALE_H	   1
#define HAVE_PATHS_H	   1
#define HAVE_PWD_H	   1
#define HAVE_REGEX_H	   1
#define HAVE_SIGNAL_H	   1
#define HAVE_STDARG_H	   1
#define HAVE_STDINT_H	   1
#define HAVE_STDIO_H	   1
#define HAVE_STDLIB_H	   1
#define HAVE_STRING_H	   1
#define HAVE_STRINGS_H	   1
#define HAVE_SYS_CDEFS_H   1
#define HAVE_SYS_IOCTL_H   1
#define HAVE_SYS_PARAM_H   1
#define HAVE_SYS_SELECT_H  1
#define HAVE_SYS_STAT_H	   1
#define HAVE_SYS_TIME_H	   1
#define HAVE_SYS_TYPES_H   1
#define HAVE_SYS_UTSNAME_H 1
#define HAVE_SYS_WAIT_H	   1
#define HAVE_TIME_H	   1
#define HAVE_UNISTD_H	   1
#define HAVE_WCHAR_H	   1

/* libc functions available on Marc. */
#define HAVE_CHOWN	  1
#define HAVE_LCHOWN	  1
#define HAVE_ARC4RANDOM_BUF 1
#define HAVE_CTIME_R	  1
#define HAVE_FCHDIR	  1
#define HAVE_FCHMOD	  1
#define HAVE_FCHOWN	  1
#define HAVE_FCNTL	  1
#define HAVE_FDOPENDIR	  1
#define HAVE_FNMATCH	  1
#define HAVE_FORK	  1
#define HAVE_FSEEKO	  1
#define HAVE_FSTAT	  1
#define HAVE_FSTATAT	  1
#define HAVE_FTRUNCATE	  1
#define HAVE_GETEGID	  1
#define HAVE_GETEUID	  1
#define HAVE_GETLINE	  1
#define HAVE_GETPID	  1
#define HAVE_GETTIMEOFDAY 1
#define HAVE_GMTIME_R	  1
#define HAVE_LINK	  1
#define HAVE_LINKAT	  1
#define HAVE_LOCALTIME_R  1
#define HAVE_LSTAT	  1
#define HAVE_MEMMOVE	  1
#define HAVE_MEMSET	  1
#define HAVE_MKDIR	  1
#define HAVE_MKFIFO	  1
#define HAVE_MKNOD	  1
#define HAVE_MKSTEMP	  1
#define HAVE_OPENAT	  1
#define HAVE_PIPE	  1
#define HAVE_READLINK	  1
#define HAVE_READLINKAT	  1
#define HAVE_SELECT	  1
#define HAVE_SETENV	  1
#define HAVE_SIGACTION	  1
#define HAVE_STRCHR	  1
#define HAVE_STRDUP	  1
#define HAVE_STRERROR	  1
#define HAVE_STRFTIME	  1
#define HAVE_STRNLEN	  1
#define HAVE_STRRCHR	  1
#define HAVE_SYMLINK	  1
#define HAVE_SYSCONF	  1
#define HAVE_TIMEGM	  1
#define HAVE_UNLINKAT	  1
#define HAVE_UNSETENV	  1
#define HAVE_UTIMES	  1
#define HAVE_LUTIMES	  1
#define HAVE_VFORK	  1
#define HAVE_VPRINTF	  1
#define HAVE_WAITPID	  1
#define HAVE_WCSCPY	  1
#define HAVE_WCSLEN	  1
#define HAVE_WMEMCMP	  1
#define HAVE_WMEMCPY	  1
#define HAVE_WMEMMOVE	  1

/* Marc struct stat/time fields. */
#define HAVE_STRUCT_STAT_ST_BLKSIZE	      1
#define HAVE_STRUCT_STAT_ST_MTIMESPEC_TV_NSEC 1
#define HAVE_STRUCT_TM_TM_GMTOFF	      1

/* integer limits available in headers. */
#define HAVE_DECL_INT32_MAX   1
#define HAVE_DECL_INT32_MIN   1
#define HAVE_DECL_INT64_MAX   1
#define HAVE_DECL_INT64_MIN   1
#define HAVE_DECL_INTMAX_MAX  1
#define HAVE_DECL_INTMAX_MIN  1
#define HAVE_DECL_SIZE_MAX    1
#define HAVE_DECL_SSIZE_MAX   1
#define HAVE_DECL_UINT32_MAX  1
#define HAVE_DECL_UINT64_MAX  1
#define HAVE_DECL_UINTMAX_MAX 1

/* Error codes. */
#define HAVE_EFTYPE 1
#define HAVE_EILSEQ 1

/* zlib is provided by external/zlib. */
#define HAVE_LIBZ   1
#define HAVE_ZLIB_H 1

/* zstd is provided by external/zstd. */
#define HAVE_LIBZSTD 1
#define HAVE_ZSTD_H  1

#endif
