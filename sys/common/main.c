#include <sys/cons.h>
#include <sys/machdep.h>
#include <sys/interrupt.h>
#include <sys/osinfo.h>
#include <sys/kmem.h>
#include <sys/device.h>
#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/syscall.h>
#include <sys/proc.h>
#include <sys/vfs.h>

#include <sys/major.h>

#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <sys/wait.h>

static void proc_main(void* arg) {
	pid_t pid;
	int   st;

	if((pid = vfork()) == 0) {
		char* argv[] = {"a.out", "test", NULL};

		if(execve("/mnt/a.out", argv, NULL) < 0) {
			dprintf(1, "execve: %s\n", strerror(errno));
		}

		_exit(0);
	}

	waitpid(pid, &st, 0);

	dprintf(1, "Child PID was %d, exit status %d\n", pid, st);
}

void kmain(void) {
	intr_flags_t flags;

	machdep_init();
	intr_init();
	syscall_init();
	sched_init();
	cons_init();

	kprintf("Marc/%s %s (%s): %s\r\n", os_machine, os_version, os_ident, os_date);
	kprintf("Available memory = %ld KB\r\n", (long)kmem_avail / 1024);
	kprintf("\r\n");
	device_init();

	flags = _intr_save();
	kmem_use_spinlock();
	device_start();
	_intr_restore(flags);

	vfs_init();
	file_init();
	proc_init();

	vfs_mount("/mnt", "cdfs", DEVICE_MAKE(BDEV_MAJOR_CDROM, 0));
	if(vfs_mount("/mnt", "ext2", DEVICE_MAKE(BDEV_MAJOR_DISK, 0)) != 0) {
		vfs_mount("/mnt", "ext2", DEVICE_MAKE(BDEV_MAJOR_DISK, 1));
	}
	vfs_mount("/dev", "devfs", 0);

	proc_spawn(proc_main, NULL);

	sched_start();
}
