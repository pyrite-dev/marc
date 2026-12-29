#ifndef __SYS_FILE_H__
#define __SYS_FILE_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/time.h>

#include <stddef.h>

#ifndef __KERNEL__
#include <sys/fcntl.h>
#endif

struct proc;
struct file;
struct vnode;
struct selinfo;
struct iovec;
struct sockaddr;

__BEGIN_EXTERN_C__

#ifndef __KERNEL__
int flock(int fd, int operation);
#endif

#ifdef __KERNEL__
void	      file_init(void);
void	      file_ensure_std(void);
void	      file_close_proc(struct proc* proc);
struct file*  file_hold(int fd);
struct vnode* file_vnode_hold(int fd);
void	      file_drop(struct file* file);
void	      file_close_cloexec(struct proc* proc);
void	      file_fork_proc(struct proc* parent, struct proc* child);

int vnode_stat(struct vnode* vnode, struct stat* stat);

#define PERM_READ  0x04
#define PERM_WRITE 0x02
#define PERM_EXEC  0x01

int perm_allowed(struct proc* proc, struct stat* stat, int want, int use_real);

int sys_open(const char* path, int flags, mode_t mode);
int sys_close(int fd);
int sys_unlink(const char* path);
int sys_mkdir(const char* path, mode_t mode);
int sys_rmdir(const char* path);
int sys_rename(const char* oldpath, const char* newpath);
int sys_ftruncate(int fd, off_t length);
int sys_stat(const char* path, struct stat* buf);
int sys_lstat(const char* path, struct stat* buf);
int sys_readlink(const char* path, char* buf, size_t bufsiz);
int sys_symlink(const char* target, const char* path);
int sys_link(const char* oldpath, const char* newpath);
int sys_mknod(const char* path, mode_t mode, dev_t dev);
int sys_fstat(int fd, struct stat* buf);
int sys_pipe(int* fds);
int file_canon_path(const char* path, char* out, size_t out_size);
int sys_socket(int domain, int type, int protocol);
int sys_bind(int fd, const struct sockaddr* addr, int len);
int sys_listen(int fd, int backlog);
int sys_accept(int fd, struct sockaddr* addr, int* len);
int sys_connect(int fd, const struct sockaddr* addr, int len);
int sys_socketpair(int domain, int type, int protocol, int* sv);
int sys_shutdown(int fd, int how);
int sys_getsockname(int fd, struct sockaddr* addr, int* len);
int sys_getpeername(int fd, struct sockaddr* addr, int* len);
int sys_send(int fd, const void* buf, size_t len, int flags);
int sys_recv(int fd, void* buf, size_t len, int flags);
struct msghdr;
int sys_sendmsg(int fd, const struct msghdr* msg, int flags);
int sys_recvmsg(int fd, struct msghdr* msg, int flags);
int sys_sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, int addrlen);
int sys_recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, int* addrlen);
int sys_setsockopt(int fd, int level, int name, const void* val, int len);
int sys_getsockopt(int fd, int level, int name, void* val, int* len);
int sys_chdir(const char* path);
int sys_getcwd(char* buf, size_t size);
int sys_access(const char* path, int mode);
int sys_chmod(const char* path, mode_t mode);
int sys_fchmod(int fd, mode_t mode);
int sys_chown(const char* path, uid_t uid, gid_t gid);
int sys_fchown(int fd, uid_t uid, gid_t gid);
int sys_fchdir(int fd);
int sys_chroot(const char* path);
int sys_utimes(const char* path, const struct timeval* times);
int sys_chflags(const char* path, u_long flags);
int sys_fchflags(int fd, u_long flags);
int sys_dup2(int oldfd, int newfd);
int sys_fcntl(int fd, int cmd, int arg);
int sys_flock(int fd, int how);

int		file_poll(int fd, int events, int* ready);
struct selinfo* file_selinfo(int fd, int write);

int sys_read(int fd, void* buffer, size_t count);
int sys_write(int fd, const void* buffer, size_t count);
int sys_readv(int fd, const struct iovec* iov, int iovcnt);
int sys_writev(int fd, const struct iovec* iov, int iovcnt);
int sys_lseek(int fd, off_t offset, int whence);
int sys_ioctl(int fd, unsigned long cmd, void* data);
int sys_getdents(int fd, void* buffer, size_t count);
int sys_mount(const char* path, const char* type, const char* source);
int sys_umount(const char* path);
int sys_statfs(const char* path, struct statfs* buf);
int sys_fstatfs(int fd, struct statfs* buf);
int sys_getfsstat(struct statfs* buf, long bufsize, int flags);
#endif

__END_EXTERN_C__

#endif
