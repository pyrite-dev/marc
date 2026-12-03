#include <stdlib.h>
#include <string.h>

#define QS_INSERT_MAX 8

static void qs_swap(char* a, char* b, size_t size) {
	if(a == b) return;

	while(size-- > 0) {
		char t = *a;
		*a++   = *b;
		*b++   = t;
	}
}

static void qs_insert(char* base, size_t nmemb, size_t size, int (*compar)(const void*, const void*)) {
	size_t i;
	size_t j;

	for(i = 1; i < nmemb; i++) {
		for(j = i; j > 0 && compar(base + (j - 1) * size, base + j * size) > 0; j--) {
			qs_swap(base + (j - 1) * size, base + j * size, size);
		}
	}
}

static void qs_rec(char* base, size_t nmemb, size_t size, int (*compar)(const void*, const void*)) {
	while(nmemb > QS_INSERT_MAX) {
		char*  mid;
		char*  hi;
		char*  lo;
		char*  i;
		char*  j;
		size_t left;
		size_t right;

		lo  = base;
		mid = base + (nmemb / 2) * size;
		hi  = base + (nmemb - 1) * size;

		if(compar(mid, lo) < 0) qs_swap(mid, lo, size);
		if(compar(hi, mid) < 0) qs_swap(hi, mid, size);
		if(compar(mid, lo) < 0) qs_swap(mid, lo, size);

		qs_swap(mid, hi - size, size);

		i = lo;
		j = hi - size;
		for(;;) {
			do i += size;
			while(compar(i, hi - size) < 0);
			do j -= size;
			while(compar(hi - size, j) < 0);
			if(j < i) break;
			qs_swap(i, j, size);
		}
		qs_swap(i, hi - size, size);

		left  = (size_t)(i - lo) / size;
		right = nmemb - left - 1;

		if(left < right) {
			qs_rec(lo, left, size, compar);
			base  = i + size;
			nmemb = right;
		} else {
			qs_rec(i + size, right, size, compar);
			nmemb = left;
		}
	}

	qs_insert(base, nmemb, size, compar);
}

void qsort(void* base, size_t nmemb, size_t size, int (*compar)(const void*, const void*)) {
	if(nmemb < 2 || size == 0) return;

	qs_rec((char*)base, nmemb, size, compar);
}
