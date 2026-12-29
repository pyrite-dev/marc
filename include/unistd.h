#ifndef __UNISTD_H__
#define __UNISTD_H__

#define _POSIX_THREADS		     200112L
#define _POSIX_TIMEOUTS		     200112L
#define _POSIX_THREAD_SAFE_FUNCTIONS 200112L

#define _PC_LINK_MAX	     0
#define _PC_MAX_CANON	     1
#define _PC_MAX_INPUT	     2
#define _PC_NAME_MAX	     3
#define _PC_PATH_MAX	     4
#define _PC_PIPE_BUF	     5
#define _PC_CHOWN_RESTRICTED 6
#define _PC_NO_TRUNC	     7
#define _PC_VDISABLE	     8

#define _SC_ARG_MAX	     0
#define _SC_CLK_TCK	     2
#define _SC_NGROUPS_MAX	     3
#define _SC_OPEN_MAX	     4
#define _SC_PAGESIZE	     30
#define _SC_PAGE_SIZE	     _SC_PAGESIZE
#define _SC_NPROCESSORS_CONF 83
#define _SC_NPROCESSORS_ONLN 84

#define _CS_PATH 1

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/unistd.h>

#include <stddef.h>

__BEGIN_EXTERN_C__

void	     _exit(int status);
int	     brk(void* addr);
void*	     sbrk(long incr);
pid_t	     fork(void);
pid_t	     getpid(void);
int	     getentropy(void* buf, size_t len);
pid_t	     getppid(void);
int	     setpgid(pid_t pid, pid_t pgid);
pid_t	     getpgid(pid_t pid);
int	     setpgrp(pid_t pid, pid_t pgid);
pid_t	     getpgrp(void);
uid_t	     getuid(void);
uid_t	     geteuid(void);
gid_t	     getgid(void);
gid_t	     getegid(void);
int	     getgroups(int size, gid_t* list);
int	     setgroups(int size, const gid_t* list);
int	     setuid(uid_t uid);
int	     setgid(gid_t gid);
int	     seteuid(uid_t uid);
int	     setegid(gid_t gid);
int	     chown(const char* path, uid_t uid, gid_t gid);
int	     fchown(int fd, uid_t uid, gid_t gid);
pid_t	     vfork(void);
unsigned int sleep(unsigned int seconds);
int	     usleep(unsigned int usec);
int	     pause(void);
int	     execve(const char* path, char* const* argv, char* const* envp);
int	     execv(const char* path, char* const* argv);
int	     execl(const char* path, const char* arg, ...);
int	     execle(const char* path, const char* arg, ...);
int	     execlp(const char* file, const char* arg, ...);
int	     execvp(const char* file, char* const* argv);
pid_t	     setsid(void);
int	     daemon(int nochdir, int noclose);
int	     setlogin(const char* name);
unsigned int alarm(unsigned int seconds);
int	     gethostname(char* name, size_t len);
int	     sethostname(const char* name, size_t len);
int	     getdtablesize(void);

int nice(int incr);

int getentropy(void* buf, size_t len);

long pathconf(const char* path, int name);
long fpathconf(int fd, int name);
long sysconf(int name);
int  getpagesize(void);

int   close(int fd);
int   dup(int oldfd);
int   dup2(int oldfd, int newfd);
int   isatty(int fd);
char* ttyname(int fd);
int   ttyname_r(int fd, char* buf, size_t size);
char* getlogin(void);
int   getlogin_r(char* buf, size_t size);
int   unlink(const char* path);
int   unlinkat(int dirfd, const char* path, int flags);
int   link(const char* oldpath, const char* newpath);
int   linkat(int olddirfd, const char* oldpath, int newdirfd, const char* newpath, int flags);
int   rmdir(const char* path);
int   rename(const char* oldpath, const char* newpath);
int   renameat(int olddirfd, const char* oldpath, int newdirfd, const char* newpath);
int   ftruncate(int fd, off_t length);
int   truncate(const char* path, off_t length);
int   chdir(const char* path);
int   chroot(const char* path);
int   revoke(const char* path);
int   vhangup(void);
int   fchdir(int fd);
char* getcwd(char* buf, size_t size);
char* getwd(char* buf);
int   access(const char* path, int mode);
int   faccessat(int dirfd, const char* path, int mode, int flags);
int   pipe(int fds[2]);

ssize_t read(int fd, void* buf, size_t count);
ssize_t write(int fd, const void* buf, size_t count);
off_t	lseek(int fd, off_t offset, int whence);
int	mount(const char* path, const char* type, const char* source);
int	umount(const char* path);
int	swapon(const char* path);
int	swapoff(const char* path);

void* _halloc(long size);

extern int   opterr;
extern int   optind;
extern int   optopt;
extern int   optreset;
extern char* optarg;

int getopt(int nargc, char* const* nargv, const char* ostr);

extern char** environ;

ssize_t readlink(const char* path, char* buf, size_t bufsiz);
ssize_t readlinkat(int dirfd, const char* path, char* buf, size_t bufsiz);
int	symlink(const char* target, const char* link);
int	symlinkat(const char* target, int newdirfd, const char* linkpath);

int chflags(const char* path, u_long flags);
int fchflags(int fd, u_long flags);
int fsync(int fd);
int undelete(const char* path);

void*  setmode(const char* mode_str);
mode_t getmode(const void* set, mode_t mode);

char* crypt(const char* key, const char* setting);
int   des_setkey(const char* key);
int   des_cipher(const char* in, char* out, long salt, int num_iter);
int   setkey(const char* key);
int   encrypt(char* block, int flag);

char* getpass(const char* prompt);

char* getusershell(void);
void  setusershell(void);
void  endusershell(void);

int initgroups(const char* uname, int agroup);
int getgrouplist(const char* uname, int agroup, int* groups, int* grpcnt);

int ttyslot(void);

void sync(void);

__END_EXTERN_C__

#endif
