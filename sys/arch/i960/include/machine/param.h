#ifndef __MACHINE_PARAM_H__
#define __MACHINE_PARAM_H__

#define ALIGNBYTES 3
#define ALIGN(p)   (((unsigned long)(p) + ALIGNBYTES) & ~ALIGNBYTES)

#endif
