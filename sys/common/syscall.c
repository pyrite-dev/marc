#include <sys/syscall.h>
#include <sys/errno.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/poll.h>
#include <sys/mount.h>
#include <sys/interrupt.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/times.h>
#include <sys/time.h>
#include <sys/osinfo.h>
#include <sys/utsname.h>
#include <sys/uaccess.h>
#include <sys/vm86.h>
#include <sys/sched.h>
#include <sys/random.h>
#include <sys/procinfo.h>
#include <sys/swap.h>
#include <sys/mman.h>
#include <machine/syscall.h>

#include <stdio.h>
#include <stddef.h>
#include <string.h>

char os_hostname[MAXHOSTNAMELEN];

void syscall_init(void) {
#ifdef SYSCALL_VECTOR
	_intr_vector(SYSCALL_VECTOR, _syscall_entry);
#endif
}

static int syscall_call(struct syscall_args* args, struct iregs* iregs) {
	switch(args->number) {
	case SYS_syscall:
	{
		struct syscall_args inner;

		inner.number = args->arg1;
		inner.arg1   = args->arg2;
		inner.arg2   = args->arg3;
		inner.arg3   = args->arg4;
		inner.arg4   = args->arg5;
		inner.arg5   = args->arg6;
		inner.arg6   = 0;

		return syscall_call(&inner, iregs);
	}
	case SYS_exit:
		return sys_exit((int)args->arg1);
	case SYS_fork:
		return sys_fork(iregs);
	case SYS_vfork:
		return sys_vfork(iregs);
	case SYS_getpid:
		return sys_getpid();
	case SYS_wait:
		return sys_wait((int*)args->arg1);
	case SYS_waitpid:
		return sys_waitpid((pid_t)args->arg1, (int*)args->arg2, (int)args->arg3);
	case SYS_exec:
		return sys_exec((const char*)args->arg1, (char* const*)args->arg2, (char* const*)args->arg3);
	case SYS_read:
		return sys_read((int)args->arg1, (void*)args->arg2, (size_t)args->arg3);
	case SYS_write:
		return sys_write((int)args->arg1, (const void*)args->arg2, (size_t)args->arg3);
	case SYS_seek:
		return sys_lseek((int)args->arg1, (off_t)args->arg2, (int)args->arg3);
	case SYS_ioctl:
		return sys_ioctl((int)args->arg1, (unsigned long)args->arg2, (void*)args->arg3);
	case SYS_open:
		return sys_open((const char*)args->arg1, (int)args->arg2, (mode_t)args->arg3);
	case SYS_close:
		return sys_close((int)args->arg1);
	case SYS_getdents:
		return sys_getdents((int)args->arg1, (void*)args->arg2, (size_t)args->arg3);
	case SYS_mount:
		return sys_mount((const char*)args->arg1, (const char*)args->arg2, (const char*)args->arg3);
	case SYS_umount:
		return sys_umount((const char*)args->arg1);
	case SYS_brk:
		return sys_brk((void*)args->arg1);
	case SYS_halloc:
		return sys_halloc((int)args->arg1);
	case SYS_hfree:
		return sys_hfree((void*)args->arg1);
	case SYS_dup2:
		return sys_dup2((int)args->arg1, (int)args->arg2);
	case SYS_fcntl:
		return sys_fcntl((int)args->arg1, (int)args->arg2, (int)args->arg3);
	case SYS_flock:
		return sys_flock((int)args->arg1, (int)args->arg2);
	case SYS_lstat:
		return sys_lstat((const char*)args->arg1, (struct stat*)args->arg2);
	case SYS_readlink:
		return sys_readlink((const char*)args->arg1, (char*)args->arg2, (size_t)args->arg3);
	case SYS_symlink:
		return sys_symlink((const char*)args->arg1, (const char*)args->arg2);
	case SYS_link:
		return sys_link((const char*)args->arg1, (const char*)args->arg2);
	case SYS_clone:
		return sys_clone(iregs, (unsigned long)args->arg1, (void*)args->arg2,
				 (int*)args->arg3, (int*)args->arg4, (unsigned long)args->arg5);
	case SYS_futex:
		return sys_futex((volatile int*)args->arg1, (int)args->arg2, (int)args->arg3,
				 (const struct timespec*)args->arg4, (int*)args->arg5, (int)args->arg6);
	case SYS_exit_group:
		return sys_exit_group((int)args->arg1);
	case SYS_set_thread_area:
		return sys_set_thread_area((unsigned int)args->arg1);
	case SYS_get_thread_area:
		return sys_get_thread_area();
	case SYS_swapon:
		return sys_swapon((const char*)args->arg1);
	case SYS_swapoff:
		return sys_swapoff((const char*)args->arg1);
	case SYS_mmap:
		return sys_mmap((int)args->arg1, (size_t)args->arg2, (const struct mmap_seg*)args->arg3, (int)args->arg4);
	case SYS_munmap:
		return sys_munmap((void*)args->arg1);
	case SYS_getloadavg:
		return sys_getloadavg((long*)args->arg1);
	case SYS_getentropy:
		return sys_getentropy((void*)args->arg1, (size_t)args->arg2);
	case SYS_getprocents:
		return sys_getprocents((struct procinfo*)args->arg1, (int)args->arg2, (int*)args->arg3);
	case SYS_mknod:
		return sys_mknod((const char*)args->arg1, (mode_t)args->arg2, (dev_t)args->arg3);
	case SYS_signal:
		return sys_signal((int)args->arg1, (void (*)(int))args->arg2);
	case SYS_umask:
		return sys_umask((mode_t)args->arg1);
	case SYS_times:
		return sys_times((struct tms*)args->arg1);
	case SYS_kill:
		return sys_kill((pid_t)args->arg1, (int)args->arg2);
	case SYS_unlink:
		return sys_unlink((const char*)args->arg1);
	case SYS_mkdir:
		return sys_mkdir((const char*)args->arg1, (mode_t)args->arg2);
	case SYS_rmdir:
		return sys_rmdir((const char*)args->arg1);
	case SYS_rename:
		return sys_rename((const char*)args->arg1, (const char*)args->arg2);
	case SYS_ftruncate:
		return sys_ftruncate((int)args->arg1, (off_t)args->arg2);
	case SYS_stat:
		return sys_stat((const char*)args->arg1, (struct stat*)args->arg2);
	case SYS_fstat:
		return sys_fstat((int)args->arg1, (struct stat*)args->arg2);
	case SYS_access:
		return sys_access((const char*)args->arg1, (int)args->arg2);
	case SYS_chdir:
		return sys_chdir((const char*)args->arg1);
	case SYS_getcwd:
		return sys_getcwd((char*)args->arg1, (size_t)args->arg2);
	case SYS_pipe:
		return sys_pipe((int*)args->arg1);
	case SYS_sigreturn:
		return sys_sigreturn(iregs);
	case SYS_chmod:
		return sys_chmod((const char*)args->arg1, (mode_t)args->arg2);
	case SYS_fchmod:
		return sys_fchmod((int)args->arg1, (mode_t)args->arg2);
	case SYS_chown:
		return sys_chown((const char*)args->arg1, (uid_t)args->arg2, (gid_t)args->arg3);
	case SYS_fchown:
		return sys_fchown((int)args->arg1, (uid_t)args->arg2, (gid_t)args->arg3);
	case SYS_getuid:
		return sys_getuid();
	case SYS_geteuid:
		return sys_geteuid();
	case SYS_getgid:
		return sys_getgid();
	case SYS_getegid:
		return sys_getegid();
	case SYS_getppid:
		return sys_getppid();
	case SYS_setuid:
		return sys_setuid((uid_t)args->arg1);
	case SYS_setgid:
		return sys_setgid((gid_t)args->arg1);
	case SYS_seteuid:
		return sys_seteuid((uid_t)args->arg1);
	case SYS_setegid:
		return sys_setegid((gid_t)args->arg1);
	case SYS_fchdir:
		return sys_fchdir((int)args->arg1);
	case SYS_utimes:
		return sys_utimes((const char*)args->arg1, (const struct timeval*)args->arg2);
	case SYS_chflags:
		return sys_chflags((const char*)args->arg1, (u_long)args->arg2);
	case SYS_fchflags:
		return sys_fchflags((int)args->arg1, (u_long)args->arg2);
	case SYS_getgroups:
		return sys_getgroups((int)args->arg1, (gid_t*)args->arg2);
	case SYS_setgroups:
		return sys_setgroups((int)args->arg1, (const gid_t*)args->arg2);
	case SYS_sigaction:
		return sys_sigaction((int)args->arg1, (const struct sigaction*)args->arg2, (struct sigaction*)args->arg3);
	case SYS_sigprocmask:
		return sys_sigprocmask((int)args->arg1, (const sigset_t*)args->arg2, (sigset_t*)args->arg3);
	case SYS_sigpending:
		return sys_sigpending((sigset_t*)args->arg1);
	case SYS_wait3:
		return sys_wait3((int*)args->arg1, (int)args->arg2, (struct rusage*)args->arg3);
	case SYS_wait4:
		return sys_wait4((pid_t)args->arg1, (int*)args->arg2, (int)args->arg3, (struct rusage*)args->arg4);
	case SYS_sigsuspend:
		return sys_sigsuspend((const sigset_t*)args->arg1);
	case SYS_sleep:
		return sys_sleep((unsigned int)args->arg1);
	case SYS_setpgid:
		return sys_setpgid((pid_t)args->arg1, (pid_t)args->arg2);
	case SYS_getpgid:
		return sys_getpgid((pid_t)args->arg1);
	case SYS_getrlimit:
		return sys_getrlimit((int)args->arg1, (struct rlimit*)args->arg2);
	case SYS_setrlimit:
		return sys_setrlimit((int)args->arg1, (const struct rlimit*)args->arg2);
	case SYS_uname:
		return sys_uname((struct utsname*)args->arg1);
	case SYS_getpriority:
		return sys_getpriority((int)args->arg1, (id_t)args->arg2);
	case SYS_setpriority:
		return sys_setpriority((int)args->arg1, (id_t)args->arg2, (int)args->arg3);
	case SYS_setsid:
		return sys_setsid();
	case SYS_setlogin:
		return sys_setlogin((const char*)args->arg1);
	case SYS_getlogin:
		return sys_getlogin((char*)args->arg1, (size_t)args->arg2);
	case SYS_alarm:
		return sys_alarm((unsigned int)args->arg1);
	case SYS_gettimeofday:
		return sys_gettimeofday((struct timeval*)args->arg1, (void*)args->arg2);
	case SYS_settimeofday:
		return sys_settimeofday((const struct timeval*)args->arg1, (const void*)args->arg2);
	case SYS_sethostname:
		return sys_sethostname((const char*)args->arg1, (size_t)args->arg2);
	case SYS_select:
		return sys_select((int)args->arg1, (fd_set*)args->arg2, (fd_set*)args->arg3, (fd_set*)args->arg4, (struct timeval*)args->arg5);
	case SYS_ppoll:
		return sys_ppoll((struct pollfd*)args->arg1, (nfds_t)args->arg2, (const struct timespec*)args->arg3, (const sigset_t*)args->arg4);
	case SYS_statfs:
		return sys_statfs((const char*)args->arg1, (struct statfs*)args->arg2);
	case SYS_fstatfs:
		return sys_fstatfs((int)args->arg1, (struct statfs*)args->arg2);
	case SYS_getfsstat:
		return sys_getfsstat((struct statfs*)args->arg1, (long)args->arg2, (int)args->arg3);
	case SYS_atomic:
		return sys_atomic((volatile int*)args->arg1, (int)args->arg2, (int)args->arg3, (int)args->arg4);
	case SYS_getrusage:
		return sys_getrusage((int)args->arg1, (struct rusage*)args->arg2);
	case SYS_readv:
		return sys_readv((int)args->arg1, (const struct iovec*)args->arg2, (int)args->arg3);
	case SYS_writev:
		return sys_writev((int)args->arg1, (const struct iovec*)args->arg2, (int)args->arg3);
	case SYS_chroot:
		return sys_chroot((const char*)args->arg1);
	case SYS_socket:
		return sys_socket((int)args->arg1, (int)args->arg2, (int)args->arg3);
	case SYS_bind:
		return sys_bind((int)args->arg1, (const struct sockaddr*)args->arg2, (int)args->arg3);
	case SYS_listen:
		return sys_listen((int)args->arg1, (int)args->arg2);
	case SYS_accept:
		return sys_accept((int)args->arg1, (struct sockaddr*)args->arg2, (int*)args->arg3);
	case SYS_connect:
		return sys_connect((int)args->arg1, (const struct sockaddr*)args->arg2, (int)args->arg3);
	case SYS_socketpair:
		return sys_socketpair((int)args->arg1, (int)args->arg2, (int)args->arg3, (int*)args->arg4);
	case SYS_shutdown:
		return sys_shutdown((int)args->arg1, (int)args->arg2);
	case SYS_getsockname:
		return sys_getsockname((int)args->arg1, (struct sockaddr*)args->arg2, (int*)args->arg3);
	case SYS_getpeername:
		return sys_getpeername((int)args->arg1, (struct sockaddr*)args->arg2, (int*)args->arg3);
	case SYS_send:
		return sys_send((int)args->arg1, (const void*)args->arg2, (size_t)args->arg3, (int)args->arg4);
	case SYS_recv:
		return sys_recv((int)args->arg1, (void*)args->arg2, (size_t)args->arg3, (int)args->arg4);
	case SYS_sendmsg:
		return sys_sendmsg((int)args->arg1, (const struct msghdr*)args->arg2, (int)args->arg3);
	case SYS_recvmsg:
		return sys_recvmsg((int)args->arg1, (struct msghdr*)args->arg2, (int)args->arg3);
	case SYS_sendto:
		return sys_sendto((int)args->arg1, (const void*)args->arg2, (size_t)args->arg3, (int)args->arg4, (const struct sockaddr*)args->arg5, (int)args->arg6);
	case SYS_recvfrom:
		return sys_recvfrom((int)args->arg1, (void*)args->arg2, (size_t)args->arg3, (int)args->arg4, (struct sockaddr*)args->arg5, (int*)args->arg6);
	case SYS_setsockopt:
		return sys_setsockopt((int)args->arg1, (int)args->arg2, (int)args->arg3, (const void*)args->arg4, (int)args->arg5);
	case SYS_getsockopt:
		return sys_getsockopt((int)args->arg1, (int)args->arg2, (int)args->arg3, (void*)args->arg4, (int*)args->arg5);
#ifdef __i386__
	case SYS_vm86:
		return sys_vm86(iregs, (unsigned long)args->arg1, (unsigned long)args->arg2);
#endif
	default:
		return -ENOSYS;
	}
}

void syscall_dispatch(struct iregs* iregs) {
	struct syscall_args args;

	_syscall_args(iregs, &args);

	_syscall_return(iregs, (reg_t)syscall_call(&args, iregs));

	if(args.number != SYS_sigreturn) signal_deliver(iregs);
}

#define PRINT(x, y) snprintf((x), sizeof((x)), (y))
int sys_uname(struct utsname* buf) {
	struct utsname tmp;

	PRINT(tmp.sysname, "Marc");
	PRINT(tmp.nodename, os_hostname); /* TODO */
	PRINT(tmp.release, os_version);
	PRINT(tmp.version, os_version);
	PRINT(tmp.machine, os_machine);
	PRINT(tmp.copyright, os_copyright);

	copyout(buf, &tmp, sizeof(tmp));

	return 0;
}
#undef PRINT

int sys_sethostname(const char* name, size_t len) {
	char	tmp[MAXHOSTNAMELEN];
	proc_t* proc;
	int	error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(proc->euid != 0) return -EPERM;

	if((len + 1) > sizeof(tmp)) return -ERANGE;

	error = copyin(tmp, name, len);
	if(error != 0) return -error;

	tmp[len] = 0;

	strcpy(os_hostname, tmp);

	return 0;
}
