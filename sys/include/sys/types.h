#ifndef __SYS_TYPES_H__
#define __SYS_TYPES_H__

#include <machine/types.h>

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef unsigned long size_t;
#endif

typedef unsigned int dev_t;
typedef unsigned int ino_t;
typedef unsigned int nlink_t;

typedef long ssize_t;

typedef int pid_t;
typedef int uid_t;
typedef int gid_t;
typedef int id_t;

typedef unsigned int mode_t;

typedef unsigned char  u_char;
typedef unsigned short u_short;
typedef unsigned int   u_int;
typedef unsigned long  u_long;

typedef long long	   quad_t;
typedef unsigned long long u_quad_t;

#define major(dev)	  (((dev) >> 16) & 0xffff)
#define minor(dev)	  (((dev) >> 0) & 0xffff)
#define makedev(maj, min) ((((dev_t)(maj) & 0xffff) << 16) | ((dev_t)(min) & 0xffff))

typedef unsigned char  u_int8_t;
typedef unsigned short u_int16_t;
typedef unsigned int   u_int32_t;

typedef unsigned long fsblkcnt_t;
typedef unsigned long fsfilcnt_t;

typedef long time_t;

#include <sys/select.h>

#endif
