#include <sys/interrupt.h>

int _intr_vector(unsigned int irq) {
	if(irq < 16) return 0x20 + irq;

	return -1;
}
