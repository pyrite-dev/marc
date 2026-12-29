#include <sys/devfs.h>
#include <sys/device.h>
#include <sys/file.h>
#include <sys/bdev.h>
#include <sys/cdev.h>
#include <sys/errno.h>
#include <sys/proc.h>
#include <sys/vfs.h>

#include <stddef.h>
#include <string.h>

/* mount point for ptyfs; ino 3 is how vfs finds the mount again */
#define DEVFS_PTS_DEV ((dev_t) - 2)

static int devfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int devfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int devfs_getattr(struct vnode* vnode, struct stat* stat);

static const struct vnode_ops devfs_ops = {
    devfs_lookup,
    devfs_readdir,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    devfs_getattr,
    NULL,
    NULL,
    NULL,
    NULL};

static int devfs_getattr(struct vnode* vnode, struct stat* stat) {
	memset(stat, 0, sizeof(*stat));

	stat->st_nlink = 1;

	if(vnode->type == VNODE_DIR) {
		stat->st_ino  = vnode->data.dev == DEVFS_PTS_DEV ? 3 : 2;
		stat->st_mode = S_IFDIR | 0755;
	} else {
		stat->st_ino  = vnode->data.dev;
		stat->st_rdev = vnode->data.dev;
		stat->st_mode = (vnode->type == VNODE_BLK ? S_IFBLK : S_IFCHR) | 0666;
	}

	return 0;
}

static int devfs_mount(struct mount* mount, dev_t dev) {
	struct vnode* vnode = vnode_alloc(VNODE_DIR, &devfs_ops, mount);

	if(vnode == NULL) return ENOMEM;

	mount->root = vnode;

	return 0;
}

struct vfs_ops devfs = {
    devfs_mount,
    NULL,
    NULL};

static int devfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	struct vnode* vnode;
	dev_t	      dev;
	enum vtype    type;

	if(dir->type != VNODE_DIR || dir->ops != &devfs_ops) return ENOENT;
	if(dir->data.dev == DEVFS_PTS_DEV) return ENOENT;

	if(strcmp(name, "pts") == 0) {
		vnode = vnode_alloc(VNODE_DIR, &devfs_ops, dir->mount);
		if(vnode == NULL) return ENOMEM;

		vnode->data.dev = DEVFS_PTS_DEV;

		*result = vnode;

		return 0;
	} else if(strcmp(name, "tty") == 0) {
		proc_t* proc;

		file_ensure_std();

		proc = proc_current();

		if(proc == NULL || proc->ctty == DEVICE_ERROR) return ENXIO;

		dev  = proc->ctty;
		type = VNODE_CHR;
	} else if(cdev_find_device(name, &dev) == 0) {
		type = VNODE_CHR;
	} else if(bdev_find_device(name, &dev) == 0) {
		type = VNODE_BLK;
	} else {
		return ENOENT;
	}

	vnode = vnode_alloc(type, &devfs_ops, dir->mount);
	if(vnode == NULL) return ENOMEM;

	vnode->data.dev = dev;
	vnode->rdev	= dev;

	*result = vnode;

	return 0;
}

static int devfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	unsigned int count;
	dev_t	     dev;
	int	     error;

	if(dir->type != VNODE_DIR || dir->ops != &devfs_ops) return ENOENT;

	if(dir->data.dev == DEVFS_PTS_DEV) {
		switch(index) {
		case 0:
			strcpy(name, ".");
			*ino = 3;
			return 0;
		case 1:
			strcpy(name, "..");
			*ino = 2;
			return 0;
		default:
			return ENOENT;
		}
	}

	switch(index) {
	case 0:
		strcpy(name, ".");
		*ino = 2;
		return 0;
	case 1:
		strcpy(name, "..");
		*ino = 1;
		return 0;
	case 2:
		strcpy(name, "tty");
		*ino = 2;
		return 0;
	case 3:
		strcpy(name, "pts");
		*ino = 3;
		return 0;
	default:
		break;
	}

	index -= 4;

	count = cdev_device_count();

	if(index < count) {
		error = cdev_device_at(index, &dev, name, name_size);
	} else {
		error = bdev_device_at(index - count, &dev, name, name_size);
	}

	if(error != 0) return ENOENT;

	*ino = dev;

	return 0;
}
