#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

__attribute__((destructor)) static void dltest_fini(void) {
	printf("dltest: fini\n");
}

int main(void) {
	void* handle;
	int (*func)(int);
	int*  value;
	int   result;
	pid_t pid;
	int   status;

	handle = dlopen("/lib/libtest.so", RTLD_NOW);
	if(handle == NULL) {
		printf("dltest: dlopen failed: %s\n", dlerror());
		return 1;
	}

	func = (int (*)(int))dlsym(handle, "test_func");
	if(func == NULL) {
		printf("dltest: dlsym test_func failed: %s\n", dlerror());
		dlclose(handle);
		return 1;
	}

	value = (int*)dlsym(handle, "test_val");
	if(value != NULL) printf("dltest: test_val=%d\n", *value);

	result = func(10);
	printf("dltest: test_func(10)=%d\n", result);

	pid = fork();
	if(pid == 0) {
		result = func(10);
		printf("dltest: child test_func(10)=%d\n", result);
		_exit(result == 52 ? 0 : 1);
	}
	if(pid < 0) {
		printf("dltest: fork failed: %s\n", strerror(errno));
		dlclose(handle);
		return 1;
	}
	if(waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		printf("dltest: child failed\n");
		dlclose(handle);
		return 1;
	}

	if(dlclose(handle) != 0) {
		printf("dltest: dlclose failed: %s\n", dlerror());
		return 1;
	}

	return result == 52 ? 0 : 1;
}
