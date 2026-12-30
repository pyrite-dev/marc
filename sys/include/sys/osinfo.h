#ifndef __SYS_OSINFO_H__
#define __SYS_OSINFO_H__

/* do not use this value to get the kernel version, use uname instead... */
#define OS_VERSION "0.1"

#include <sys/cdefs.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern const char* os_ident;
extern const char* os_machine;
extern const char* os_date;
extern const char* os_version;
extern const char* os_copyright;
extern char	   os_hostname[];
#endif

__END_EXTERN_C__

#endif
