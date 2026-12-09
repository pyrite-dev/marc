#include <stdio.h>

int putw(int w, FILE* fp) {
	return (fwrite(&w, sizeof(w), 1, fp) == 1 ? w : EOF);
}
