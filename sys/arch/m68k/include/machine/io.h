#ifndef __MACHINE_IO_H__
#define __MACHINE_IO_H__

/* Motorola 68000 doesn't have an IO bus; peripherals are typically memory mapped. */
#undef HAS_IO

#endif
