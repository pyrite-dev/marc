#include <sys/vfs.h>
#include <sys/devfs.h>
#include <sys/cdfs.h>
#include <sys/ext2.h>
#include <sys/dirent.h>
#include <sys/errno.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static int rootfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int rootfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);

static const struct vnode_ops rootfs_ops = {
    rootfs_lookup,
    rootfs_readdir};

static struct vnode* rootfs_root;
static struct vnode* rootfs_dev;
static struct vnode* rootfs_mnt;

static struct mount* mounts = NULL;

struct vnode* vnode_alloc(int type, const struct vnode_ops* ops, struct mount* mount) {
	struct vnode* vnode = malloc(sizeof(*vnode));

	if(vnode == NULL) return NULL;

	memset(vnode, 0, sizeof(*vnode));
	vnode->type  = type;
	vnode->ops   = ops;
	vnode->mount = mount;
	vnode->ref   = 1;

	if(mount != NULL) mount->ref++;

	return vnode;
}

void vnode_get(struct vnode* vnode) {
	vnode->ref++;
	if(vnode->mount != NULL) vnode->mount->ref++;
}

void vnode_put(struct vnode* vnode) {
	if(vnode->mount != NULL) vnode->mount->ref--;
	if(--vnode->ref == 0) free(vnode);
}

static int rootfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	if(dir != rootfs_root) return ENOENT;

	if(strcmp(name, "dev") == 0) {
		vnode_get(rootfs_dev);

		*result = rootfs_dev;
	} else if(strcmp(name, "mnt") == 0) {
		vnode_get(rootfs_mnt);

		*result = rootfs_mnt;
	} else {
		return ENOENT;
	}

	return 0;
}

static int rootfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	const char*  entry;
	unsigned int entry_ino;

	if(dir != rootfs_root) return ENOENT;

	switch(index) {
	case 0:
		entry	  = ".";
		entry_ino = 1;
		break;
	case 1:
		entry	  = "..";
		entry_ino = 1;
		break;
	case 2:
		entry	  = "dev";
		entry_ino = 2;
		break;
	case 3:
		entry	  = "mnt";
		entry_ino = 3;
		break;
	default:
		return ENOENT;
	}

	if(strlen(entry) + 1 > name_size) return ENAMETOOLONG;

	strcpy(name, entry);
	*ino = entry_ino;

	return 0;
}

void vfs_init(void) {
	rootfs_root = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
	rootfs_dev  = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
	rootfs_mnt  = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
}

static struct vnode* vfs_cross_mount(struct vnode* vnode) {
	struct mount* mount;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(mount->point == vnode) {
			vnode_get(mount->root);
			vnode_put(vnode);

			return mount->root;
		}
	}

	return vnode;
}

#define VFS_LOOKUP_MAX_DEPTH 64

int vfs_lookup(const char* path, struct vnode** result) {
	struct vnode* parents[VFS_LOOKUP_MAX_DEPTH];
	struct vnode* current;
	const char*   p;
	int	      depth = 0;
	int	      error;

	if(path[0] != '/') return ENOENT;

	current = rootfs_root;
	vnode_get(current);

	p = path;

	while(*p != '\0') {
		const char*   start;
		size_t	      length;
		char	      name[DIRENT_NAME_MAX];
		struct vnode* next;

		while(*p == '/') p++;
		if(*p == '\0') break;

		start = p;

		while(*p != '\0' && *p != '/') p++;

		length = (size_t)(p - start);

		if(length >= DIRENT_NAME_MAX) {
			error = ENAMETOOLONG;
			goto out;
		}

		memcpy(name, start, length);
		name[length] = '\0';

		current = vfs_cross_mount(current);

		if(current->type != VNODE_DIR) {
			error = ENOTDIR;
			goto out;
		}

		if(strcmp(name, ".") == 0) continue;

		if(strcmp(name, "..") == 0) {
			if(depth > 0) {
				vnode_put(current);
				current = parents[--depth];
			}

			continue;
		}

		if(depth >= VFS_LOOKUP_MAX_DEPTH) {
			error = ENAMETOOLONG;
			goto out;
		}

		error = current->ops->lookup(current, name, &next);
		if(error != 0) goto out;

		parents[depth++] = current;
		current		 = next;
	}

	current = vfs_cross_mount(current);

	while(depth > 0) vnode_put(parents[--depth]);

	*result = current;

	return 0;

out:
	vnode_put(current);

	while(depth > 0) vnode_put(parents[--depth]);

	return error;
}

static struct vfs vfs_list[] = {
    {"devfs", &devfs},
    {"cdfs", &cdfs},
    {"ext2", &ext2}};

int vfs_mount(const char* path, const char* type, dev_t dev) {
	struct vnode* vnode;
	int	      err;
	int	      i;
	struct vfs*   vfs = NULL;
	struct mount* mount;
	struct mount* last_mount;

	if((err = vfs_lookup(path, &vnode)) != 0) return err;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(mount->root == vnode) {
			vnode_put(vnode);
			return EBUSY;
		}
	}

	if(vnode->type != VNODE_DIR) {
		vnode_put(vnode);
		return ENOTDIR;
	}

	for(i = 0; i < sizeof(vfs_list) / sizeof(vfs_list[0]); i++) {
		if(strcmp(vfs_list[i].name, type) == 0) {
			vfs = &vfs_list[i];
			break;
		}
	}

	if(vfs == NULL) {
		vnode_put(vnode);
		return ENODEV;
	}

	if((mount = malloc(sizeof(*mount))) == NULL) {
		vnode_put(vnode);
		return ENOMEM;
	}

	mount->point = vnode;
	mount->next  = NULL;
	mount->vfs   = vfs;
	mount->ref   = 0;

	if((err = vfs->ops->mount(mount, dev)) != 0) {
		free(mount);
		vnode_put(vnode);
		return err;
	}

	if(mounts == NULL) {
		mounts = mount;
	} else {
		for(last_mount = mounts; last_mount->next != NULL; last_mount = last_mount->next);

		last_mount->next = mount;
	}

	return 0;
}

int vfs_umount(const char* path) {
	struct vnode*  vnode;
	struct mount*  mount;
	struct mount** link;
	int	       err;

	if((err = vfs_lookup(path, &vnode)) != 0) return err;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(mount->root == vnode) break;
	}

	if(mount == NULL) {
		vnode_put(vnode);
		return EINVAL;
	}

	vnode_put(vnode);

	if(mount->ref > 1) return EBUSY;

	for(link = &mounts; *link != NULL; link = &(*link)->next) {
		if(*link == mount) {
			*link = mount->next;
			break;
		}
	}

	if(mount->vfs->ops->unmount != NULL) mount->vfs->ops->unmount(mount);

	vnode_put(mount->root);
	vnode_put(mount->point);

	free(mount);

	return 0;
}
