#ifndef __SYS_MSGBUF_H__
#define __SYS_MSGBUF_H__

#include <sys/cdefs.h>

#define MSG_BSIZE       (4096 - 3 * sizeof(long))
struct  msgbuf {
#define MSG_MAGIC       0x063061
        long    msg_magic;
        long    msg_bufx;               /* write pointer */
        long    msg_bufr;               /* read pointer */
        char    msg_bufc[MSG_BSIZE];    /* buffer */
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void msgbuf_putc(int c);
int  msgbuf_getc(void);
int  msgbuf_peek(unsigned int* pos);
int  msgbuf_avail(void);
#endif

__END_EXTERN_C__

#endif
