/*
 * Machine dependent definitions
 *
 * added alpha			(wm 24.Mar.95)
 *
 */

#ifndef _MACHDEP_
#define _MACHDEP_

#if defined(_LP64)
#define POINTER_IS_64BIT	1
#define POINTERSIZE     	8 /* byte */
#else
#define POINTERSIZE     	4 /* byte */
#endif /* __alpha && __osf__ */

#define PRINTF_HAS_PFORMAT	1 /* printf family supports the %p format */

#endif /* _MACHDEP_ */
