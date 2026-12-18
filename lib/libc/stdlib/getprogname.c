#include <stdlib.h>
#include <string.h>

extern char* __progname;

const char* getprogname(void) {
	return __progname ? __progname : "";
}

void setprogname(const char* progname) {
	const char* p;

	if(progname == NULL) return;
	p	   = strrchr(progname, '/');
	__progname = (char*)(p ? p + 1 : progname);
}
