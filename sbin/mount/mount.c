#include <fstab.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int verbose;

static int is_pseudo(const char* type) {
	return strcmp(type, "tmpfs") == 0 || strcmp(type, "devfs") == 0 || strcmp(type, "ptyfs") == 0;
}

static int mount_one(const char* dir, const char* type, const char* spec) {
	const char* source = is_pseudo(type) ? NULL : spec;

	if(mount(dir, type, source) < 0) {
		fprintf(stderr, "mount: %s on %s: %s\n", spec, dir, strerror(errno));
		return -1;
	}

	if(verbose) printf("%s on %s type %s\n", spec, dir, type);

	return 0;
}

static int mount_all(void) {
	struct fstab* fs;
	int	      error = 0;

	setfsent();

	while((fs = getfsent()) != NULL) {
		if(fs->fs_type == NULL) continue;
		if(strcmp(fs->fs_type, FSTAB_SW) == 0) continue;
		if(strcmp(fs->fs_type, FSTAB_XX) == 0) continue;
		if(strstr(fs->fs_mntops, "noauto") != NULL) continue;

		if(mount_one(fs->fs_file, fs->fs_vfstype, fs->fs_spec) != 0) {
			if(errno == EBUSY) continue;
			error = 1;
		}
	}

	endfsent();

	return error;
}

static void list_fstab(void) {
	struct fstab* fs;

	setfsent();

	while((fs = getfsent()) != NULL) printf("%s on %s type %s (%s)\n", fs->fs_spec, fs->fs_file, fs->fs_vfstype, fs->fs_mntops);

	endfsent();
}

int main(int argc, char** argv) {
	const char* type = NULL;
	const char* spec = NULL;
	const char* dir  = NULL;
	int	    all	 = 0;
	int	    c;

	while((c = getopt(argc, argv, "at:v")) != -1) {
		switch(c) {
		case 'a':
			all = 1;
			break;
		case 't':
			type = optarg;
			break;
		case 'v':
			verbose = 1;
			break;
		default:
			fprintf(stderr, "usage: mount [-av] [-t type] [device] [dir]\n");
			return 1;
		}
	}

	if(argc - optind >= 1) spec = argv[optind];
	if(argc - optind >= 2) dir = argv[optind + 1];

	if(all) return mount_all() ? 1 : 0;

	if(spec == NULL) {
		list_fstab();
		return 0;
	}

	if(dir == NULL) {
		struct fstab* fs = getfsfile(spec);

		if(fs == NULL) fs = getfsspec(spec);
		if(fs == NULL) {
			fprintf(stderr, "mount: %s: not found in fstab\n", spec);
			return 1;
		}

		return mount_one(fs->fs_file, fs->fs_vfstype, fs->fs_spec) ? 1 : 0;
	}

	if(type == NULL) {
		struct fstab* fs = getfsfile(dir);

		if(fs != NULL) type = fs->fs_vfstype;
	}

	if(type == NULL) {
		fprintf(stderr, "mount: %s: no filesystem type\n", dir);
		return 1;
	}

	return mount_one(dir, type, spec) ? 1 : 0;
}
