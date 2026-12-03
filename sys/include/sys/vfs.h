#ifndef __SYS_VFS_H__
#define __SYS_VFS_H__

struct vnode;
struct vnode_ops;
struct uio;
union vnode_data;
union vnode_vfs;
struct mount;
struct vfs_ops;
struct vfs;

enum vtype {
	VNODE_NONE = 0,
	VNODE_DIR,
	VNODE_CHR,
	VNODE_BLK,
	VNODE_REG
};

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/stat.h>

#include <stddef.h>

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
	union vnode_vfs		vfs; /* VFS data */
	unsigned int		ref;
};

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
};

struct mount {
	struct vnode* root;
	struct vnode* point;
	struct mount* next;
	struct vfs*   vfs;

	void*	     data;
	unsigned int ref;
};

struct vfs_ops {
	int (*mount)(struct mount* mount, dev_t dev);
	int (*unmount)(struct mount* mount);
};

struct vfs {
	const char*	      name;
	const struct vfs_ops* ops;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void vfs_init(void);
int  vfs_lookup(const char* path, struct vnode** result);
int  vfs_lookup_parent(const char* path, struct vnode** parent, char* name, size_t name_size);

struct vnode* vnode_alloc(int type, const struct vnode_ops* ops, struct mount* mount);
void	      vnode_get(struct vnode* vnode);
void	      vnode_put(struct vnode* vnode);

int vfs_mount(const char* path, const char* type, dev_t dev);
int vfs_umount(const char* path);
#endif

__END_EXTERN_C__

#endif
