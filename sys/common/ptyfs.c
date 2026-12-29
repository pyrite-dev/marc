#include <sys/ptyfs.h>
#include <sys/pty.h>
#include <sys/major.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/vfs.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int ptyfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int ptyfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int ptyfs_getattr(struct vnode* vnode, struct stat* stat);
static int ptyfs_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which);

static const struct vnode_ops ptyfs_ops = {
    ptyfs_lookup,
    ptyfs_readdir,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    ptyfs_getattr,
    ptyfs_setattr,
    NULL,
    NULL,
    NULL,
    NULL};

static int ptyfs_mount(struct mount* mount, dev_t dev) {
	struct vnode* vnode = vnode_alloc(VNODE_DIR, &ptyfs_ops, mount);

	if(vnode == NULL) return ENOMEM;

	mount->root = vnode;

	return 0;
}

struct vfs_ops ptyfs = {
    ptyfs_mount,
    NULL,
    NULL};

static int ptyfs_parse_minor(const char* name, int* minor) {
	int value = 0;
	int i;

	if(name[0] == '\0') return -1;
	if(name[0] == '0' && name[1] != '\0') return -1;

	for(i = 0; name[i] != '\0'; i++) {
		if(name[i] < '0' || name[i] > '9') return -1;
		value = value * 10 + (name[i] - '0');
		if(value > 0xffff) return -1;
	}

	*minor = value;

	return 0;
}

static int ptyfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	struct vnode* vnode;
	dev_t	      dev;
	int	      minor;

	if(dir->type != VNODE_DIR || dir->ops != &ptyfs_ops) return ENOENT;

	if(strcmp(name, "ptmx") == 0) {
		dev = DEVICE_MAKE(CDEV_MAJOR_PTY, PTY_MINOR_PTMX);
	} else if(ptyfs_parse_minor(name, &minor) == 0 && pty_slave_allocated(minor)) {
		dev = DEVICE_MAKE(CDEV_MAJOR_PTYSLAVE, minor);
	} else {
		return ENOENT;
	}

	vnode = vnode_alloc(VNODE_CHR, &ptyfs_ops, dir->mount);
	if(vnode == NULL) return ENOMEM;

	vnode->data.dev = dev;
	vnode->rdev	= dev;

	*result = vnode;

	return 0;
}

static int ptyfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	int minor;

	if(dir->type != VNODE_DIR || dir->ops != &ptyfs_ops) return ENOENT;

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
		strcpy(name, "ptmx");
		*ino = 3;
		return 0;
	default:
		break;
	}

	if(pty_allocated_minor((unsigned int)(index - 3), &minor) != 0) return ENOENT;

	snprintf(name, name_size, "%d", minor);
	*ino = (unsigned int)(minor + 4);

	return 0;
}

static int ptyfs_getattr(struct vnode* vnode, struct stat* stat) {
	int error;

	memset(stat, 0, sizeof(*stat));

	stat->st_nlink = 1;

	if(vnode->type == VNODE_DIR) {
		stat->st_ino  = 2;
		stat->st_mode = S_IFDIR | 0755;
		return 0;
	}

	stat->st_rdev = vnode->data.dev;

	if(DEVICE_MINOR(vnode->data.dev) == PTY_MINOR_PTMX) {
		stat->st_ino  = 3;
		stat->st_mode = S_IFCHR | 0666;
		return 0;
	}

	stat->st_ino = DEVICE_MINOR(vnode->data.dev) + 4;

	error = pty_slave_info((int)DEVICE_MINOR(vnode->data.dev), &stat->st_uid, &stat->st_gid, &stat->st_mode);
	if(error != 0) return error;

	stat->st_mode |= S_IFCHR;

	return 0;
}

static int ptyfs_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which) {
	int minor;
	int error;

	if(vnode->type != VNODE_CHR || DEVICE_MINOR(vnode->data.dev) == PTY_MINOR_PTMX) return EROFS;

	minor = (int)DEVICE_MINOR(vnode->data.dev);

	if(which & VNODE_SATTR_MODE) {
		error = pty_slave_chmod(minor, mode);
		if(error != 0) return error;
	}

	if(which & (VNODE_SATTR_UID | VNODE_SATTR_GID)) {
		error = pty_slave_chown(minor, (which & VNODE_SATTR_UID) ? uid : (uid_t)-1, (which & VNODE_SATTR_GID) ? gid : (gid_t)-1);
		if(error != 0) return error;
	}

	return 0;
}
