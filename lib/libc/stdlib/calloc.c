#include <stdlib.h>
#include <string.h>

void* calloc(size_t nmemb, size_t size) {
	size_t total = nmemb * size;
	void*  p;

	if(size != 0 && total / size != nmemb) return NULL;

	p = malloc(total);
	if(p != NULL) memset(p, 0, total);

	return p;
}
