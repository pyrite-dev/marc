#ifndef __SYS_SYSCALL_H__
#define __SYS_SYSCALL_H__

#include <sys/cdefs.h>
#include <machine/regs.h>

#define SYS_syscall	    0
#define SYS_exit	    1
#define SYS_fork	    2
#define SYS_vfork	    3
#define SYS_getpid	    4
#define SYS_wait	    5
#define SYS_waitpid	    6
#define SYS_exec	    7
#define SYS_read	    8
#define SYS_write	    9
#define SYS_seek	    10
#define SYS_ioctl	    11
#define SYS_open	    12
#define SYS_close	    13
#define SYS_getdents	    14
#define SYS_mount	    15
#define SYS_umount	    16
#define SYS_brk		    17
#define SYS_halloc	    18
#define SYS_dup2	    19
#define SYS_fcntl	    20
#define SYS_signal	    21
#define SYS_umask	    22
#define SYS_times	    23
#define SYS_kill	    24
#define SYS_unlink	    25
#define SYS_mkdir	    26
#define SYS_rmdir	    27
#define SYS_rename	    28
#define SYS_ftruncate	    29
#define SYS_stat	    30
#define SYS_fstat	    31
#define SYS_access	    32
#define SYS_chdir	    33
#define SYS_getcwd	    34
#define SYS_pipe	    35
#define SYS_sigreturn	    36
#define SYS_chmod	    37
#define SYS_fchmod	    38
#define SYS_chown	    39
#define SYS_fchown	    40
#define SYS_getuid	    41
#define SYS_geteuid	    42
#define SYS_getgid	    43
#define SYS_getegid	    44
#define SYS_getppid	    45
#define SYS_setuid	    46
#define SYS_setgid	    47
#define SYS_seteuid	    48
#define SYS_setegid	    49
#define SYS_fchdir	    50
#define SYS_utimes	    51
#define SYS_chflags	    52
#define SYS_fchflags	    53
#define SYS_getgroups	    54
#define SYS_setgroups	    55
#define SYS_sigaction	    56
#define SYS_sigprocmask	    57
#define SYS_sigpending	    58
#define SYS_wait3	    59
#define SYS_wait4	    60
#define SYS_sigsuspend	    61
#define SYS_sleep	    62
#define SYS_setpgid	    63
#define SYS_getpgid	    64
#define SYS_getrlimit	    65
#define SYS_setrlimit	    66
#define SYS_uname	    67
#define SYS_getpriority	    68
#define SYS_setpriority	    69
#define SYS_setsid	    70
#define SYS_setlogin	    71
#define SYS_getlogin	    72
#define SYS_alarm	    73
#define SYS_gettimeofday    74
#define SYS_sethostname	    75
#define SYS_select	    76
#define SYS_getrusage	    77
#define SYS_readv	    78
#define SYS_writev	    79
#define SYS_chroot	    80
#define SYS_hfree	    81
#define SYS_vm86	    82
#define SYS_socket	    83
#define SYS_bind	    84
#define SYS_listen	    85
#define SYS_accept	    86
#define SYS_connect	    87
#define SYS_socketpair	    88
#define SYS_shutdown	    89
#define SYS_getsockname	    90
#define SYS_getpeername	    91
#define SYS_send	    92
#define SYS_recv	    93
#define SYS_sendmsg	    94
#define SYS_recvmsg	    95
#define SYS_sendto	    96
#define SYS_recvfrom	    97
#define SYS_setsockopt	    98
#define SYS_getsockopt	    99
#define SYS_flock	    100
#define SYS_lstat	    101
#define SYS_readlink	    102
#define SYS_symlink	    103
#define SYS_link	    104
#define SYS_clone	    105
#define SYS_futex	    106
#define SYS_exit_group	    107
#define SYS_set_thread_area 108
#define SYS_get_thread_area 109
#define SYS_swapon	    110
#define SYS_swapoff	    111
#define SYS_mmap	    112
#define SYS_munmap	    113
#define SYS_getloadavg	    114
#define SYS_getentropy	    115
#define SYS_getprocents	    116
#define SYS_mknod	    117
#define SYS_settimeofday    118
#define SYS_ppoll	    119
#define SYS_statfs	    120
#define SYS_fstatfs	    121
#define SYS_getfsstat	    122
#define SYS_atomic	    123

#define HALLOC_UNIT 4096

struct syscall_args {
	reg_t number;
	reg_t arg1;
	reg_t arg2;
	reg_t arg3;
	reg_t arg4;
	reg_t arg5;
	reg_t arg6;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void syscall_init(void);

void syscall_dispatch(struct iregs* iregs);

reg_t _syscall_entry(reg_t number, reg_t arg1, reg_t arg2, reg_t arg3, reg_t arg4, reg_t arg5, reg_t arg6);

void _syscall_args(struct iregs* iregs, struct syscall_args* args);
void _syscall_return(struct iregs* iregs, reg_t v);
#endif

reg_t _syscall(reg_t number, ...);

__END_EXTERN_C__

#endif
