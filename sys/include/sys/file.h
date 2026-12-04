#ifndef __SYS_FILE_H__
#define __SYS_FILE_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/stat.h>

#include <stddef.h>

#define NFILE 32

struct proc;
struct vnode;

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void file_init(void);
void file_close_proc(struct proc* proc);
void file_fork_proc(struct proc* parent, struct proc* child);

int vnode_stat(struct vnode* vnode, struct stat* stat);

int sys_open(const char* path, int flags, mode_t mode);
int sys_close(int fd);
int sys_unlink(const char* path);
int sys_mkdir(const char* path, mode_t mode);
int sys_rmdir(const char* path);
int sys_rename(const char* oldpath, const char* newpath);
int sys_ftruncate(int fd, off_t length);
int sys_stat(const char* path, struct stat* buf);
int sys_fstat(int fd, struct stat* buf);
int sys_pipe(int* fds);
int sys_chdir(const char* path);
int sys_getcwd(char* buf, size_t size);
int sys_access(const char* path, int mode);
int sys_dup2(int oldfd, int newfd);
int sys_fcntl(int fd, int cmd, int arg);
int sys_read(int fd, void* buffer, size_t count);
int sys_write(int fd, const void* buffer, size_t count);
int sys_lseek(int fd, off_t offset, int whence);
int sys_ioctl(int fd, unsigned long cmd, void* data);
int sys_getdents(int fd, void* buffer, size_t count);
int sys_mount(const char* path, const char* type, const char* source);
int sys_umount(const char* path);
#endif

__END_EXTERN_C__

#endif
