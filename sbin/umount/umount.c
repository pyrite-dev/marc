#include <fstab.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int umount_one(const char* path) {
	if(umount(path) < 0) {
		fprintf(stderr, "umount: %s: %s\n", path, strerror(errno));
		return 1;
	}

	return 0;
}

static int umount_all(void) {
	struct fstab* fs;
	int	      error = 0;

	setfsent();

	while((fs = getfsent()) != NULL) {
		if(fs->fs_type == NULL) continue;
		if(strcmp(fs->fs_type, FSTAB_SW) == 0) continue;
		if(strcmp(fs->fs_type, FSTAB_XX) == 0) continue;
		if(strstr(fs->fs_mntops, "noauto") != NULL) continue;
		if(strcmp(fs->fs_file, "/") == 0) continue;

		if(umount_one(fs->fs_file) != 0 && errno != EINVAL) error = 1;
	}

	endfsent();

	return error;
}

int main(int argc, char** argv) {
	int c;
	int all = 0;

	while((c = getopt(argc, argv, "a")) != -1) {
		switch(c) {
		case 'a':
			all = 1;
			break;
		default:
			fprintf(stderr, "usage: umount [-a] [dir | device]\n");
			return 1;
		}
	}

	if(all) return umount_all();

	if(optind >= argc) {
		fprintf(stderr, "usage: umount [-a] [dir | device]\n");
		return 1;
	}

	{
		const char*   path = argv[optind];
		struct fstab* fs   = getfsfile(path);

		if(fs == NULL) fs = getfsspec(path);
		if(fs != NULL) path = fs->fs_file;

		return umount_one(path);
	}
}
