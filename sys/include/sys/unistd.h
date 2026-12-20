#ifndef __SYS_UNISTD_H__
#define __SYS_UNISTD_H__

#define _POSIX_VDISABLE 0

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

#define L_SET  SEEK_SET
#define L_INCR SEEK_CUR
#define L_XTND SEEK_END

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#endif
