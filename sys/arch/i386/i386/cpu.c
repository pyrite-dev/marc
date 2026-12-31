#include <machine/cpu.h>

static unsigned int cpu_features;
static int	    cpu_detected;

static int cpu_has_cpuid(void) {
	unsigned int flags;
	unsigned int toggled;

	__asm__ __volatile__("pushfl; popl %0" : "=r"(flags));
	__asm__ __volatile__("pushl %0; popfl" ::"r"(flags ^ (1U << 21)) : "memory");
	__asm__ __volatile__("pushfl; popl %0" : "=r"(toggled));
	__asm__ __volatile__("pushl %0; popfl" ::"r"(flags) : "memory");

	return (flags ^ toggled) & (1U << 21) ? 1 : 0;
}

static int cpu_has_fpu(void) {
	unsigned int   cr0;
	unsigned short cw;

	__asm__ __volatile__("mov %%cr0, %0" : "=r"(cr0));
	cr0 &= ~((1U << 2) | (1U << 3)); /* EM, TS */
	cr0 |= (1U << 1);		 /* MP */
	__asm__ __volatile__("mov %0, %%cr0" ::"r"(cr0) : "memory");

	cw = 0x5a5a;
	__asm__ __volatile__("fnstcw %0" : "=m"(cw));

	return cw != 0x5a5a;
}

unsigned int i386_cpu_features(void) {
	unsigned int eax, ebx, ecx, edx;

	if(cpu_detected) return cpu_features;
	cpu_detected = 1;

	if(cpu_has_cpuid()) {
		cpu_features |= I386_CPU_CPUID;
		__asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0));
		if(eax >= 1) {
			__asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1));
			if(edx & (1U << 0)) cpu_features |= I386_CPU_FPU;
			if(edx & (1U << 24)) cpu_features |= I386_CPU_FXSR;
			if(edx & (1U << 25)) cpu_features |= I386_CPU_SSE;
		}
	}

	if(!(cpu_features & I386_CPU_FPU) && cpu_has_fpu()) cpu_features |= I386_CPU_FPU;

	return cpu_features;
}

void i386_cpu_init(void) {
	unsigned int features = i386_cpu_features();
	unsigned int cr0, cr4;

	__asm__ __volatile__("mov %%cr0, %0" : "=r"(cr0));
	if(features & I386_CPU_FPU) {
		cr0 &= ~((1U << 2) | (1U << 3));		/* EM, TS */
		cr0 |= (1U << 1);				/* MP */
		if(features & I386_CPU_CPUID) cr0 |= (1U << 5); /* NE */
	} else {
		cr0 |= (1U << 2);				/* EM */
		cr0 &= ~(1U << 3);				/* TS */
	}
	__asm__ __volatile__("mov %0, %%cr0" ::"r"(cr0) : "memory");

	/* CR4 is 486+ */
	if(features & (I386_CPU_FXSR | I386_CPU_SSE)) {
		__asm__ __volatile__("mov %%cr4, %0" : "=r"(cr4));
		if(features & I386_CPU_FXSR) cr4 |= (1U << 9); /* OSFXSR */
		if(features & I386_CPU_SSE) cr4 |= (1U << 10); /* OSXMMEXCPT */
		__asm__ __volatile__("mov %0, %%cr4" ::"r"(cr4) : "memory");
	}
}
