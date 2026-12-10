#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static char dl_error_buf[128];
static int  dl_error_set;

static void dl_set_error(const char* what, int error) {
	snprintf(dl_error_buf, sizeof(dl_error_buf), "%s: %s", what, strerror(error));
	dl_error_set = 1;
}

struct ldso_ops __ldso_ops;

void* dlopen(const char* file, int mode) {
	if(__ldso_ops.dlopen == NULL) {
		dl_set_error("dlopen", ENOSYS);
		errno = ENOSYS;
		return NULL;
	}

	return __ldso_ops.dlopen(file, mode);
}

void* dlsym(void* handle, const char* name) {
	if(__ldso_ops.dlsym == NULL) {
		dl_set_error("dlsym", ENOSYS);
		errno = ENOSYS;
		return NULL;
	}

	return __ldso_ops.dlsym(handle, name);
}

int dlclose(void* handle) {
	if(__ldso_ops.dlclose == NULL) {
		dl_set_error("dlclose", ENOSYS);
		errno = ENOSYS;
		return -1;
	}

	return __ldso_ops.dlclose(handle);
}

char* dlerror(void) {
	if(__ldso_ops.dlerror != NULL) {
		char* error = __ldso_ops.dlerror();

		if(error != NULL) return error;
	}

	if(!dl_error_set) return NULL;

	dl_error_set = 0;

	return dl_error_buf;
}
