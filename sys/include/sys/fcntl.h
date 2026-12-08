#ifndef __SYS_FCNTL_H__
#define __SYS_FCNTL_H__

#define O_RDONLY   0x00
#define O_WRONLY   0x01
#define O_RDWR	   0x02
#define O_NONBLOCK 0x04
#define O_CREAT	   0x08
#define O_TRUNC	   0x10
#define O_APPEND   0x20

#define F_DUPFD 0
#define F_GETFL 3
#define F_SETFL 4

#define FREAD  0x01
#define FWRITE 0x02

#endif
