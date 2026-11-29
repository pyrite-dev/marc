#include <sys/cdfs.h>
#include <sys/bdev.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/vfs.h>
#include <sys/fcntl.h>

#include <stddef.h>
#include <string.h>
#include <stdlib.h>

struct cdfs_data {
	dev_t	       dev;
	struct bdevsw* sw;
};

static int cdfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int cdfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);

static const struct vnode_ops cdfs_ops = {
    cdfs_lookup,
    cdfs_readdir};

static int cdfs_mount(struct mount* mount, dev_t dev) {
	struct vnode*	  vnode = vnode_alloc(VNODE_DIR, &cdfs_ops, mount);
	struct cdfs_data* data;
	int		  st;

	if(vnode == NULL) return ENOMEM;

	mount->root = vnode;
	mount->data = data = malloc(sizeof(*data));

	data->dev = dev;
	if((data->sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) {
		free(data);
		vnode_put(vnode);

		return ENODEV;
	}

	if(data->sw->open != NULL && (st = data->sw->open(dev, O_RDONLY, 0)) != 0) {
		free(data);
		vnode_put(vnode);

		return st;
	}

	return 0;
}

static int cdfs_unmount(struct mount* mount) {
	struct cdfs_data* data = mount->data;
	int		  st;

	if(data->sw->close != NULL && (st = data->sw->close(data->dev, O_RDONLY, 0)) != 0) {
		return st;
	}

	free(mount);

	return 0;
}

struct vfs_ops cdfs = {
    cdfs_mount,
    cdfs_unmount};

static int cdfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	if(dir->type != VNODE_DIR || dir->ops != &cdfs_ops) return ENOENT;

	return ENOENT;
}

static int cdfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	if(dir->type != VNODE_DIR || dir->ops != &cdfs_ops) return ENOENT;

	switch(index) {
	case 0:
		strcpy(name, ".");
		*ino = 2;
		return 0;
	case 1:
		strcpy(name, "..");
		*ino = 1;
		return 0;
	default:
		break;
	}

	index -= 2;

	return ENOENT;
}
