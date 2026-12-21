#ifndef __DIRENT_H__
#define __DIRENT_H__

#include <sys/cdefs.h>
#include <sys/dirent.h>

typedef struct __dir DIR;

__BEGIN_EXTERN_C__

DIR*	       opendir(const char* path);
DIR*	       fdopendir(int fd);
struct dirent* readdir(DIR* dir);
void	       rewinddir(DIR* dir);
int	       closedir(DIR* dir);
int	       dirfd(DIR* dir);
int	       scandir(const char* dirname, struct dirent*** namelist,
		       int (*select)(const struct dirent*),
		       int (*dcompar)(const struct dirent**, const struct dirent**));
int	       alphasort(const struct dirent**, const struct dirent**);

__END_EXTERN_C__

#endif
