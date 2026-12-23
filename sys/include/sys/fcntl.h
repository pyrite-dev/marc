#ifndef __SYS_FCNTL_H__
#define __SYS_FCNTL_H__

#define O_RDONLY    0x00
#define O_WRONLY    0x01
#define O_RDWR	    0x02
#define O_ACCMODE   0x03
#define O_NONBLOCK  0x04
#define O_CREAT	    0x08
#define O_TRUNC	    0x10
#define O_APPEND    0x20
#define O_CLOEXEC   0x40
#define O_EXCL	    0x80
#define O_DIRECTORY 0x100 /* hint */
#define O_NOFOLLOW  0x200
#define O_NOCTTY    0x400

#define FNDELAY	 O_NONBLOCK
#define O_NDELAY O_NONBLOCK

#define AT_FDCWD	    (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_REMOVEDIR	    0x200
#define AT_SYMLINK_FOLLOW   0x400
#define AT_EMPTY_PATH	    0x1000

#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4

#define FD_CLOEXEC 1

#define FREAD  0x01
#define FWRITE 0x02

#define LOCK_SH 0x01
#define LOCK_EX 0x02
#define LOCK_NB 0x04
#define LOCK_UN 0x08

#endif
