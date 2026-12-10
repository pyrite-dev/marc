#ifndef __STDARG_H__
#define __STDARG_H__

#if defined(__i960__) && defined(__GNUC__) && __GNUC__ == 2 && !defined(__PCC__)
typedef unsigned va_list[2];

#define __va_size(T)   (((sizeof(T) + 3) / 4) * 4)
#define __va_align(T)  (__alignof__(T) >= 4 ? __alignof__(T) : 4)
#define __va_pad(I, T) ((((I) + __va_align(T) - 1) / __va_align(T)) * __va_align(T) + __va_size(T))

#define va_start(AP, LASTARG) \
	__extension__({ __builtin_next_arg (LASTARG); \
   __asm__ ("st\tg14,%0" : "=m" (*(AP))); \
   (AP)[1] = (__builtin_args_info (0) + __builtin_args_info (1)) * 4; })

#define va_arg(AP, T) \
	( \
	    ( \
		((AP)[1] <= 48 && (__va_pad((AP)[1], T) > 48 || __va_size(T) > 16)) \
		    ? ((AP)[1] = 48 + __va_size(T)) \
		    : ((AP)[1] = __va_pad((AP)[1], T))), \
	    *((T*)(void*)((char*)*(AP) + (AP)[1] - __va_size(T))))

#define va_end(AP) ((void)0)

#define va_copy(D, S)	((D)[0] = (S)[0], (D)[1] = (S)[1])
#define __va_copy(D, S) va_copy(D, S)

#else

typedef __builtin_va_list va_list;

#define va_start(v, l) __builtin_va_start(v, l)
#define va_end(v)      __builtin_va_end(v)
#define va_arg(v, l)   __builtin_va_arg(v, l)
#define va_copy(d, s)  __builtin_va_copy(d, s)

#endif

#endif
