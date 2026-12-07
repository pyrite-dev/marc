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

#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <sys/wait.h>

static void proc_main(void* arg) {
	char* argv[] = {"/bin/sh", NULL};
	int   fd     = open("/dev/tty1", O_RDWR, 0);
	if(fd >= 0 && vfork() == 0) {
		if(fd != 0) dup2(fd, 0);
		dup2(0, 1);
		dup2(0, 2);
		if(fd > 2) close(fd);

		execve("/bin/sh", argv, NULL);
		_exit(0);
	}
	execve("/bin/sh", argv, NULL);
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
	kprintf("Copyright (c) 2026 Pyrite development team.\r\n");
	kprintf("Copyright (c) 1993-2004 Sun Microsystems, Inc.\r\n");
	kprintf("Copyright (c) 1980-1995 The Regents of the University of California.\r\n");
	kprintf("All rights reserved.\r\n");
	kprintf("\n");

	device_init();

	flags = _intr_save();
	kmem_use_spinlock();
	device_start();
	_intr_restore(flags);

	vfs_init();
	file_init();
	proc_init();

	vfs_mount("/", "cdfs", DEVICE_MAKE(BDEV_MAJOR_CDROM, 0));
	if(vfs_mount("/", "ext2", DEVICE_MAKE(BDEV_MAJOR_DISK, 0)) != 0) {
		vfs_mount("/", "ext2", DEVICE_MAKE(BDEV_MAJOR_DISK, 1));
	}
	vfs_mount("/dev", "devfs", 0);
	vfs_mount("/tmp", "tmpfs", 0);

	proc_spawn(proc_main, NULL);

	sched_start();
}
