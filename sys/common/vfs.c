#include <sys/vfs.h>
#include <sys/bdev.h>
#include <stdio.h>
#include <sys/devfs.h>
#include <sys/cdfs.h>
#include <sys/ext2.h>
#include <sys/tmpfs.h>
#include <sys/ptyfs.h>
#include <sys/dirent.h>
#include <sys/errno.h>
#include <sys/proc.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static int rootfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int rootfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int rootfs_getattr(struct vnode* vnode, struct stat* stat);

static const struct vnode_ops rootfs_ops = {
    rootfs_lookup,
    rootfs_readdir,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    rootfs_getattr,
    NULL,
    NULL,
    NULL,
    NULL};

static struct vnode* rootfs_root;
static struct vnode* rootfs_dev;
static struct vnode* rootfs_mnt;

static struct mount* mounts	   = NULL;
static int	     next_mount_id = 1;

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
	if(--vnode->ref == 0) {
		if(vnode->ops != NULL && vnode->ops->release != NULL) vnode->ops->release(vnode);
		free(vnode);
	}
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

static int rootfs_getattr(struct vnode* vnode, struct stat* stat) {
	memset(stat, 0, sizeof(*stat));

	stat->st_mode  = S_IFDIR | 0755;
	stat->st_nlink = 1;

	if(vnode == rootfs_root) stat->st_ino = 1;
	else if(vnode == rootfs_dev)
		stat->st_ino = 2;
	else if(vnode == rootfs_mnt)
		stat->st_ino = 3;

	return 0;
}

void vfs_init(void) {
	rootfs_root = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
	rootfs_dev  = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
	rootfs_mnt  = vnode_alloc(VNODE_DIR, &rootfs_ops, NULL);
}

static struct vnode* vfs_cross_mount(struct vnode* vnode) {
	struct mount* mount;
	struct stat   stat;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(mount->point == vnode) {
			vnode_get(mount->root);
			vnode_put(vnode);

			return mount->root;
		}
	}

	if(vnode->mount == NULL || vnode->type != VNODE_DIR) return vnode;
	if(vnode->ops->getattr == NULL) return vnode;
	if(vnode->ops->getattr(vnode, &stat) != 0) return vnode;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(mount->point_ino == (ino_t)-1) continue;
		if(mount->point->mount != vnode->mount) continue;
		if(mount->point_ino != stat.st_ino) continue;

		vnode_get(mount->root);
		vnode_put(vnode);

		return mount->root;
	}

	return vnode;
}

#define VFS_LOOKUP_MAX_DEPTH 64

static const char* vfs_jail(void) {
	proc_t* proc = proc_current();

	if(proc == NULL || proc->root[0] == '\0') return "/";

	return proc->root;
}

static int vfs_jail_depth(void) {
	const char* root  = vfs_jail();
	int	    depth = 0;

	if(strcmp(root, "/") == 0) return 0;

	while(*root != '\0') {
		if(*root == '/') depth++;
		root++;
	}

	return depth;
}

static int vfs_resolve_path(const char* path, char* resolved, size_t resolved_size) {
	proc_t*	    proc;
	const char* root;

	if(path[0] == '/') {
		root = vfs_jail();

		if(strcmp(root, "/") == 0) {
			if(strlen(path) >= resolved_size) return ENAMETOOLONG;
			strcpy(resolved, path);
			return 0;
		}

		if(path[1] == '\0') {
			if(strlen(root) >= resolved_size) return ENAMETOOLONG;
			strcpy(resolved, root);
			return 0;
		}

		if(strlen(root) + strlen(path) >= resolved_size) return ENAMETOOLONG;
		strcpy(resolved, root);
		strcat(resolved, path);
		return 0;
	}

	proc = proc_current();
	if(proc == NULL) return ENOENT;

	if(strlen(proc->cwd) + 1 + strlen(path) >= resolved_size) return ENAMETOOLONG;

	strcpy(resolved, proc->cwd);
	if(strcmp(resolved, "/") != 0) strcat(resolved, "/");
	strcat(resolved, path);

	return 0;
}

int vfs_lookup(const char* path, struct vnode** result) {
	return vfs_lookup_flags(path, result, 0);
}

int vfs_lookup_flags(const char* path, struct vnode** result, int flags) {
	char resolved[256];
	int  error;

	error = vfs_resolve_path(path, resolved, sizeof(resolved));
	if(error != 0) return error;

	return vfs_lookup_abs_flags(resolved, result, flags);
}

#define VFS_MAX_SYMLINKS 32

int vfs_lookup_abs(const char* path, struct vnode** result) {
	return vfs_lookup_abs_flags(path, result, 0);
}

int vfs_lookup_abs_flags(const char* path, struct vnode** result, int flags) {
	char work[512];
	char prefix[512];
	int  links = 0;
	int  want_dir;

	if(strlen(path) >= sizeof(work)) return ENAMETOOLONG;
	strcpy(work, path);

	want_dir = strlen(work) > 1 && work[strlen(work) - 1] == '/';

	for(;;) {
		struct vnode* parents[VFS_LOOKUP_MAX_DEPTH];
		struct vnode* current;
		const char*   p;
		int	      depth = 0;
		int	      jail_depth;
		int	      error   = 0;
		int	      restart = 0;

		jail_depth = vfs_jail_depth();
		prefix[0]  = '\0';

		current = rootfs_root;
		vnode_get(current);

		p = work;

		while(*p != '\0') {
			const char*   start;
			size_t	      length;
			char	      name[DIRENT_NAME_MAX];
			struct vnode* next;
			const char*   rest;
			int	      final;

			while(*p == '/') p++;
			if(*p == '\0') break;

			start = p;

			while(*p != '\0' && *p != '/') p++;

			length = (size_t)(p - start);
			rest   = p;

			while(*rest == '/') rest++;
			final = *rest == '\0';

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
				if(depth > jail_depth) {
					char* slash;

					vnode_put(current);
					current = parents[--depth];

					slash = strrchr(prefix, '/');
					if(slash != NULL) *slash = '\0';
				}

				continue;
			}

			if(depth >= VFS_LOOKUP_MAX_DEPTH) {
				error = ENAMETOOLONG;
				goto out;
			}

			error = current->ops->lookup(current, name, &next);
			if(error != 0) goto out;

			if(next->type == VNODE_LNK && (!final || !(flags & VFS_NOFOLLOW))) {
				char   target[256];
				char   joined[512];
				size_t tlen = 0;

				if(++links > VFS_MAX_SYMLINKS) {
					vnode_put(next);
					error = ELOOP;
					goto out;
				}

				if(next->ops == NULL || next->ops->readlink == NULL) {
					vnode_put(next);
					error = EINVAL;
					goto out;
				}

				error = next->ops->readlink(next, target, sizeof(target) - 1, &tlen);
				vnode_put(next);
				if(error != 0) goto out;

				if(tlen >= sizeof(target)) {
					error = ENAMETOOLONG;
					goto out;
				}
				target[tlen] = '\0';

				if(target[0] == '/') {
					const char* root = vfs_jail();

					if(strcmp(root, "/") == 0) {
						if(strlen(target) + strlen(p) >= sizeof(joined)) {
							error = ENAMETOOLONG;
							goto out;
						}
						strcpy(joined, target);
					} else {
						if(strlen(root) + strlen(target) + strlen(p) >= sizeof(joined)) {
							error = ENAMETOOLONG;
							goto out;
						}
						strcpy(joined, root);
						strcat(joined, target);
					}
				} else {
					if(strlen(prefix) + 1 + strlen(target) + strlen(p) >= sizeof(joined)) {
						error = ENAMETOOLONG;
						goto out;
					}
					strcpy(joined, prefix);
					strcat(joined, "/");
					strcat(joined, target);
				}

				strcat(joined, p);
				strcpy(work, joined);
				restart = 1;
				break;
			}

			parents[depth++] = current;
			current		 = next;

			if(strlen(prefix) + 1 + strlen(name) < sizeof(prefix)) {
				strcat(prefix, "/");
				strcat(prefix, name);
			}
		}

		if(!restart) {
			current = vfs_cross_mount(current);

			if(want_dir && current->type != VNODE_DIR) error = ENOTDIR;

			while(depth > 0) vnode_put(parents[--depth]);

			if(error != 0) {
				vnode_put(current);
				return error;
			}

			*result = current;

			return 0;
		}

	out:
		vnode_put(current);

		while(depth > 0) vnode_put(parents[--depth]);

		if(!restart) return error;
	}
}

int vfs_lookup_parent(const char* path, struct vnode** parent, char* name, size_t name_size) {
	char	    dirbuf[256];
	char	    resolved[256];
	const char* slash;
	size_t	    dirlen;
	size_t	    namelen;
	int	    error;

	error = vfs_resolve_path(path, resolved, sizeof(resolved));
	if(error != 0) return error;

	path = resolved;

	slash = strrchr(path, '/');
	if(slash == NULL) return ENOENT;

	dirlen	= (size_t)(slash - path);
	namelen = strlen(slash + 1);

	if(namelen == 0) return EINVAL;
	if(namelen >= name_size || namelen >= DIRENT_NAME_MAX) return ENAMETOOLONG;
	if(dirlen >= sizeof(dirbuf)) return ENAMETOOLONG;

	if(dirlen == 0) {
		dirbuf[0] = '/';
		dirbuf[1] = '\0';
	} else {
		memcpy(dirbuf, path, dirlen);
		dirbuf[dirlen] = '\0';
	}

	memcpy(name, slash + 1, namelen + 1);

	error = vfs_lookup_abs(dirbuf, parent);
	if(error != 0) return error;

	if((*parent)->type != VNODE_DIR) {
		vnode_put(*parent);
		return ENOTDIR;
	}

	return 0;
}

static struct vfs vfs_list[] = {
    {"devfs", &devfs},
    {"tmpfs", &tmpfs},
    {"ptyfs", &ptyfs},
    {"cdfs", &cdfs},
    {"ext2", &ext2}};

int vfs_mount(const char* path, const char* type, dev_t dev, const char* from, const char* mnton) {
	struct vnode* vnode;
	int	      err;
	int	      i;
	struct vfs*   vfs = NULL;
	struct mount* mount;
	struct mount* last_mount;
	struct stat   stat;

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

	mount->point	 = vnode;
	mount->point_ino = (ino_t)-1;
	mount->next	 = NULL;
	mount->vfs	 = vfs;
	mount->ref	 = 0;
	mount->dev	 = dev;
	mount->id	 = next_mount_id++;
	mount->mnton	 = strdup(mnton != NULL ? mnton : path);
	mount->mntfrom	 = from != NULL ? strdup(from) : NULL;

	if(mount->mnton == NULL || (from != NULL && mount->mntfrom == NULL)) {
		free(mount->mnton);
		free(mount->mntfrom);
		free(mount);
		vnode_put(vnode);
		return ENOMEM;
	}

	if((err = vfs->ops->mount(mount, dev)) != 0) {
		free(mount->mnton);
		free(mount->mntfrom);
		free(mount);
		vnode_put(vnode);
		return err;
	}

	if(vnode->mount != NULL && vnode->ops->getattr != NULL) {
		if(vnode->ops->getattr(vnode, &stat) == 0) mount->point_ino = stat.st_ino;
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

	free(mount->mnton);
	free(mount->mntfrom);
	free(mount);

	return 0;
}

int vfs_statfs(struct mount* mount, struct statfs* buf) {
	int error = 0;

	memset(buf, 0, sizeof(*buf));

	if(mount == NULL) {
		buf->f_bsize  = 512;
		buf->f_iosize = 512;
		snprintf(buf->f_fstypename, sizeof(buf->f_fstypename), "rootfs");
		snprintf(buf->f_mntonname, sizeof(buf->f_mntonname), "/");
		snprintf(buf->f_mntfromname, sizeof(buf->f_mntfromname), "rootfs");
		return 0;
	}

	buf->f_bsize  = 512;
	buf->f_iosize = 512;

	if(mount->vfs->ops->statfs != NULL) error = mount->vfs->ops->statfs(mount, buf);

	buf->f_fsid.val[0] = mount->id;
	buf->f_fsid.val[1] = (int)(mount->vfs - vfs_list) + 1;
	buf->f_owner	   = 0;
	buf->f_type	   = buf->f_fsid.val[1];

	snprintf(buf->f_fstypename, sizeof(buf->f_fstypename), "%s", mount->vfs->name);
	snprintf(buf->f_mntonname, sizeof(buf->f_mntonname), "%s", mount->mnton);

	if(mount->mntfrom != NULL) {
		snprintf(buf->f_mntfromname, sizeof(buf->f_mntfromname), "%s", mount->mntfrom);
	} else if(mount->dev != 0 && bdev_device_name(mount->dev) != NULL) {
		snprintf(buf->f_mntfromname, sizeof(buf->f_mntfromname), "/dev/%s", bdev_device_name(mount->dev));
	} else {
		snprintf(buf->f_mntfromname, sizeof(buf->f_mntfromname), "%s", mount->vfs->name);
	}

	return error;
}

int vfs_getfsstat(struct statfs* buf, int max) {
	struct mount* mount;
	int	      count = 0;

	for(mount = mounts; mount != NULL; mount = mount->next) {
		if(buf != NULL && count < max) vfs_statfs(mount, &buf[count]);
		count++;
	}

	if(buf == NULL) return count;
	return count < max ? count : max;
}
