#ifndef __SYS_UTSNAME_H__
#define __SYS_UTSNAME_H__

#include <sys/cdefs.h>
#include <sys/param.h>

#include <stddef.h>

struct utsname {
	char sysname[64];
	char nodename[MAXHOSTNAMELEN];
	char release[64];
	char version[64];
	char machine[64];
	char copyright[256];
};

int uname(struct utsname* buf);

__BEGIN_EXTERN_C__
int sys_uname(struct utsname* buf);
int sys_sethostname(const char* name, size_t len);
__END_EXTERN_C__

#endif
