#ifndef __STDDEF_H__
#define __STDDEF_H__

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef unsigned long size_t;
#endif
typedef long ptrdiff_t;

#ifndef __RUNE_T_DEFINED
#define __RUNE_T_DEFINED
typedef int rune_t;
#endif

#ifndef __cplusplus
#ifndef __WCHAR_T_DEFINED
#define __WCHAR_T_DEFINED
#ifdef __WCHAR_TYPE__
typedef __WCHAR_TYPE__ wchar_t;
#else
typedef int wchar_t;
#endif
#endif
#endif

#ifndef NULL
#ifdef __cplusplus
#define NULL __null
#else
#define NULL ((void*)0)
#endif
#endif

#define offsetof(type, member) ((size_t)&((type*)0)->member)

#endif
