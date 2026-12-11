#ifndef __SYS_BUS_H__
#define __SYS_BUS_H__

typedef struct bus_space bus_space_t;

#include <sys/cdefs.h>
#include <sys/device.h>
#include <sys/types.h>

#include <stddef.h>

#ifdef __KERNEL__
#include <sys/io.h>
#include <machine/io.h>
#endif

struct bus_space {
	paddr_t port;
	paddr_t addr;
	paddr_t waddr;
	paddr_t stride;

	/* precomputed in bus_space_init */
	paddr_t rbase;
	paddr_t wbase;
	paddr_t rem;
};

#ifdef __KERNEL__

__BEGIN_EXTERN_C__

void bus_space_init(bus_space_t* space, paddr_t locators[DEVICE_LOCATOR_COUNT]);

__END_EXTERN_C__

#ifdef HAS_IO
#define BUS_IO_READ(sz) \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		return in##sz(space->port + offset); \
	}
#define BUS_IO_WRITE(sz, value) \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		out##sz(space->port + offset, value); \
\
		return; \
	}
#else
#define BUS_IO_READ(sz)
#define BUS_IO_WRITE(sz, value)
#endif

#define BUS(type, sz, n) \
	static __inline type bus_space_read##n(bus_space_t* space, paddr_t offset) { \
		volatile type* ptr; \
		paddr_t stride = space->stride == DEVICE_LOCATOR_UNSET ? sizeof(type) : space->stride; \
		BUS_IO_READ(sz) \
\
		ptr = (volatile type*)(space->rbase + offset * stride); \
\
		return ptr[space->rem / sizeof(type)]; \
	} \
\
	static __inline void bus_space_write##n(bus_space_t* space, paddr_t offset, type value) { \
		volatile type* ptr; \
		paddr_t stride = space->stride == DEVICE_LOCATOR_UNSET ? sizeof(type) : space->stride; \
		BUS_IO_WRITE(sz, value) \
\
		ptr = (volatile type*)(space->wbase + offset * stride); \
\
		ptr[space->rem / sizeof(type)] = value; \
	}

BUS(unsigned char, b, 8);
BUS(unsigned short, w, 16);
BUS(unsigned int, l, 32);

#define BUS_REGION_IO_NONE

#ifdef HAS_IO
#define BUS_REGION_READ8 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		insb(space->port + offset, out, count); \
		return; \
	}
#define BUS_REGION_WRITE8 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		outsb(space->port + offset, in, count); \
		return; \
	}
#define BUS_REGION_READ16 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		insw(space->port + offset, out, count); \
		return; \
	}
#define BUS_REGION_WRITE16 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		outsw(space->port + offset, in, count); \
		return; \
	}
#define BUS_REGION_READ32 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		insl(space->port + offset, out, count); \
		return; \
	}
#define BUS_REGION_WRITE32 \
	if(space->port != DEVICE_LOCATOR_UNSET) { \
		outsl(space->port + offset, in, count); \
		return; \
	}
#else
#define BUS_REGION_READ8   BUS_REGION_IO_NONE
#define BUS_REGION_WRITE8  BUS_REGION_IO_NONE
#define BUS_REGION_READ16  BUS_REGION_IO_NONE
#define BUS_REGION_WRITE16 BUS_REGION_IO_NONE
#define BUS_REGION_READ32  BUS_REGION_IO_NONE
#define BUS_REGION_WRITE32 BUS_REGION_IO_NONE
#endif

#define BUS_REGION(type, n, rio, wio) \
	static __inline void bus_space_read_region##n(bus_space_t* space, paddr_t offset, void* data, size_t count) { \
		type*  out = data; \
		size_t i; \
		rio \
		for(i = 0; i < count; i++) out[i] = bus_space_read##n(space, offset + i); \
	} \
\
	static __inline void bus_space_write_region##n(bus_space_t* space, paddr_t offset, const void* data, size_t count) { \
		const type* in = data; \
		size_t	    i; \
		wio \
		for(i = 0; i < count; i++) bus_space_write##n(space, offset + i, in[i]); \
	}

BUS_REGION(unsigned char, 8, BUS_REGION_READ8, BUS_REGION_WRITE8);
BUS_REGION(unsigned short, 16, BUS_REGION_READ16, BUS_REGION_WRITE16);
BUS_REGION(unsigned int, 32, BUS_REGION_READ32, BUS_REGION_WRITE32);

#undef BUS_REGION_READ8
#undef BUS_REGION_WRITE8
#undef BUS_REGION_READ16
#undef BUS_REGION_WRITE16
#undef BUS_REGION_READ32
#undef BUS_REGION_WRITE32
#undef BUS_REGION_IO_NONE
#undef BUS_REGION
#undef BUS
#undef BUS_IO_READ
#undef BUS_IO_WRITE

#endif /* __KERNEL__ */

#endif
