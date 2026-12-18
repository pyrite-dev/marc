#ifndef _UTIME_H_
#define _UTIME_H_

#include <sys/types.h>
#include <sys/time.h>

struct utimbuf {
	time_t actime;
	time_t modtime;
};

static inline int utime(const char* path, const struct utimbuf* times) {
	struct timeval tv[2];
	if(times) {
		tv[0].tv_sec  = times->actime;
		tv[0].tv_usec = 0;
		tv[1].tv_sec  = times->modtime;
		tv[1].tv_usec = 0;
		return utimes(path, tv);
	}
	return utimes(path, 0);
}

#endif
