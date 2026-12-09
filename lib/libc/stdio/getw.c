#include <stdio.h>

int getw(FILE* fp) {
	int x;

	return (fread(&x, sizeof(x), 1, fp) == 1 ? x : EOF);
}
