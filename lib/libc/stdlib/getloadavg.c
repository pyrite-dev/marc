#include <stdlib.h>
#include <errno.h>
#include <sys/syscall.h>

int getloadavg(double loadavg[], int nelem) {
	long fixed[3];
	int  i;
	int  n;
	int  r;

	if(nelem <= 0) return 0;
	if(loadavg == NULL) {
		errno = EFAULT;
		return -1;
	}

	r = _syscall(SYS_getloadavg, (reg_t)fixed, 0, 0, 0, 0);
	if(r < 0) {
		errno = -r;
		return -1;
	}

	n = nelem < r ? nelem : r;
	for(i = 0; i < n; i++) loadavg[i] = (double)fixed[i] / 2048.0;

	return n;
}
