#include <sys/devfs.h>
#include <sys/errno.h>
#include <sys/mutex.h>
#include <sys/proc.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <sys/kmem.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define TMPFS_CHUNK_SIZE 4096

struct tmpfs_chunk {
	off_t		    index;
	struct tmpfs_chunk* next;
	char		    data[TMPFS_CHUNK_SIZE];
};

struct tmpfs_entry {
	char*		    name;
	struct tmpfs_node*  node;
	struct tmpfs_entry* next;
};

struct tmpfs_data;

struct tmpfs_node {
	struct tmpfs_data*  data;
	int		    type;
	mode_t		    mode;
	uid_t		    uid;
	gid_t		    gid;
	time_t		    atime;
	time_t		    mtime;
	time_t		    ctime;
	u_long		    flags;
	unsigned int	    refs;
	unsigned int	    nlink;
	unsigned int	    ino;
	struct tmpfs_node*  parent;
	struct tmpfs_entry* entries;
	struct tmpfs_chunk* chunks;
	char*		    link;
	off_t		    size;
	dev_t		    rdev;
};

struct tmpfs_data {
	struct tmpfs_node* root;
	unsigned int	   next_ino;
	unsigned int	   nodes;
	unsigned int	   chunks;
	mutex_t		   lock;
	int		   unmounted;
};

static int  tmpfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int  tmpfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int  tmpfs_read(struct vnode* vnode, struct uio* uio);
static int  tmpfs_write(struct vnode* vnode, struct uio* uio);
static int  tmpfs_size(struct vnode* vnode, off_t* size);
static int  tmpfs_create(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
static int  tmpfs_mkdir(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
static int  tmpfs_remove(struct vnode* dir, const char* name);
static int  tmpfs_rmdir(struct vnode* dir, const char* name);
static int  tmpfs_rename(struct vnode* dir, const char* name, struct vnode* newdir, const char* newname);
static int  tmpfs_truncate(struct vnode* vnode, off_t size);
static int  tmpfs_getattr(struct vnode* vnode, struct stat* stat);
static int  tmpfs_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which);
static void tmpfs_release(struct vnode* vnode);
static int  tmpfs_readlink(struct vnode* vnode, char* buf, size_t size, size_t* len);
static int  tmpfs_symlink(struct vnode* dir, const char* name, const char* target);
static int  tmpfs_link(struct vnode* dir, const char* name, struct vnode* target);
static int  tmpfs_mknod(struct vnode* dir, const char* name, mode_t mode, dev_t dev, struct vnode** result);

static const struct vnode_ops tmpfs_ops = {
    tmpfs_lookup,
    tmpfs_readdir,
    tmpfs_read,
    tmpfs_write,
    tmpfs_size,
    tmpfs_create,
    tmpfs_mkdir,
    tmpfs_remove,
    tmpfs_rmdir,
    tmpfs_rename,
    tmpfs_truncate,
    tmpfs_getattr,
    tmpfs_setattr,
    tmpfs_release,
    tmpfs_readlink,
    tmpfs_symlink,
    tmpfs_link,
    tmpfs_mknod};

static char tmpfs_zero[TMPFS_CHUNK_SIZE];

static time_t tmpfs_now(void) {
	struct timeval now;

	microtime(&now);

	return now.tv_sec;
}

static void tmpfs_fill_owner(struct tmpfs_node* node) {
	proc_t* proc = proc_current();

	if(proc != NULL) {
		node->uid = proc->euid;
		node->gid = proc->egid;
	}
}

static int tmpfs_sticky_check(struct tmpfs_node* dir, struct tmpfs_node* node) {
	proc_t* proc = proc_current();

	if((dir->mode & S_ISVTX) == 0) return 0;
	if(proc == NULL || proc->euid == 0) return 0;
	if(proc->euid == node->uid || proc->euid == dir->uid) return 0;

	return EPERM;
}

static struct tmpfs_entry* tmpfs_find_entry(struct tmpfs_node* dir, const char* name) {
	struct tmpfs_entry* entry;

	for(entry = dir->entries; entry != NULL; entry = entry->next) {
		if(strcmp(entry->name, name) == 0) return entry;
	}

	return NULL;
}

static void tmpfs_entry_unlink(struct tmpfs_node* dir, struct tmpfs_entry* entry) {
	struct tmpfs_entry** link;

	for(link = &dir->entries; *link != NULL; link = &(*link)->next) {
		if(*link == entry) {
			*link = entry->next;
			break;
		}
	}

	free(entry->name);
	free(entry);
}

static struct tmpfs_entry* tmpfs_entry_alloc(const char* name, struct tmpfs_node* node) {
	struct tmpfs_entry* entry;

	entry = malloc(sizeof(*entry));
	if(entry == NULL) return NULL;

	entry->name = malloc(strlen(name) + 1);
	if(entry->name == NULL) {
		free(entry);
		return NULL;
	}

	strcpy(entry->name, name);
	entry->node = node;
	entry->next = NULL;

	return entry;
}

static void tmpfs_entry_link(struct tmpfs_node* dir, struct tmpfs_entry* entry) {
	entry->next  = dir->entries;
	dir->entries = entry;
}

static void tmpfs_node_destroy(struct tmpfs_node* node) {
	struct tmpfs_chunk* chunk;
	struct tmpfs_entry* entry;

	while((chunk = node->chunks) != NULL) {
		node->chunks = chunk->next;
		node->data->chunks--;
		free(chunk);
	}

	while((entry = node->entries) != NULL) {
		node->entries = entry->next;
		free(entry->name);
		free(entry);
	}

	free(node->link);
	node->data->nodes--;
	free(node);
}

static void tmpfs_node_drop(struct tmpfs_node* node) {
	if(--node->refs == 0) tmpfs_node_destroy(node);
}

static struct vnode* tmpfs_mint(struct tmpfs_node* node, struct mount* mount) {
	struct vnode* vnode;

	vnode = vnode_alloc(node->type, &tmpfs_ops, mount);
	if(vnode == NULL) return NULL;

	vnode->vfs.ptr = node;
	vnode->rdev    = node->rdev;
	node->refs++;

	return vnode;
}

static struct tmpfs_node* tmpfs_node_alloc(struct tmpfs_data* data, int type, mode_t mode) {
	struct tmpfs_node* node;
	time_t		   now = tmpfs_now();

	node = malloc(sizeof(*node));
	if(node == NULL) return NULL;

	memset(node, 0, sizeof(*node));

	node->data  = data;
	node->type  = type;
	node->mode  = mode & 07777;
	node->atime = now;
	node->mtime = now;
	node->ctime = now;
	node->refs  = 1;
	node->nlink = (type == VNODE_DIR) ? 2 : 1;
	node->ino   = data->next_ino++;
	data->nodes++;

	tmpfs_fill_owner(node);

	return node;
}

static struct tmpfs_chunk* tmpfs_chunk_get(struct tmpfs_node* node, off_t index, int create) {
	struct tmpfs_chunk** link;
	struct tmpfs_chunk*  chunk;

	for(link = &node->chunks; *link != NULL; link = &(*link)->next) {
		if((*link)->index == index) return *link;
		if((*link)->index > index) break;
	}

	if(!create) return NULL;

	chunk = malloc(sizeof(*chunk));
	if(chunk == NULL) return NULL;

	memset(chunk, 0, sizeof(*chunk));
	chunk->index = index;
	chunk->next  = *link;
	*link	     = chunk;
	node->data->chunks++;

	return chunk;
}

static int tmpfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	struct tmpfs_data*  data = dir->mount->data;
	struct tmpfs_node*  node = dir->vfs.ptr;
	struct tmpfs_entry* entry;
	struct vnode*	    vnode;
	int		    error = 0;

	mutex_lock(&data->lock);

	if(node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(strcmp(name, ".") == 0) {
		vnode = tmpfs_mint(node, dir->mount);
	} else if(strcmp(name, "..") == 0) {
		vnode = tmpfs_mint(node->parent, dir->mount);
	} else {
		entry = tmpfs_find_entry(node, name);
		if(entry == NULL) {
			mutex_unlock(&data->lock);
			return ENOENT;
		}

		vnode = tmpfs_mint(entry->node, dir->mount);
	}

	if(vnode == NULL) error = ENOMEM;
	else
		*result = vnode;

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	struct tmpfs_data*  data = dir->mount->data;
	struct tmpfs_node*  node = dir->vfs.ptr;
	struct tmpfs_entry* entry;
	const char*	    entry_name;
	unsigned int	    entry_ino;
	off_t		    i;
	int		    error = 0;

	mutex_lock(&data->lock);

	if(index == 0) {
		entry_name = ".";
		entry_ino  = node->ino;
	} else if(index == 1) {
		entry_name = "..";
		entry_ino  = node->parent->ino;
	} else {
		entry = node->entries;
		for(i = 2; i < index && entry != NULL; i++) entry = entry->next;

		if(entry == NULL) {
			mutex_unlock(&data->lock);
			return ENOENT;
		}

		entry_name = entry->name;
		entry_ino  = entry->node->ino;
	}

	if(strlen(entry_name) + 1 > name_size) error = ENAMETOOLONG;
	else {
		strcpy(name, entry_name);
		*ino = entry_ino;
	}

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_read(struct vnode* vnode, struct uio* uio) {
	struct tmpfs_data*  data = vnode->mount->data;
	struct tmpfs_node*  node = vnode->vfs.ptr;
	struct tmpfs_chunk* chunk;
	size_t		    size;
	int		    error = 0;

	if(uio->uio_offset < 0) return EINVAL;

	mutex_lock(&data->lock);

	if(uio->uio_offset >= node->size) {
		mutex_unlock(&data->lock);
		return 0;
	}

	size = uio->uio_resid;
	if(uio->uio_offset + (off_t)size > node->size) size = (size_t)(node->size - uio->uio_offset);

	while(size > 0) {
		off_t  pos    = uio->uio_offset;
		off_t  index  = pos / TMPFS_CHUNK_SIZE;
		size_t off_in = (size_t)(pos % TMPFS_CHUNK_SIZE);
		size_t n      = TMPFS_CHUNK_SIZE - off_in;
		char*  src;

		if(n > size) n = size;

		chunk = tmpfs_chunk_get(node, index, 0);
		src   = (chunk != NULL) ? chunk->data + off_in : tmpfs_zero + off_in;

		error = uiomove(src, n, uio);
		if(error != 0) break;

		size -= n;
	}

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_write(struct vnode* vnode, struct uio* uio) {
	struct tmpfs_data*  data = vnode->mount->data;
	struct tmpfs_node*  node = vnode->vfs.ptr;
	struct tmpfs_chunk* chunk;
	size_t		    done  = 0;
	int		    error = 0;

	if(uio->uio_offset < 0) return EINVAL;
	if(uio->uio_resid == 0) return 0;

	mutex_lock(&data->lock);

	while(uio->uio_resid > 0) {
		off_t  pos    = uio->uio_offset;
		off_t  index  = pos / TMPFS_CHUNK_SIZE;
		size_t off_in = (size_t)(pos % TMPFS_CHUNK_SIZE);
		size_t n      = TMPFS_CHUNK_SIZE - off_in;

		if(n > uio->uio_resid) n = uio->uio_resid;

		chunk = tmpfs_chunk_get(node, index, 1);
		if(chunk == NULL) {
			error = ENOMEM;
			break;
		}

		error = uiomove(chunk->data + off_in, n, uio);
		if(error != 0) break;

		done += n;
	}

	if(done > 0) {
		time_t now = tmpfs_now();

		if(uio->uio_offset > node->size) node->size = uio->uio_offset;

		node->mtime = now;
		node->ctime = now;
	}

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_size(struct vnode* vnode, off_t* size) {
	struct tmpfs_data* data = vnode->mount->data;
	struct tmpfs_node* node = vnode->vfs.ptr;

	mutex_lock(&data->lock);

	*size = node->size;

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_create(struct vnode* dir, const char* name, mode_t mode, struct vnode** result) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_node*  node;
	struct tmpfs_entry* entry;
	struct vnode*	    vnode;
	int		    error = 0;

	mutex_lock(&data->lock);

	if(dir_node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(tmpfs_find_entry(dir_node, name) != NULL) {
		mutex_unlock(&data->lock);
		return EEXIST;
	}

	node = tmpfs_node_alloc(data, VNODE_REG, mode);
	if(node == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	node->parent = dir_node;

	entry = tmpfs_entry_alloc(name, node);
	if(entry == NULL) {
		data->nodes--;
		free(node);
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	tmpfs_entry_link(dir_node, entry);

	vnode = tmpfs_mint(node, dir->mount);
	if(vnode == NULL) error = ENOMEM;
	else
		*result = vnode;

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_mkdir(struct vnode* dir, const char* name, mode_t mode, struct vnode** result) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_node*  node;
	struct tmpfs_entry* entry;
	struct vnode*	    vnode;
	int		    error = 0;

	mutex_lock(&data->lock);

	if(dir_node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(tmpfs_find_entry(dir_node, name) != NULL) {
		mutex_unlock(&data->lock);
		return EEXIST;
	}

	node = tmpfs_node_alloc(data, VNODE_DIR, mode);
	if(node == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	node->parent = dir_node;

	entry = tmpfs_entry_alloc(name, node);
	if(entry == NULL) {
		data->nodes--;
		free(node);
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	tmpfs_entry_link(dir_node, entry);
	dir_node->nlink++;

	vnode = tmpfs_mint(node, dir->mount);
	if(vnode == NULL) error = ENOMEM;
	else
		*result = vnode;

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_remove(struct vnode* dir, const char* name) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_entry* entry;
	struct tmpfs_node*  node;

	mutex_lock(&data->lock);

	entry = tmpfs_find_entry(dir_node, name);
	if(entry == NULL) {
		mutex_unlock(&data->lock);
		return ENOENT;
	}

	node = entry->node;

	if(node->type == VNODE_DIR) {
		mutex_unlock(&data->lock);
		return EISDIR;
	}

	if(tmpfs_sticky_check(dir_node, node) != 0) {
		mutex_unlock(&data->lock);
		return EPERM;
	}

	tmpfs_entry_unlink(dir_node, entry);

	node->nlink--;
	node->ctime = tmpfs_now();

	tmpfs_node_drop(node);

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_rmdir(struct vnode* dir, const char* name) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_entry* entry;
	struct tmpfs_node*  node;

	if(strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return EINVAL;

	mutex_lock(&data->lock);

	entry = tmpfs_find_entry(dir_node, name);
	if(entry == NULL) {
		mutex_unlock(&data->lock);
		return ENOENT;
	}

	node = entry->node;

	if(node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(node->entries != NULL) {
		mutex_unlock(&data->lock);
		return ENOTEMPTY;
	}

	if(tmpfs_sticky_check(dir_node, node) != 0) {
		mutex_unlock(&data->lock);
		return EPERM;
	}

	tmpfs_entry_unlink(dir_node, entry);
	dir_node->nlink--;

	tmpfs_node_drop(node);

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_rename(struct vnode* dir, const char* name, struct vnode* newdir, const char* newname) {
	struct tmpfs_data*  data	= dir->mount->data;
	struct tmpfs_node*  dir_node	= dir->vfs.ptr;
	struct tmpfs_node*  newdir_node = newdir->vfs.ptr;
	struct tmpfs_entry* src_entry;
	struct tmpfs_entry* dst_entry;
	struct tmpfs_entry* new_entry;
	struct tmpfs_node*  src_node;
	struct tmpfs_node*  dst_node;
	struct tmpfs_node*  walk;
	int		    same_dir;
	int		    error = 0;

	if(strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return EINVAL;
	if(strcmp(newname, ".") == 0 || strcmp(newname, "..") == 0) return EINVAL;

	mutex_lock(&data->lock);

	same_dir = dir_node == newdir_node;

	src_entry = tmpfs_find_entry(dir_node, name);
	if(src_entry == NULL) {
		mutex_unlock(&data->lock);
		return ENOENT;
	}

	src_node  = src_entry->node;
	dst_entry = tmpfs_find_entry(newdir_node, newname);
	dst_node  = (dst_entry != NULL) ? dst_entry->node : NULL;

	if(dst_node == src_node) {
		mutex_unlock(&data->lock);
		return 0;
	}

	if(dst_node != NULL) {
		if(src_node->type != VNODE_DIR && dst_node->type == VNODE_DIR) {
			mutex_unlock(&data->lock);
			return EISDIR;
		}

		if(src_node->type == VNODE_DIR && dst_node->type != VNODE_DIR) {
			mutex_unlock(&data->lock);
			return ENOTDIR;
		}

		if(dst_node->type == VNODE_DIR && dst_node->entries != NULL) {
			mutex_unlock(&data->lock);
			return ENOTEMPTY;
		}
	}

	if(src_node->type == VNODE_DIR) {
		for(walk = newdir_node;; walk = walk->parent) {
			if(walk == src_node) {
				mutex_unlock(&data->lock);
				return EINVAL;
			}

			if(walk->parent == walk) break;
		}
	}

	if(tmpfs_sticky_check(dir_node, src_node) != 0 ||
	   (dst_node != NULL && tmpfs_sticky_check(newdir_node, dst_node) != 0)) {
		mutex_unlock(&data->lock);
		return EPERM;
	}

	new_entry = tmpfs_entry_alloc(newname, src_node);
	if(new_entry == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	if(dst_entry != NULL) {
		tmpfs_entry_unlink(newdir_node, dst_entry);

		if(dst_node->type == VNODE_DIR) newdir_node->nlink--;

		dst_node->nlink--;
		tmpfs_node_drop(dst_node);
	}

	tmpfs_entry_link(newdir_node, new_entry);
	tmpfs_entry_unlink(dir_node, src_entry);

	if(src_node->type == VNODE_DIR && !same_dir) {
		src_node->parent = newdir_node;
		dir_node->nlink--;
		newdir_node->nlink++;
	}

	src_node->ctime = tmpfs_now();

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_truncate(struct vnode* vnode, off_t size) {
	struct tmpfs_data*   data = vnode->mount->data;
	struct tmpfs_node*   node = vnode->vfs.ptr;
	struct tmpfs_chunk** link;
	struct tmpfs_chunk*  chunk;
	off_t		     keep;
	time_t		     now;

	if(size < 0) return EINVAL;

	mutex_lock(&data->lock);

	keep = (size + TMPFS_CHUNK_SIZE - 1) / TMPFS_CHUNK_SIZE;

	for(link = &node->chunks; *link != NULL;) {
		if((*link)->index >= keep) {
			chunk = *link;
			*link = chunk->next;
			data->chunks--;
			free(chunk);
		} else {
			link = &(*link)->next;
		}
	}

	if(size % TMPFS_CHUNK_SIZE != 0) {
		chunk = tmpfs_chunk_get(node, size / TMPFS_CHUNK_SIZE, 0);
		if(chunk != NULL)
			memset(chunk->data + (size % TMPFS_CHUNK_SIZE), 0,
			       TMPFS_CHUNK_SIZE - (size_t)(size % TMPFS_CHUNK_SIZE));
	}

	node->size = size;

	now	    = tmpfs_now();
	node->mtime = now;
	node->ctime = now;

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_getattr(struct vnode* vnode, struct stat* stat) {
	struct tmpfs_data*  data = vnode->mount->data;
	struct tmpfs_node*  node = vnode->vfs.ptr;
	struct tmpfs_chunk* chunk;
	unsigned int	    blocks = 0;

	mutex_lock(&data->lock);

	memset(stat, 0, sizeof(*stat));

	stat->st_ino = node->ino;
	switch(node->type) {
	case VNODE_DIR:
		stat->st_mode = S_IFDIR;
		break;
	case VNODE_LNK:
		stat->st_mode = S_IFLNK;
		break;
	case VNODE_CHR:
		stat->st_mode = S_IFCHR;
		break;
	case VNODE_BLK:
		stat->st_mode = S_IFBLK;
		break;
	case VNODE_FIFO:
		stat->st_mode = S_IFIFO;
		break;
	default:
		stat->st_mode = S_IFREG;
		break;
	}
	stat->st_mode |= node->mode & 07777;
	stat->st_rdev  = node->rdev;
	stat->st_nlink = node->nlink;
	stat->st_size  = node->size;
	stat->st_uid   = node->uid;
	stat->st_gid   = node->gid;
	stat->st_atime = node->atime;
	stat->st_mtime = node->mtime;
	stat->st_ctime = node->ctime;
	stat->st_flags = node->flags;

	for(chunk = node->chunks; chunk != NULL; chunk = chunk->next) blocks++;

	stat->st_blocks = blocks * (TMPFS_CHUNK_SIZE / 512);

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which) {
	struct tmpfs_data* data = vnode->mount->data;
	struct tmpfs_node* node = vnode->vfs.ptr;

	mutex_lock(&data->lock);

	if(which & VNODE_SATTR_MODE) node->mode = mode & 07777;
	if(which & VNODE_SATTR_UID) node->uid = uid;
	if(which & VNODE_SATTR_GID) node->gid = gid;
	if(which & VNODE_SATTR_ATIME) node->atime = atime;
	if(which & VNODE_SATTR_MTIME) node->mtime = mtime;
	if(which & VNODE_SATTR_FLAGS) node->flags = flags;

	node->ctime = tmpfs_now();

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_readlink(struct vnode* vnode, char* buf, size_t size, size_t* len) {
	struct tmpfs_data* data = vnode->mount->data;
	struct tmpfs_node* node = vnode->vfs.ptr;
	size_t		   n;

	mutex_lock(&data->lock);

	if(node->type != VNODE_LNK || node->link == NULL) {
		mutex_unlock(&data->lock);
		return EINVAL;
	}

	*len = strlen(node->link);
	n    = *len < size ? *len : size;
	memcpy(buf, node->link, n);

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_mknod(struct vnode* dir, const char* name, mode_t mode, dev_t dev, struct vnode** result) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_node*  node;
	struct tmpfs_entry* entry;
	struct vnode*	    vnode;
	int		    type;
	int		    error = 0;

	switch(mode & S_IFMT) {
	case S_IFREG:
		type = VNODE_REG;
		break;
	case S_IFIFO:
		type = VNODE_FIFO;
		break;
	case S_IFCHR:
		type = VNODE_CHR;
		break;
	case S_IFBLK:
		type = VNODE_BLK;
		break;
	default:
		return EINVAL;
	}

	mutex_lock(&data->lock);

	if(dir_node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(tmpfs_find_entry(dir_node, name) != NULL) {
		mutex_unlock(&data->lock);
		return EEXIST;
	}

	node = tmpfs_node_alloc(data, type, mode);
	if(node == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	node->parent = dir_node;
	node->rdev   = (type == VNODE_CHR || type == VNODE_BLK) ? dev : 0;

	entry = tmpfs_entry_alloc(name, node);
	if(entry == NULL) {
		data->nodes--;
		free(node);
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	tmpfs_entry_link(dir_node, entry);

	vnode = tmpfs_mint(node, dir->mount);
	if(vnode == NULL) error = ENOMEM;
	else
		*result = vnode;

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_symlink(struct vnode* dir, const char* name, const char* target) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_node*  node;
	struct tmpfs_entry* entry;
	int		    error = 0;

	mutex_lock(&data->lock);

	if(dir_node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(tmpfs_find_entry(dir_node, name) != NULL) {
		mutex_unlock(&data->lock);
		return EEXIST;
	}

	node = tmpfs_node_alloc(data, VNODE_LNK, 0777);
	if(node == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	node->parent = dir_node;
	node->size   = strlen(target);
	node->link   = malloc(strlen(target) + 1);
	if(node->link == NULL) {
		data->nodes--;
		free(node);
		mutex_unlock(&data->lock);
		return ENOMEM;
	}
	strcpy(node->link, target);

	entry = tmpfs_entry_alloc(name, node);
	if(entry == NULL) {
		free(node->link);
		data->nodes--;
		free(node);
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	tmpfs_entry_link(dir_node, entry);

	mutex_unlock(&data->lock);

	return error;
}

static int tmpfs_link(struct vnode* dir, const char* name, struct vnode* target) {
	struct tmpfs_data*  data     = dir->mount->data;
	struct tmpfs_node*  dir_node = dir->vfs.ptr;
	struct tmpfs_node*  node     = target->vfs.ptr;
	struct tmpfs_entry* entry;

	mutex_lock(&data->lock);

	if(dir_node->type != VNODE_DIR) {
		mutex_unlock(&data->lock);
		return ENOTDIR;
	}

	if(node->type == VNODE_DIR) {
		mutex_unlock(&data->lock);
		return EPERM;
	}

	if(tmpfs_find_entry(dir_node, name) != NULL) {
		mutex_unlock(&data->lock);
		return EEXIST;
	}

	entry = tmpfs_entry_alloc(name, node);
	if(entry == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	tmpfs_entry_link(dir_node, entry);
	node->nlink++;
	node->refs++;
	node->ctime = tmpfs_now();

	mutex_unlock(&data->lock);

	return 0;
}

static void tmpfs_release(struct vnode* vnode) {
	struct tmpfs_data* data	     = vnode->mount->data;
	struct tmpfs_node* node	     = vnode->vfs.ptr;
	int		   dead_root = 0;

	if(node == NULL || data == NULL) return;

	mutex_lock(&data->lock);

	if(--node->refs == 0) {
		dead_root = (node == data->root) && data->unmounted;

		tmpfs_node_destroy(node);
	}

	mutex_unlock(&data->lock);

	if(dead_root) free(data);
}

static void tmpfs_teardown(struct tmpfs_node* node) {
	struct tmpfs_entry* entry;

	while((entry = node->entries) != NULL) {
		node->entries = entry->next;

		tmpfs_teardown(entry->node);

		free(entry->name);
		free(entry);
	}

	tmpfs_node_drop(node);
}

static int tmpfs_mount(struct mount* mount, dev_t dev) {
	struct tmpfs_data* data;
	struct tmpfs_node* root;
	struct vnode*	   vnode;

	mount->root = NULL;
	mount->data = NULL;

	data = malloc(sizeof(*data));
	if(data == NULL) return ENOMEM;

	memset(data, 0, sizeof(*data));
	data->next_ino = 2;
	mutex_init(&data->lock);

	root = tmpfs_node_alloc(data, VNODE_DIR, S_ISVTX | 0777);
	if(root == NULL) {
		free(data);
		return ENOMEM;
	}

	root->uid    = 0;
	root->gid    = 0;
	root->parent = root;

	data->root = root;

	vnode = tmpfs_mint(root, mount);
	if(vnode == NULL) {
		free(root);
		free(data);
		return ENOMEM;
	}

	mount->root = vnode;
	mount->data = data;

	return 0;
}

static int tmpfs_unmount(struct mount* mount) {
	struct tmpfs_data* data = mount->data;

	if(data == NULL) return 0;

	mutex_lock(&data->lock);

	data->unmounted = 1;

	tmpfs_teardown(data->root);

	mutex_unlock(&data->lock);

	return 0;
}

static int tmpfs_statfs(struct mount* mount, struct statfs* buf) {
	struct tmpfs_data* data = mount->data;
	quad_t		   bfree;

	bfree = (quad_t)(kmem_avail / TMPFS_CHUNK_SIZE);

	mutex_lock(&data->lock);

	buf->f_bsize  = TMPFS_CHUNK_SIZE;
	buf->f_iosize = TMPFS_CHUNK_SIZE;
	buf->f_blocks = (quad_t)data->chunks + bfree;
	buf->f_bfree  = bfree;
	buf->f_bavail = bfree;
	buf->f_ffree  = (quad_t)(kmem_avail / 128);
	buf->f_files  = (quad_t)data->nodes + buf->f_ffree;

	mutex_unlock(&data->lock);

	return 0;
}

struct vfs_ops tmpfs = {
    tmpfs_mount,
    tmpfs_unmount,
    tmpfs_statfs};
