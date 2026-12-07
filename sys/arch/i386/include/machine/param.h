#ifndef __MACHINE_PARAM_H__
#define __MACHINE_PARAM_H__

#define ALIGNBYTES 3
#define ALIGN(p)   (((unsigned long)(p) + ALIGNBYTES) & ~ALIGNBYTES)

#define VM_USER_BASE   0x00000000U
#define VM_USER_TOP    0x80000000U
#define VM_KERNEL_BASE 0x80000000U
#define VM_MAX_ADDRESS 0xffffffffU

#endif
