/*
 * signal handling
 */

#ifndef lint
static char* RCSid = "$Id: trap.c,v 1.2 1992/04/24 12:01:38 sjg Exp $";
#endif

#include "stdh.h"
#include <errno.h>
#include <signal.h>
#include <setjmp.h>
#include "sh.h"

int 	command		 (char *comm);

Trap sigtraps[SIGNALS] = {
    {0, "EXIT", "Signal 0"},
    {SIGHUP, "HUP", "Hangup"},
    {SIGINT, "INT", "Interrupt"},
    {SIGQUIT, "QUIT", "Quit"},
    {SIGILL, "ILL", "Illegal instruction"},
    {SIGTRAP, "TRAP", "Trace trap"},
    {SIGABRT, "ABRT", "Abort"},
    {SIGEMT, "EMT", "EMT trap"},
    {SIGFPE, "FPE", "Floating exception"},
    {SIGKILL, "KILL", "Killed"},
    {SIGBUS, "BUS", "Bus error"},
    {SIGSEGV, "SEGV", "Memory fault"},
    {SIGSYS, "SYS", "Bad system call"},
    {SIGPIPE, "PIPE", "Broken pipe"},
    {SIGALRM, "ALRM", "Alarm clock"},
    {SIGTERM, "TERM", "Terminated"},
    {SIGURG, "URG", "Urgent condition"},
    {SIGSTOP, "STOP", "Stop (signal)"},
    {SIGTSTP, "TSTP", "Stop"},
    {SIGCONT, "CONT", "Continue"},
    {SIGCHLD, "CHLD", "Waiting children"},
    {SIGTTIN, "TTIN", "Stop (tty input)"},
    {SIGTTOU, "TTOU", "Stop (tty output)"},
    {SIGIO, "IO", "I/O possible"},
    {SIGXCPU, "XCPU", "CPU time limit"},
    {SIGXFSZ, "XFSZ", "File size limit"},
    {SIGVTALRM, "VTALRM", "Virtual timer"},
    {SIGPROF, "PROF", "Profiling timer"},
    {SIGWINCH, "WINCH", "Window change"},
    {29, "29", "Signal 29"},
    {SIGUSR1, "USR1", "User defined signal 1"},
    {SIGUSR2, "USR2", "User defined signal 2"}};

Trap* gettrap(char* name) {
	int   i;
	Trap* p;

	if(digit(*name)) {
		i = getn(name);
		return (0 <= i && i < SIGNALS) ? &sigtraps[getn(name)] : NULL;
	}
#if 0
	if (strcmp("ERR", name) == 0)
		return &e.loc->err;
	if (strcmp("EXIT", name) == 0)
		return &e.loc->exit;
#endif
	for(p = sigtraps, i = SIGNALS; --i >= 0; p++)
		if(p->name != NULL && strcmp(p->name, name) == 0)
			return p;
	return NULL;
}

/*
 * trap signal handler
 */
void trapsig(int i) {
	trap = sigtraps[i].set = 1;
	if(i == SIGINT && e.type == E_PARSE)
		/* dangerous but necessary to deal with BSD silly signals */
		longjmp(e.jbuf, 1);
#ifdef USE_SIGACT
	sigaction(i, &Sigact_trap, NULL);
#else
	(void)signal(i, trapsig);
#endif
}

/*
 * run any pending traps
 */
int runtraps(void) {
	int   i;
	Trap* p;

	for(p = sigtraps, i = SIGNALS; --i >= 0; p++)
		if(p->set)
			runtrap(p);
	trap = 0;
}

void runtrap(Trap* p) {
	char* trapstr;

	p->set = 0;
	if((trapstr = p->trap) == NULL)
		if(p->signal == SIGINT)
			unwind(); /* return to shell() */
		else
			return;
	if(p->signal == 0) /* ??? */
		p->trap = 0;
	command(trapstr);
}

/* restore signals for children */
void cleartraps(void) {
	int   i;
	Trap* p;

	if((p = sigtraps)->trap != NULL) {    /* Maybe put in exchild() */
		afree((void*)p->trap, APERM); /* Necessary? */
		p->trap = NULL;
	}
	for(i = SIGNALS, p = sigtraps; --i >= 0; p++) {
		p->set = 0;
#ifdef USE_SIGACT
		if(p->ourtrap) {
			sigaction(p->signal, &Sigact_ign, &Sigact);
			if(Sigact.sa_handler != SIG_IGN)
				sigaction(p->signal, &Sigact_dfl, NULL);
		}
#else
		if(p->ourtrap && signal(p->signal, SIG_IGN) != SIG_IGN)
			(void)signal(p->signal, SIG_DFL);
#endif
	}
}

void ignoresig(int i) {
#ifdef USE_SIGACT
	sigaction(i, &Sigact_ign, &Sigact);
	sigemptyset(&Sigact.sa_mask);
	Sigact.sa_flags = 0;

	if(Sigact.sa_handler != SIG_IGN)
		sigtraps[i].sig_dfl = 1;
#else
	if(signal(i, SIG_IGN) != SIG_IGN)
		sigtraps[i].sig_dfl = 1;
#endif
}

void restoresigs(void) {
	int   i;
	Trap* p;

	for(p = sigtraps, i = SIGNALS; --i >= 0; p++)
		if(p->sig_dfl) {
			p->sig_dfl = 0;
#ifdef USE_SIGACT
			sigaction(p->signal, &Sigact_dfl, NULL);
#else
			(void)signal(p->signal, SIG_DFL);
#endif
		}
}
