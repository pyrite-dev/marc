#ifdef __cplusplus
#error "Do not use C++.  See the INSTALL file."
#endif

#define _GNU_SOURCE
#include <sys/types.h>
#include <stddef.h>

#define MAN_CONF_FILE	"/etc/man.conf"
#define MANPATH_BASE	"/usr/share/man"
#define MANPATH_DEFAULT "/usr/share/man"
#define OSENUM		MANDOC_OS_OTHER
#define UTF8_LOCALE	"C.utf8"

#define HAVE_DIRENT_NAMLEN     1
#define HAVE_ENDIAN	       0
#define HAVE_ERR	       1
#define HAVE_FTS	       1
#define HAVE_FTS_COMPARE_CONST 0
#define HAVE_GETLINE	       0
#define HAVE_GETSUBOPT	       0
#define HAVE_ISBLANK	       1
#define HAVE_LESS_T	       0
#define HAVE_MKDTEMP	       0
#define HAVE_MKSTEMPS	       0
#define HAVE_NTOHL	       0
#define HAVE_PLEDGE	       0
#define HAVE_PROGNAME	       0
#define HAVE_REALLOCARRAY      0
#define HAVE_RECALLOCARRAY     0
#define HAVE_REWB_BSD	       0
#define HAVE_REWB_SYSV	       0
#define HAVE_SANDBOX_INIT      0
#define HAVE_STRCASESTR	       0
#define HAVE_STRINGLIST	       0
#define HAVE_STRLCAT	       0
#define HAVE_STRLCPY	       0
#define HAVE_STRNDUP	       0
#define HAVE_STRPTIME	       0
#define HAVE_STRSEP	       1
#define HAVE_STRTONUM	       0
#define HAVE_SYS_ENDIAN	       1
#define HAVE_VASPRINTF	       0
#define HAVE_WCHAR	       0
#define HAVE_OHASH	       0
#define NEED_XPG4_2	       0

#define BINM_APROPOS	"apropos"
#define BINM_CATMAN	"catman"
#define BINM_MAKEWHATIS "makewhatis"
#define BINM_MAN	"man"
#define BINM_SOELIM	"soelim"
#define BINM_WHATIS	"whatis"
#define BINM_PAGER	"more"

extern const char* getprogname(void);
extern void	   setprogname(const char*);
extern void*	   recallocarray(void*, size_t, size_t, size_t);
extern void*	   reallocarray(void*, size_t, size_t);
extern char*	   strndup(const char*, size_t);
extern char*	   strcasestr(const char*, const char*);
extern char*	   mkdtemp(char*);
extern long long   strtonum(const char*, long long, long long, const char**);
extern int	   getsubopt(char**, char* const*, char**);
extern int	   mkstemps(char*, int);

#define be32toh(x) btohl(x)
#define htobe32(x) htobl(x)
