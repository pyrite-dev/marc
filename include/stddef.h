#ifndef __STDDEF_H__
#define __STDDEF_H__

typedef unsigned long size_t;
typedef long	      ptrdiff_t;

#define NULL ((void*)0)

#define offsetof(type, member) ((size_t)&((type*)0)->member)

#endif
