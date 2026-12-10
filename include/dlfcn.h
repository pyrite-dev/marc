#ifndef __DLFCN_H__
#define __DLFCN_H__

#include <sys/cdefs.h>

#define RTLD_LAZY   0x0001
#define RTLD_NOW    0x0002
#define RTLD_LOCAL  0x0000
#define RTLD_GLOBAL 0x0100

#define RTLD_DEFAULT ((void*)0)
#define RTLD_NEXT    ((void*)-1)

struct ldso_ops {
	void* (*dlopen)(const char* file, int mode);
	void* (*dlsym)(void* handle, const char* name);
	int (*dlclose)(void* handle);
	char* (*dlerror)(void);
};

__BEGIN_EXTERN_C__

extern struct ldso_ops __ldso_ops;

void* dlopen(const char* file, int mode);
void* dlsym(void* handle, const char* name);
int   dlclose(void* handle);
char* dlerror(void);

__END_EXTERN_C__

#endif
