#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

int alphasort(const struct dirent** a, const struct dirent** b) {
	return strcmp((*a)->d_name, (*b)->d_name);
}

int scandir(const char* dirname, struct dirent*** namelist,
	    int (*select)(const struct dirent*),
	    int (*dcompar)(const struct dirent**, const struct dirent**)) {
	DIR*		   dir;
	struct dirent*	   ent;
	struct dirent**	   list = NULL;
	struct dirent**	   tmp;
	size_t		   count = 0;
	size_t		   cap = 0;

	dir = opendir(dirname);
	if(dir == NULL) return -1;

	while((ent = readdir(dir)) != NULL) {
		struct dirent* copy;

		if(select != NULL && !select(ent)) continue;

		if(count == cap) {
			size_t newcap = cap ? cap * 2 : 16;

			tmp = realloc(list, newcap * sizeof(*list));
			if(tmp == NULL) {
				errno = ENOMEM;
				goto fail;
			}
			list = tmp;
			cap = newcap;
		}

		copy = malloc(sizeof(*copy));
		if(copy == NULL) {
			errno = ENOMEM;
			goto fail;
		}
		*copy = *ent;
		list[count++] = copy;
	}

	closedir(dir);

	if(dcompar != NULL)
		qsort(list, count, sizeof(*list), (int (*)(const void*, const void*))dcompar);

	*namelist = list;
	return (int)count;

fail:
	while(count > 0) free(list[--count]);
	free(list);
	closedir(dir);
	return -1;
}
