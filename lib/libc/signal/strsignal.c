#include <signal.h>
#include <string.h>

char* strsignal(int sig) {
	if(sig < 0 || sig >= NSIG) return (char*)sys_siglist[0];

	return (char*)sys_siglist[sig];
}
