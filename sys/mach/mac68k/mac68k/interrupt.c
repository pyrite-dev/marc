#include <sys/interrupt.h>

int _intr_vector(unsigned int irq) {
	if(irq == 1) return 25; /* VIA1 */
	if(irq == 2) return 26; /* SCC (Mac Plus) or VIA2 (Mac II) */
	if(irq == 4) return 28; /* SCC (Mac II) */

	return -1;
}
