#ifndef __SYS_PIPE_H__
#define __SYS_PIPE_H__

#include <sys/cdefs.h>

#include <stddef.h>

struct pipe;
typedef struct pipe pipe_t;

struct uio;

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
#define PIPE_SIZE 4096

int  pipe_create(pipe_t** result);
void pipe_attach(pipe_t* pipe, int is_read);
void pipe_detach(pipe_t* pipe, int is_read);
int  pipe_read(pipe_t* pipe, struct uio* uio, int nonblock);
int  pipe_write(pipe_t* pipe, struct uio* uio, int nonblock);
int  pipe_size(pipe_t* pipe);
#endif

__END_EXTERN_C__

#endif
