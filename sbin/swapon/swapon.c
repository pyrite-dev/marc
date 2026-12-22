#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void usage(void) {
	fprintf(stderr, "usage: swapon path ...\n       swapon -d path ...\n");
	exit(1);
}

int main(int argc, char** argv) {
	int off = 0;
	int ch;
	int i;
	int rval = 0;

	while((ch = getopt(argc, argv, "d")) != -1) {
		switch(ch) {
		case 'd':
			off = 1;
			break;
		default:
			usage();
		}
	}
	argc -= optind;
	argv += optind;
	if(argc == 0) usage();

	for(i = 0; i < argc; i++) {
		if(off) {
			if(swapoff(argv[i]) != 0) {
				warn("swapoff %s", argv[i]);
				rval = 1;
			}
		} else if(swapon(argv[i]) != 0) {
			warn("swapon %s", argv[i]);
			rval = 1;
		}
	}
	return rval;
}
