#ifndef __SYS_VFS_H__
#define __SYS_VFS_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/time.h>

#include <stddef.h>

enum vtype {
	VNODE_NONE = 0,
	VNODE_DIR,
	VNODE_CHR,
	VNODE_BLK,
	VNODE_REG,
	VNODE_LNK,
	VNODE_FIFO
};

union vnode_data {
	dev_t dev;
	void* ptr;
};

union vnode_vfs {
	off_t off;
	void* ptr;
};

struct vnode {
	int			type;
	const struct vnode_ops* ops;
	struct mount*		mount;
	union vnode_data	data;
	dev_t			rdev; /* CHR/BLK device */
	union vnode_vfs		vfs;  /* VFS data */
	unsigned int		ref;
};

struct uio;

#define VNODE_SATTR_MODE  0x01
#define VNODE_SATTR_UID	  0x02
#define VNODE_SATTR_GID	  0x04
#define VNODE_SATTR_ATIME 0x08
#define VNODE_SATTR_MTIME 0x10
#define VNODE_SATTR_FLAGS 0x20

struct vnode_ops {
	int (*lookup)(struct vnode* dir, const char* name, struct vnode** result);
	int (*readdir)(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
	int (*read)(struct vnode* vnode, struct uio* uio);
	int (*write)(struct vnode* vnode, struct uio* uio);
	int (*size)(struct vnode* vnode, off_t* size);
	int (*create)(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
	int (*mkdir)(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
	int (*remove)(struct vnode* dir, const char* name);
	int (*rmdir)(struct vnode* dir, const char* name);
	int (*rename)(struct vnode* dir, const char* name, struct vnode* newdir, const char* newname);
	int (*truncate)(struct vnode* vnode, off_t size);
	int (*getattr)(struct vnode* vnode, struct stat* stat);
	int (*setattr)(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which);
	void (*release)(struct vnode* vnode);
	int (*readlink)(struct vnode* vnode, char* buf, size_t size, size_t* len);
	int (*symlink)(struct vnode* dir, const char* name, const char* target);
	int (*link)(struct vnode* dir, const char* name, struct vnode* target);
	int (*mknod)(struct vnode* dir, const char* name, mode_t mode, dev_t dev, struct vnode** result);
};

struct mount {
	struct vnode* root;
	struct vnode* point;
	ino_t	      point_ino;
	struct mount* next;
	struct vfs*   vfs;

	void*	     data;
	unsigned int ref;
	dev_t	     dev;
	int	     id;
	char*	     mnton;
	char*	     mntfrom;
};

struct vfs_ops {
	int (*mount)(struct mount* mount, dev_t dev);
	int (*unmount)(struct mount* mount);
	/* fill f_bsize/f_iosize/f_blocks/f_bfree/f_bavail/f_files/f_ffree/f_flags, the rest is filled in by vfs_statfs() */
	int (*statfs)(struct mount* mount, struct statfs* buf);
};

struct vfs {
	const char*	      name;
	const struct vfs_ops* ops;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void vfs_init(void);
#define VFS_NOFOLLOW 0x01

int vfs_lookup(const char* path, struct vnode** result);
int vfs_lookup_flags(const char* path, struct vnode** result, int flags);
int vfs_lookup_abs(const char* path, struct vnode** result);
int vfs_lookup_abs_flags(const char* path, struct vnode** result, int flags);
int vfs_lookup_parent(const char* path, struct vnode** parent, char* name, size_t name_size);

struct vnode* vnode_alloc(int type, const struct vnode_ops* ops, struct mount* mount);
void	      vnode_get(struct vnode* vnode);
void	      vnode_put(struct vnode* vnode);

int vfs_mount(const char* path, const char* type, dev_t dev, const char* from, const char* mnton);
int vfs_statfs(struct mount* mount, struct statfs* buf);
int vfs_getfsstat(struct statfs* buf, int max);
int vfs_umount(const char* path);
#endif

__END_EXTERN_C__

#endif
