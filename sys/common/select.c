#include <sys/select.h>
#include <sys/errno.h>
#include <sys/file.h>
#include <sys/proc.h>
#include <sys/sched.h>
#include <sys/spinlock.h>
#include <sys/time.h>
#include <sys/uaccess.h>
#include <sys/waiter.h>

#include <stddef.h>
#include <string.h>

/* FIXME: this seems very inefficient */
static waiter_t	    selwait;
static spinlock_t   sel_lock;
static unsigned int sel_gen;

void select_init(void) {
	waiter_init(&selwait);
	spinlock_init(&sel_lock);
}

void selrecord(struct selinfo* si, proc_t* proc) {
	intr_flags_t flags = spinlock_lock_irqsave(&sel_lock);

	si->proc = proc;
	spinlock_unlock_irqrestore(&sel_lock, flags);
}

void selwakeup(struct selinfo* si) {
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&sel_lock);

	if(si->proc != NULL) {
		si->proc = NULL;
		sel_gen++;

		waiter_wakeup(&selwait);
	}

	spinlock_unlock_irqrestore(&sel_lock, flags);
}

static void select_clear(struct selinfo** rec, int nrec, proc_t* proc) {
	intr_flags_t flags = spinlock_lock_irqsave(&sel_lock);
	int	     i;

	for(i = 0; i < nrec; i++) {
		if(rec[i]->proc == proc) rec[i]->proc = NULL;
	}
	spinlock_unlock_irqrestore(&sel_lock, flags);
}

static void select_drop(struct selinfo** rec, struct file** recfile, int nrec, proc_t* proc) {
	int i;

	select_clear(rec, nrec, proc);
	for(i = 0; i < nrec; i++) file_drop(recfile[i]);
}

#define SEL_MAXREC (2 * FD_SETSIZE)

static int select_scan(proc_t* proc, int nfds, fd_set* inr, fd_set* inw, fd_set* ine, fd_set* outr, fd_set* outw, struct selinfo** rec, struct file** recfile, int* nrec) {
	int fd;
	int n;

	n     = 0;
	*nrec = 0;

	FD_ZERO(outr);
	FD_ZERO(outw);

	for(fd = 0; fd < nfds; fd++) {
		int events;
		int ready;
		int error;

		events = 0;

		if(FD_ISSET(fd, inr)) events |= SEL_READ;
		if(FD_ISSET(fd, inw)) events |= SEL_WRITE;

		if(events == 0 && !FD_ISSET(fd, ine)) continue;

		error = file_poll(fd, events, &ready);
		if(error != 0) return -error;

		if((ready & SEL_READ) != 0 && FD_ISSET(fd, inr)) {
			FD_SET(fd, outr);
			n++;
		}

		if((ready & SEL_WRITE) != 0 && FD_ISSET(fd, inw)) {
			FD_SET(fd, outw);
			n++;
		}

		if((events & SEL_READ) != 0 && (ready & SEL_READ) == 0) {
			struct selinfo* si = file_selinfo(fd, 0);

			if(si != NULL) {
				selrecord(si, proc);
				recfile[*nrec] = file_hold(fd);
				rec[(*nrec)++] = si;
			}
		}

		if((events & SEL_WRITE) != 0 && (ready & SEL_WRITE) == 0) {
			struct selinfo* si = file_selinfo(fd, 1);

			if(si != NULL) {
				selrecord(si, proc);
				recfile[*nrec] = file_hold(fd);
				rec[(*nrec)++] = si;
			}
		}
	}

	return n;
}

static unsigned long select_deadline(const struct timeval* tv) {
	unsigned long long ms;

	ms = (unsigned long long)tv->tv_sec * 1000 + (unsigned long long)(tv->tv_usec / 1000);

	if(tv->tv_usec % 1000) ms++;

	if(ms > 0xffffffffULL) ms = 0xffffffffULL;

	return ticks + ticktime((unsigned int)ms);
}

int sys_select(int nfds, fd_set* urfds, fd_set* uwfds, fd_set* uefds, struct timeval* utv) {
	proc_t*		proc = proc_current();
	fd_set		inr, inw, ine, outr, outw;
	struct selinfo* rec[SEL_MAXREC];
	struct file*	recfile[SEL_MAXREC];
	struct timeval	tv;
	unsigned long	deadline;
	intr_flags_t	flags;
	int		nrec = 0;
	int		have_tv;
	int		n;
	int		error;

	if(proc == NULL) return -ESRCH;
	if(nfds < 0 || nfds > FD_SETSIZE) return -EINVAL;

	FD_ZERO(&inr);
	FD_ZERO(&inw);
	FD_ZERO(&ine);

	if(urfds != NULL) {
		error = copyin(&inr, urfds, sizeof(inr));
		if(error != 0) return -error;
	}

	if(uwfds != NULL) {
		error = copyin(&inw, uwfds, sizeof(inw));
		if(error != 0) return -error;
	}

	if(uefds != NULL) {
		error = copyin(&ine, uefds, sizeof(ine));
		if(error != 0) return -error;
	}

	have_tv	 = 0;
	deadline = 0;

	if(utv != NULL) {
		error = copyin(&tv, utv, sizeof(tv));
		if(error != 0) return -error;

		if(tv.tv_sec < 0 || tv.tv_usec < 0 || tv.tv_usec >= 1000000) return -EINVAL;

		have_tv	 = 1;
		deadline = select_deadline(&tv);
	}

	for(;;) {
		unsigned int gen;

		flags = spinlock_lock_irqsave(&sel_lock);
		gen   = sel_gen;
		spinlock_unlock_irqrestore(&sel_lock, flags);

		n = select_scan(proc, nfds, &inr, &inw, &ine, &outr, &outw, rec, recfile, &nrec);

		if(n != 0) break;

		if(signal_pending_eintr(proc)) {
			n = -EINTR;
			break;
		}

		if(have_tv && (long)(ticks - deadline) >= 0) break;

		flags = spinlock_lock_irqsave(&sel_lock);
		if(sel_gen != gen) {
			spinlock_unlock_irqrestore(&sel_lock, flags);
			select_drop(rec, recfile, nrec, proc);
			nrec = 0;
			continue;
		}

		if(have_tv) sched_timeout_arm(deadline);

		waiter_sleep(&selwait, &sel_lock, flags);

		if(have_tv) sched_timeout_disarm();

		waiter_unsleep(&selwait);

		spinlock_unlock_irqrestore(&sel_lock, flags);

		select_drop(rec, recfile, nrec, proc);
		nrec = 0;
	}

	select_drop(rec, recfile, nrec, proc);

	if(n < 0) return n;

	if(urfds != NULL) {
		error = copyout(urfds, &outr, sizeof(outr));
		if(error != 0) return -error;
	}

	if(uwfds != NULL) {
		error = copyout(uwfds, &outw, sizeof(outw));
		if(error != 0) return -error;
	}

	if(uefds != NULL) {
		fd_set zero;

		FD_ZERO(&zero);

		error = copyout(uefds, &zero, sizeof(zero));
		if(error != 0) return -error;
	}

	return n;
}
