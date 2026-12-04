#include <stdio.h>
#include <string.h>

int main(int argc, char** argv) {
	int i;
	int nl = 1;

	for(i = 1; i < argc; i++) {
		if(strcmp(argv[i], "-n") == 0) {
			nl = 0;
		} else {
			printf("%s", argv[i]);
			if(i < (argc - 1)) printf(" ");
		}
	}

	if(nl) printf("\n");

	return 0;
}
