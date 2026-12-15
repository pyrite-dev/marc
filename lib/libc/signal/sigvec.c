#include <signal.h>
#include <stddef.h>

/* NOTES: SV_ONSTACK is ignored */
int sigvec(int sig, struct sigvec* vec, struct sigvec* ovec) {
	struct sigaction sa, osa;
	int		 flags, r;

	if(vec != NULL) {
		flags = 0;
		if(!(vec->sv_flags & SV_INTERRUPT)) flags |= SA_RESTART;
		if(vec->sv_flags & SV_RESETHAND) flags |= SA_RESETHAND;
		sa.sa_handler = vec->sv_handler;
		sa.sa_mask    = (sigset_t)vec->sv_mask << 1;
		sa.sa_flags   = flags;
	}

	r = sigaction(sig, vec != NULL ? &sa : NULL, ovec != NULL ? &osa : NULL);
	if(r != 0) return r;

	if(ovec != NULL) {
		flags = 0;
		if(!(osa.sa_flags & SA_RESTART)) flags |= SV_INTERRUPT;
		if(osa.sa_flags & SA_RESETHAND) flags |= SV_RESETHAND;
		ovec->sv_handler = osa.sa_handler;
		ovec->sv_mask	 = (int)(osa.sa_mask >> 1);
		ovec->sv_flags	 = flags;
	}

	return 0;
}
