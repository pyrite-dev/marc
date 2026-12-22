#include <fstab.h>

#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void usage(void) {
	fprintf(stderr, "usage: swapon [-a] path ...\n       swapon -d path ...\n");
	exit(1);
}

static int swap_all(void) {
	struct fstab* fs;
	int	      rval = 0;

	setfsent();

	while((fs = getfsent()) != NULL) {
		if(fs->fs_type == NULL) continue;
		if(strcmp(fs->fs_type, FSTAB_SW) != 0) continue;
		if(strstr(fs->fs_mntops, "noauto") != NULL) continue;

		if(swapon(fs->fs_spec) != 0) {
			warn("swapon %s", fs->fs_spec);
			rval = 1;
		}
	}

	endfsent();

	return rval;
}

int main(int argc, char** argv) {
	int all = 0;
	int off = 0;
	int ch;
	int i;
	int rval = 0;

	while((ch = getopt(argc, argv, "ad")) != -1) {
		switch(ch) {
		case 'a':
			all = 1;
			break;
		case 'd':
			off = 1;
			break;
		default:
			usage();
		}
	}
	argc -= optind;
	argv += optind;

	if(all && !off) return swap_all();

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
