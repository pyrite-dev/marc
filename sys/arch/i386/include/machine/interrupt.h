#ifndef __MACHINE_INTERRUPT_H__
#define __MACHINE_INTERRUPT_H__

typedef unsigned int intr_flags_t;

void i386_vm86_iomap(int allow);
void i386_tls_activate(unsigned int base);

#endif
