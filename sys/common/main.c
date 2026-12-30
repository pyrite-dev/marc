#include <sys/cons.h>
#include <sys/machdep.h>
#include <sys/initrd.h>
#include <sys/interrupt.h>
#include <sys/osinfo.h>
#include <sys/kmem.h>
#include <sys/vm.h>
#include <sys/device.h>
#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/syscall.h>
#include <sys/select.h>
#include <sys/panic.h>
#include <sys/proc.h>
#include <sys/rtc.h>
#include <sys/vfs.h>
#include <net/if.h>
#include <sys/inet_glue.h>

#include <sys/major.h>

#include <unistd.h>

static char copyright[256]; /* FIXME: not so safe */

const char* os_copyright =
    "Copyright (c) 2026 Pyrite development team.\n"
    "Copyright (c) 1993-2004 Sun Microsystems, Inc.\n"
    "Copyright (c) 1980-1995 The Regents of the University of California.\n"
    "All rights reserved.\n";

void* initrd_start;
void* initrd_end;

static void proc_main(void* arg) {
	char* init_argv[] = {"/sbin/init", NULL};
	execve(init_argv[0], init_argv, NULL);
}

void kmain(void) {
	intr_flags_t flags;
	int	     i, n = 0;

	machdep_init();
	intr_init();
	syscall_init();
	sched_init();
	cons_init();

	for(i = 0; os_copyright[i] != 0; i++) {
		if(os_copyright[i] == '\n') copyright[n++] = '\r';
		copyright[n++] = os_copyright[i];
	}

	kprintf("Marc/%s %s (%s): %s\r\n", os_machine, os_version, os_ident, os_date);
	kprintf("Available memory = %lu KB\r\n", (unsigned long)kmem_avail / 1024);
	kprintf("VM               = %s\r\n", vm_mode_name());
	kprintf("\r\n");
	kprintf("%s\r\n", copyright);

	if_init();
	device_init();

	flags = _intr_save();
	kmem_use_spinlock();
	device_start();
	_intr_restore(flags);

	rtc_init();
	vfs_init();
	select_init();
	file_init();
	proc_init();

	{
		static const struct {
			const char* type;
			int	    major;
			int	    minor;
		} roots[] = {
		    {"ext2", BDEV_MAJOR_MD, 0},
		    {"cdfs", BDEV_MAJOR_CDROM, 0},
		    {"ext2", BDEV_MAJOR_DISK, 0},
		    {"ext2", BDEV_MAJOR_DISK, 1}};
		int err = -1;

		for(i = 0; i < 4 && err != 0; i++) {
			if(i == 0 && initrd_start == NULL) continue;
			err = vfs_mount("/", roots[i].type, DEVICE_MAKE(roots[i].major, roots[i].minor), NULL, "/");
			kprintf("root: %s dev %d:%d err %d\r\n", roots[i].type, roots[i].major, roots[i].minor, err);
		}
		if(err != 0) panic("rootfs mount failed");
	}

	proc_spawn(proc_main, NULL); /* pid 1: init */
	inet_init();		     /* net thread must not take pid 1 */

	sched_start();
}
