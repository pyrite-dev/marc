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

void pipe_detach(pipe_t* pipe, int is_read, int destroy) {
	intr_flags_t flags;
	int	     free_pipe;

	flags = spinlock_lock_irqsave(&pipe->lock);

	if(is_read) {
		pipe->readers--;
	} else {
		pipe->writers--;
	}

	free_pipe = destroy && (pipe->readers == 0 && pipe->writers == 0);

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
	intr_flags_t   flags;
	size_t	       n;
	size_t	       seg;
	int	       error;
	unsigned char* tmp;

	tmp = malloc(PIPE_SIZE);
	if(tmp == NULL) return ENOMEM;

	flags = spinlock_lock_irqsave(&pipe->lock);

	while(pipe->count == 0) {
		if(pipe->writers == 0) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			free(tmp);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			free(tmp);
			return EWOULDBLOCK;
		}

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&pipe->lock, flags);
			free(tmp);
			return EINTR;
		}

		waiter_sleep(&pipe->rwait, &pipe->lock, flags);
	}

	n = pipe->count;
	if(n > uio->uio_resid) n = uio->uio_resid;
	if(n > PIPE_SIZE) n = PIPE_SIZE;

	seg = PIPE_SIZE - pipe->head;
	if(seg > n) seg = n;
	memcpy(tmp, pipe->buf + pipe->head, seg);
	if(n > seg) memcpy(tmp + seg, pipe->buf, n - seg);

	pipe->head = (pipe->head + n) % PIPE_SIZE;
	pipe->count -= (unsigned int)n;

	spinlock_unlock_irqrestore(&pipe->lock, flags);

	waiter_wakeup(&pipe->wwait);
	selwakeup(&pipe->sel_write);

	error = uiomove(tmp, n, uio);
	free(tmp);
	return error;
}

int pipe_write(pipe_t* pipe, struct uio* uio, int nonblock) {
	size_t	       total   = uio->uio_resid;
	off_t	       off0    = uio->uio_offset;
	size_t	       written = 0;
	int	       atomic  = total <= PIPE_BUF;
	int	       error   = 0;
	unsigned char* tmp;

	tmp = malloc(PIPE_SIZE);
	if(tmp == NULL) return ENOMEM;

	while(written < total) {
		size_t chunk = total - written;
		size_t off   = 0;

		if(chunk > PIPE_SIZE) chunk = PIPE_SIZE;

		error = uiomove(tmp, chunk, uio);
		if(error != 0) break;

		while(off < chunk) {
			intr_flags_t flags;
			size_t	     n;
			size_t	     seg;

			flags = spinlock_lock_irqsave(&pipe->lock);

			while(pipe->readers != 0 && (atomic ? pipe->count + total > PIPE_SIZE : pipe->count == PIPE_SIZE)) {
				if(nonblock) {
					spinlock_unlock_irqrestore(&pipe->lock, flags);
					error = written == 0 ? EWOULDBLOCK : 0;
					goto out;
				}
				if(signal_pending_eintr(proc_current())) {
					spinlock_unlock_irqrestore(&pipe->lock, flags);
					error = written == 0 ? EINTR : 0;
					goto out;
				}
				waiter_sleep(&pipe->wwait, &pipe->lock, flags);
			}

			if(pipe->readers == 0) {
				spinlock_unlock_irqrestore(&pipe->lock, flags);
				proc_post_signal(proc_current(), SIGPIPE);
				error = written == 0 ? EPIPE : 0;
				goto out;
			}

			n = chunk - off;
			if(!atomic && n > PIPE_SIZE - pipe->count) n = PIPE_SIZE - pipe->count;

			seg = PIPE_SIZE - pipe->tail;
			if(seg > n) seg = n;
			memcpy(pipe->buf + pipe->tail, tmp + off, seg);
			if(n > seg) memcpy(pipe->buf, tmp + off + seg, n - seg);
			pipe->tail = (pipe->tail + n) % PIPE_SIZE;
			pipe->count += (unsigned int)n;

			spinlock_unlock_irqrestore(&pipe->lock, flags);
			waiter_wakeup(&pipe->rwait);
			selwakeup(&pipe->sel_read);

			off += n;
			written += n;
		}
	}

out:
	free(tmp);
	uio->uio_resid	= total - written;
	uio->uio_offset = off0 + (off_t)written;
	return error;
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
