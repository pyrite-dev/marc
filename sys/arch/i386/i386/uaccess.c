#include <sys/uaccess.h>
#include <sys/errno.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <machine/pmap.h>
#include <machine/param.h>
#include <sys/vm.h>
#include <sys/sched.h>
#include <sys/interrupt.h>

#include <setjmp.h>
#include <string.h>

static unsigned int uaccess_getflags(void) {
	unsigned int flags;

	__asm__ __volatile__("pushfl; popl %0" : "=r"(flags));

	return flags;
}

int uaccess_fault(void) {
	thread_t* thread = thread_current();

	if(thread == NULL || !thread->uaccess_active) return 0;

	thread->uaccess_active = 0;

	__asm__ __volatile__("pushl %0; popfl" ::"r"(thread->uaccess_flags) : "memory");

	longjmp(thread->uaccess_jmp, 1);

	return 1;
}

static pmap_t uaccess_pmap(void) {
	proc_t* proc = proc_current();

	if(proc == NULL) return pmap_kernel();

	return proc->pmap;
}

static int uaccess_range_ok(const void* addr, size_t len, int write) {
	pmap_t pmap = uaccess_pmap();

	/* kernel-pmap procs (pre-exec init) still only get user addresses */
	if(pmap == NULL || pmap == pmap_kernel()) return (unsigned int)addr < VM_USER_TOP && len <= (size_t)(VM_USER_TOP - (unsigned int)addr);

	if(pmap_user_ok(pmap, addr, len, write)) return 1;

	if(vm_fault_range(proc_current(), addr, len, write) != 0) return 0;
	return pmap_user_ok(pmap, addr, len, write);
}

static int uaccess_byte_ok(const void* addr) {
	pmap_t pmap = uaccess_pmap();

	if(pmap == NULL || pmap == pmap_kernel()) return (unsigned int)addr < VM_USER_TOP;

	return pmap_user_ok(pmap, addr, 1, 0);
}

static int uaccess_enter(void) {
	thread_t* thread = thread_current();

	if(thread == NULL || thread->uaccess_active) return -1;

	thread->uaccess_flags = uaccess_getflags();

	if(setjmp(thread->uaccess_jmp) != 0) return -1;

	thread->uaccess_active = 1;

	return 0;
}

static void uaccess_leave(void) {
	thread_t* thread = thread_current();

	if(thread != NULL) thread->uaccess_active = 0;
}

static int uaccess_pin(const void* addr, size_t len, int write) {
	thread_t* thread = thread_current();
	int	  i;

	if(vm_pin_range(proc_current(), addr, len, write) == 0) return 1;
	if(!vm_addr_mapped(proc_current(), addr, len)) return 0;
	if(thread == NULL || thread->preempt != 0 || intr_nesting != 0) return 0;
	for(i = 0; i < 8; i++) {
		(void)vm_pressure_relief();
		_sched_yield();
		if(vm_pin_range(proc_current(), addr, len, write) == 0) return 1;
	}
	return 0;
}

static int copy_chunked(void* dst, const void* src, size_t len, int write, int out) {
	while(len > 0) {
		size_t chunk = VM_PAGE_SIZE - (((unsigned int)(out ? dst : src)) & VM_PAGE_MASK);
		int    pinned;

		if(chunk > len) chunk = len;
		pinned = uaccess_pin(out ? dst : src, chunk, write);
		if(!pinned) return EFAULT;
		if(uaccess_enter() != 0) {
			vm_unpin_range(proc_current(), out ? dst : src, chunk);
			return EFAULT;
		}
		memcpy(dst, src, chunk);
		uaccess_leave();
		vm_unpin_range(proc_current(), out ? dst : src, chunk);
		dst = (char*)dst + chunk;
		src = (const char*)src + chunk;
		len -= chunk;
	}
	return 0;
}

int copyin(void* kaddr, const void* uaddr, size_t len) {
	int pinned;

	if(len == 0) return 0;
	if(vm_paged_proc(proc_current())) return copy_chunked(kaddr, uaddr, len, 0, 0);
	pinned = vm_pin_range(proc_current(), uaddr, len, 0) == 0;
	if(!pinned && !uaccess_range_ok(uaddr, len, 0)) return EFAULT;
	if(uaccess_enter() != 0) {
		if(pinned) vm_unpin_range(proc_current(), uaddr, len);
		return EFAULT;
	}

	memcpy(kaddr, uaddr, len);

	uaccess_leave();
	if(pinned) vm_unpin_range(proc_current(), uaddr, len);

	return 0;
}

int copyout(void* uaddr, const void* kaddr, size_t len) {
	int pinned;

	if(len == 0) return 0;
	if(vm_paged_proc(proc_current())) return copy_chunked(uaddr, kaddr, len, 1, 1);
	pinned = vm_pin_range(proc_current(), uaddr, len, 1) == 0;
	if(!pinned && !uaccess_range_ok(uaddr, len, 1)) return EFAULT;
	if(uaccess_enter() != 0) {
		if(pinned) vm_unpin_range(proc_current(), uaddr, len);
		return EFAULT;
	}

	memcpy(uaddr, kaddr, len);

	uaccess_leave();
	if(pinned) vm_unpin_range(proc_current(), uaddr, len);

	return 0;
}

int copyinstr(void* kaddr, const void* uaddr, size_t maxlen, size_t* copied) {
	char*	    dst = (char*)kaddr;
	const char* src = (const char*)uaddr;
	size_t	    i	= 0;

	if(copied != NULL) *copied = 0;
	if(maxlen == 0) return ENAMETOOLONG;

	while(i < maxlen) {
		size_t chunk = VM_PAGE_SIZE - ((unsigned int)(src + i) & VM_PAGE_MASK);
		size_t j;
		int    pinned;

		if(chunk > maxlen - i) chunk = maxlen - i;

		pinned = vm_paged_proc(proc_current()) ? uaccess_pin(src + i, chunk, 0)
						       : vm_pin_range(proc_current(), src + i, chunk, 0) == 0;
		if(!pinned && (vm_paged_proc(proc_current()) || !uaccess_byte_ok(src + i))) return EFAULT;
		if(uaccess_enter() != 0) {
			if(pinned) vm_unpin_range(proc_current(), src + i, chunk);
			return EFAULT;
		}

		for(j = 0; j < chunk; j++) {
			dst[i + j] = src[i + j];
			if(dst[i + j] == '\0') {
				uaccess_leave();
				if(pinned) vm_unpin_range(proc_current(), src + i, chunk);
				if(copied != NULL) *copied = i + j + 1;
				return 0;
			}
		}

		uaccess_leave();
		if(pinned) vm_unpin_range(proc_current(), src + i, chunk);
		i += chunk;
	}

	if(copied != NULL) *copied = maxlen;

	return ENAMETOOLONG;
}
