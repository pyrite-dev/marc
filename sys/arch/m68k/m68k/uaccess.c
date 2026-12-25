#include <sys/uaccess.h>
#include <sys/errno.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/interrupt.h>
#include <sys/vm.h>
#include <machine/pmap.h>
#include <machine/param.h>

#include <setjmp.h>
#include <string.h>

static pmap_t uaccess_pmap(void) {
	proc_t* proc = proc_current();

	if(proc == NULL) return pmap_kernel();

	return proc->pmap;
}

static int uaccess_range_ok(const void* addr, size_t len, int write) {
	proc_t* proc = proc_current();
	pmap_t  pmap = uaccess_pmap();

	if(len == 0) return 1;

	/* kernel-pmap procs (pre-exec init) still only get user addresses */
	if(pmap == NULL || pmap == pmap_kernel())
		return (unsigned int)addr < VM_USER_TOP && len <= (size_t)(VM_USER_TOP - (unsigned int)addr);

	if(proc != NULL && vm_paged_proc(proc)) {
		if(vm_fault_range(proc, addr, len, write) != 0) return 0;
	}

	return pmap_user_ok(pmap, addr, len, write);
}

static unsigned int uaccess_get_sr(void) {
	unsigned int sr;

	__asm__ __volatile__("movew %%sr,%0" : "=d"(sr));

	return sr;
}

static void uaccess_set_sr(unsigned int sr) {
	__asm__ __volatile__("movew %0,%%sr" ::"d"(sr) : "cc");
}

int uaccess_fault(void) {
	thread_t* thread = thread_current();

	if(thread == NULL || !thread->uaccess_active) return 0;

	thread->uaccess_active = 0;

	uaccess_set_sr(thread->uaccess_flags);

	longjmp(thread->uaccess_jmp, 1);

	return 1;
}

static int uaccess_enter(void) {
	thread_t* thread = thread_current();

	if(thread == NULL || thread->uaccess_active) return -1;

	thread->uaccess_flags = uaccess_get_sr();

	if(setjmp(thread->uaccess_jmp) != 0) return -1;

	thread->uaccess_active = 1;

	return 0;
}

static void uaccess_leave(void) {
	thread_t* thread = thread_current();

	if(thread != NULL) thread->uaccess_active = 0;
}

int copyin(void* kaddr, const void* uaddr, size_t len) {
	if(len == 0) return 0;
	if(!uaccess_range_ok(uaddr, len, 0)) return EFAULT;
	if(uaccess_enter() != 0) return EFAULT;

	memcpy(kaddr, uaddr, len);

	uaccess_leave();

	return 0;
}

int copyout(void* uaddr, const void* kaddr, size_t len) {
	if(len == 0) return 0;
	if(!uaccess_range_ok(uaddr, len, 1)) return EFAULT;
	if(uaccess_enter() != 0) return EFAULT;

	memcpy(uaddr, kaddr, len);

	uaccess_leave();

	return 0;
}

int copyinstr(void* kaddr, const void* uaddr, size_t maxlen, size_t* copied) {
	char*	    dst = (char*)kaddr;
	const char* src = (const char*)uaddr;
	size_t	    i;

	if(copied != NULL) *copied = 0;
	if(maxlen == 0) return ENAMETOOLONG;

	if(uaccess_enter() != 0) return EFAULT;

	for(i = 0; i < maxlen; i++) {
		if(!uaccess_range_ok(src + i, 1, 0)) {
			uaccess_leave();
			return EFAULT;
		}

		dst[i] = src[i];

		if(dst[i] == '\0') {
			uaccess_leave();
			if(copied != NULL) *copied = i + 1;
			return 0;
		}
	}

	uaccess_leave();

	if(copied != NULL) *copied = maxlen;

	return ENAMETOOLONG;
}
