#ifndef _MACHINE_CPU_H_
#define _MACHINE_CPU_H_

#define I386_CPU_CPUID (1U << 0)
#define I386_CPU_FPU   (1U << 1)
#define I386_CPU_FXSR  (1U << 2)
#define I386_CPU_SSE   (1U << 3)

unsigned int i386_cpu_features(void);
void	     i386_cpu_init(void);

#endif
