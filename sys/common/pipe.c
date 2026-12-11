#include <sys/pipe.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/errno.h>
#include <sys/spinlock.h>
#include <sys/uio.h>
#include <sys/waiter.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct pipe {
	spinlock_t     lock;
	waiter_t       rwait;
	waiter_t       wwait;
	struct selinfo sel_read;
	struct selinfo sel_write;
	unsigned int   readers;
	unsigned int   writers;
	unsigned int   head;
	unsigned int   tail;
	unsigned int   count;
	unsigned char  buf[PIPE_SIZE];
};

int pipe_create(pipe_t** result) {
	pipe_t* pipe = malloc(sizeof(*pipe));

	if(pipe == NULL) return ENOMEM;

	memset(pipe, 0, sizeof(*pipe));

	spinlock_init(&pipe->lock);
	waiter_init(&pipe->rwait);
	waiter_init(&pipe->wwait);

	*result = pipe;

	return 0;
}

void pipe_attach(pipe_t* pipe, int is_read) {
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&pipe->lock);

	if(is_read) {
		pipe->readers++;
	} else {
		pipe->writers++;
	}

	spinlock_unlock_irqrestore(&pipe->lock, flags);
}

void pipe_detach(pipe_t* pipe, int is_read) {
	intr_flags_t flags;
	int	     free_pipe;

	flags = spinlock_lock_irqsave(&pipe->lock);

	if(is_read) {
		pipe->readers--;
	} else {
		pipe->writers--;
	}

	free_pipe = (pipe->readers == 0 && pipe->writers == 0);

	spinlock_unlock_irqrestore(&pipe->lock, flags);

	if(is_read) {
		waiter_wakeup(&pipe->wwait);
		selwakeup(&pipe->sel_write);
	} else {
		waiter_wakeup(&pipe->rwait);
		selwakeup(&pipe->sel_read);
	}

	if(free_pipe) free(pipe);
}

int pipe_read(pipe_t* pipe, struct uio* uio, int nonblock) {
	intr_flags_t flags;
	size_t	     n;
	size_t	     seg;
	int	     error;

	flags = spinlock_lock_irqsave(&pipe->lock);

	while(pipe->count == 0) {
		if(pipe->writers == 0) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			return EWOULDBLOCK;
		}

		waiter_sleep(&pipe->rwait, &pipe->lock, flags);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			return EINTR;
		}
	}

	n = pipe->count;
	if(n > uio->uio_resid) n = uio->uio_resid;

	seg = PIPE_SIZE - pipe->head;
	if(seg > n) seg = n;

	error = uiomove(pipe->buf + pipe->head, seg, uio);

	pipe->head = (pipe->head + seg) % PIPE_SIZE;
	pipe->count -= seg;

	spinlock_unlock_irqrestore(&pipe->lock, flags);

	waiter_wakeup(&pipe->wwait);
	selwakeup(&pipe->sel_write);

	return error;
}

int pipe_write(pipe_t* pipe, struct uio* uio, int nonblock) {
	int    error  = 0;
	size_t total  = uio->uio_resid;
	int    atomic = total <= PIPE_BUF;

	while(uio->uio_resid > 0) {
		intr_flags_t flags;
		size_t	     n;
		size_t	     seg;

		flags = spinlock_lock_irqsave(&pipe->lock);

		while(atomic ? pipe->count + total > PIPE_SIZE : pipe->count == PIPE_SIZE) {
			if(pipe->readers == 0) {
				spinlock_unlock_irqrestore(&pipe->lock, flags);
				return EPIPE;
			}

			if(nonblock) {
				spinlock_unlock_irqrestore(&pipe->lock, flags);
				return EWOULDBLOCK;
			}

			waiter_sleep(&pipe->wwait, &pipe->lock, flags);

			if(uio->uio_resid == total && signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&pipe->lock, flags);
				return EINTR;
			}
		}

		if(pipe->readers == 0) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			return EPIPE;
		}

		n = PIPE_SIZE - pipe->count;
		if(n > uio->uio_resid) n = uio->uio_resid;

		while(n > 0) {
			seg = PIPE_SIZE - pipe->tail;
			if(seg > n) seg = n;

			error = uiomove(pipe->buf + pipe->tail, seg, uio);

			pipe->tail = (pipe->tail + seg) % PIPE_SIZE;
			pipe->count += seg;
			n -= seg;

			if(error != 0) break;
			if(!atomic) break;
		}

		spinlock_unlock_irqrestore(&pipe->lock, flags);

		waiter_wakeup(&pipe->rwait);
		selwakeup(&pipe->sel_read);

		if(error != 0) return error;
	}

	return 0;
}

int pipe_poll(pipe_t* pipe, int is_read, int events) {
	intr_flags_t flags;
	int	     ready;

	ready = 0;

	flags = spinlock_lock_irqsave(&pipe->lock);

	if(is_read) {
		if((events & SEL_READ) && (pipe->count > 0 || pipe->writers == 0)) ready |= SEL_READ;
	} else {
		if((events & SEL_WRITE) && (pipe->count < PIPE_SIZE || pipe->readers == 0)) ready |= SEL_WRITE;
	}

	spinlock_unlock_irqrestore(&pipe->lock, flags);

	return ready;
}

struct selinfo* pipe_selinfo(pipe_t* pipe, int write) {
	return write ? &pipe->sel_write : &pipe->sel_read;
}

int pipe_size(pipe_t* pipe) {
	intr_flags_t flags;
	int	     count;

	flags = spinlock_lock_irqsave(&pipe->lock);
	count = (int)pipe->count;
	spinlock_unlock_irqrestore(&pipe->lock, flags);

	return count;
}
