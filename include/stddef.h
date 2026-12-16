#ifndef __STDDEF_H__
#define __STDDEF_H__

typedef unsigned long size_t;
typedef long	      ptrdiff_t;

#ifndef __RUNE_T_DEFINED
#define __RUNE_T_DEFINED
typedef int rune_t;
#endif

#ifndef __cplusplus
#ifndef __WCHAR_T_DEFINED
#define __WCHAR_T_DEFINED
typedef int wchar_t;
#endif
#endif

#ifdef __cplusplus
#define NULL __null
#else
#define NULL ((void*)0)
#endif

#define offsetof(type, member) ((size_t)&((type*)0)->member)

#endif
