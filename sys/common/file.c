#include <sys/file.h>
#include <sys/bdev.h>
#include <sys/buf.h>
#include <sys/cdev.h>
#include <sys/pipe.h>
#include <sys/socket.h>
#include <sys/inet_glue.h>
#include <net/if.h>
#include <sys/select.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/ioctl.h>
#include <sys/major.h>
#include <sys/klog.h>
#include <sys/pty.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/spinlock.h>
#include <sys/waiter.h>
#include <sys/time.h>
#include <sys/uaccess.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <sys/dirent.h>
#include <sys/unistd.h>

#include <limits.h>
#include <string.h>
#include <stdlib.h>

#define FILE_BLOCK_SIZE 512

struct file {
	dev_t	     dev;
	int	     flags;
	int	     is_block;
	unsigned int ref;
	off_t	     offset;

	struct vnode* vnode;

	char* path;

	pipe_t*		   pipe;
	struct fifo_entry* fifo;

	struct socket* socket;

	off_t	      cache_blkno;
	int	      cache_valid;
	int	      cache_dirty;
	unsigned char cache[FILE_BLOCK_SIZE];
};

static struct file* file_open_device(dev_t dev, int is_block, int flags, int* error);
static int	    file_device_size(struct file* file, off_t* size);
static int	    file_device_readonly(struct file* file);
static int	    path_canonicalize(const char* path, char* out, size_t out_size);
static int	    path_within(const char* path, const char* root);
static int	    canon_global(const char* name, char* out, size_t out_size);

struct fifo_entry {
	struct mount*	   mount;
	ino_t		   ino;
	pipe_t*		   pipe;
	unsigned int	   refs; /* opens + waiters */
	unsigned int	   readers;
	unsigned int	   writers;
	unsigned int	   rwaiters;
	unsigned int	   wwaiters;
	waiter_t	   wait;
	struct fifo_entry* next;
};

static struct fifo_entry* fifo_list;
static spinlock_t	  fifo_lock;

static void fifo_entry_drop(struct fifo_entry* entry) {
	struct fifo_entry** link;
	intr_flags_t	    flags;
	int		    dead;

	flags = spinlock_lock_irqsave(&fifo_lock);
	dead  = --entry->refs == 0;
	if(dead) {
		for(link = &fifo_list; *link != NULL; link = &(*link)->next) {
			if(*link == entry) {
				*link = entry->next;
				break;
			}
		}
	}
	spinlock_unlock_irqrestore(&fifo_lock, flags);

	if(dead) {
		free(entry->pipe);
		free(entry);
	}
}

static struct fifo_entry* fifo_entry_get(struct vnode* vnode, ino_t ino, int* error) {
	struct fifo_entry* entry;
	intr_flags_t	   flags;

	flags = spinlock_lock_irqsave(&fifo_lock);
	for(entry = fifo_list; entry != NULL; entry = entry->next) {
		if(entry->mount == vnode->mount && entry->ino == ino) {
			entry->refs++;
			spinlock_unlock_irqrestore(&fifo_lock, flags);
			return entry;
		}
	}
	spinlock_unlock_irqrestore(&fifo_lock, flags);

	entry = malloc(sizeof(*entry));
	if(entry == NULL) {
		*error = ENOMEM;
		return NULL;
	}
	memset(entry, 0, sizeof(*entry));
	entry->mount = vnode->mount;
	entry->ino   = ino;
	entry->refs  = 1;
	waiter_init(&entry->wait);

	*error = pipe_create(&entry->pipe);
	if(*error != 0) {
		free(entry);
		return NULL;
	}

	flags = spinlock_lock_irqsave(&fifo_lock);
	{
		struct fifo_entry* other;

		for(other = fifo_list; other != NULL; other = other->next) {
			if(other->mount == vnode->mount && other->ino == ino) {
				other->refs++;
				spinlock_unlock_irqrestore(&fifo_lock, flags);
				free(entry->pipe);
				free(entry);
				return other;
			}
		}
	}
	entry->next = fifo_list;
	fifo_list   = entry;
	spinlock_unlock_irqrestore(&fifo_lock, flags);

	return entry;
}

static int fifo_open_wait(struct fifo_entry* entry, int flags) {
	intr_flags_t intr;
	int	     acc = flags & 3;

	intr = spinlock_lock_irqsave(&fifo_lock);

	if(acc == O_RDWR) {
		entry->readers++;
		entry->writers++;
		spinlock_unlock_irqrestore(&fifo_lock, intr);
		waiter_wakeup(&entry->wait);
		return 0;
	}

	if(acc == O_RDONLY) {
		if(entry->writers == 0 && entry->wwaiters == 0 && (flags & O_NONBLOCK) == 0) {
			entry->rwaiters++;
			while(entry->writers == 0 && entry->wwaiters == 0) {
				if(signal_pending_eintr(proc_current())) {
					entry->rwaiters--;
					spinlock_unlock_irqrestore(&fifo_lock, intr);
					waiter_wakeup(&entry->wait);
					return EINTR;
				}
				waiter_sleep(&entry->wait, &fifo_lock, intr);
			}
			entry->rwaiters--;
		}
		entry->readers++;
	} else {
		if(entry->readers == 0 && entry->rwaiters == 0) {
			if(flags & O_NONBLOCK) {
				spinlock_unlock_irqrestore(&fifo_lock, intr);
				return ENXIO;
			}
			entry->wwaiters++;
			while(entry->readers == 0 && entry->rwaiters == 0) {
				if(signal_pending_eintr(proc_current())) {
					entry->wwaiters--;
					spinlock_unlock_irqrestore(&fifo_lock, intr);
					waiter_wakeup(&entry->wait);
					return EINTR;
				}
				waiter_sleep(&entry->wait, &fifo_lock, intr);
			}
			entry->wwaiters--;
		}
		entry->writers++;
	}

	spinlock_unlock_irqrestore(&fifo_lock, intr);
	waiter_wakeup(&entry->wait);
	return 0;
}

static void fifo_close_side(struct fifo_entry* entry, int flags) {
	intr_flags_t intr;
	int	     acc = flags & 3;

	intr = spinlock_lock_irqsave(&fifo_lock);
	if(acc != O_WRONLY) entry->readers--;
	if(acc != O_RDONLY) entry->writers--;
	spinlock_unlock_irqrestore(&fifo_lock, intr);

	waiter_wakeup(&entry->wait);
	fifo_entry_drop(entry);
}

static dev_t file_std_dev;
static int   file_std_valid;

static void file_bind_std(proc_t* proc) {
	int fd;

	proc->files_inited = 1;

	if(!file_std_valid) return;

	if(proc->ctty == DEVICE_ERROR) proc->ctty = file_std_dev;

	for(fd = 0; fd < 3; fd++) {
		int error;

		proc->files[fd] = file_open_device(file_std_dev, 0, O_RDWR, &error);
	}
}

static proc_t* file_current(void) {
	proc_t* proc = proc_current();

	if(proc == NULL) return NULL;

	if(!proc->files_inited) file_bind_std(proc);

	return proc;
}

/* run the lazy std-fd binding ... */
void file_ensure_std(void) {
	(void)file_current();
}

static struct file* file_get(int fd) {
	proc_t*	     proc = file_current();
	struct file* file;

	if(proc == NULL) return NULL;
	if(fd < 0 || fd >= NFILE) return NULL;

	file = proc->files[fd];
	if(file == NULL) return NULL;

	file->ref++;

	return file;
}

static void file_release(struct file* file);

static void file_put(struct file* file) {
	file->ref--;
}

struct file* file_hold(int fd) {
	return file_get(fd);
}

struct vnode* file_vnode_hold(int fd) {
	struct file*  file = file_get(fd);
	struct vnode* vnode;

	if(file == NULL) return NULL;
	vnode = file->vnode;
	if(vnode != NULL) vnode_get(vnode);
	file_put(file);
	file_release(file);
	return vnode;
}

void file_drop(struct file* file) {
	if(file == NULL) return;
	file_put(file);
	file_release(file);
}

struct flock_key {
	struct mount*		mount;
	const struct vnode_ops* ops;
	int			type;
	union vnode_data	data;
	union vnode_vfs		vfs;
	struct vnode*		vnode;
};

struct flock_entry {
	struct flock_key    key;
	struct file*	    owner;
	int		    type;
	struct flock_entry* next;
};

static struct flock_entry* flock_list;
static spinlock_t	   flock_lock;
static waiter_t		   flock_wait;

static void flock_key_fill(struct flock_key* key, struct vnode* vnode) {
	memset(key, 0, sizeof(*key));

	key->mount = vnode->mount;
	key->ops   = vnode->ops;
	key->type  = vnode->type;

	if(vnode->mount == NULL) {
		key->vnode = vnode;
		return;
	}

	key->data = vnode->data;
	key->vfs  = vnode->vfs;
}

static int flock_key_equal(const struct flock_key* a, const struct flock_key* b) {
	if(a->mount != b->mount || a->ops != b->ops || a->type != b->type) return 0;
	if(a->mount == NULL) return a->vnode == b->vnode;
	if(memcmp(&a->data, &b->data, sizeof(a->data)) != 0) return 0;
	if(memcmp(&a->vfs, &b->vfs, sizeof(a->vfs)) != 0) return 0;
	return 1;
}

static struct flock_entry** flock_find(struct flock_key* key, struct file* owner) {
	struct flock_entry** link;

	for(link = &flock_list; *link != NULL; link = &(*link)->next) {
		struct flock_entry* entry = *link;

		if(entry->owner != owner) continue;
		if(flock_key_equal(&entry->key, key)) return link;
	}

	return NULL;
}

static int flock_conflict(struct flock_key* key, struct file* owner, int type) {
	struct flock_entry* entry;

	for(entry = flock_list; entry != NULL; entry = entry->next) {
		if(entry->owner == owner) continue;
		if(!flock_key_equal(&entry->key, key)) continue;

		if(type == LOCK_EX || entry->type == LOCK_EX) return 1;
	}

	return 0;
}

static void flock_remove(struct flock_entry** link) {
	struct flock_entry* entry = *link;

	*link = entry->next;
	free(entry);
}

static void flock_release_owner(struct file* file) {
	struct flock_entry** link;
	int		     removed = 0;
	intr_flags_t	     flags;

	flags = spinlock_lock_irqsave(&flock_lock);

	for(link = &flock_list; *link != NULL;) {
		if((*link)->owner != file) {
			link = &(*link)->next;
			continue;
		}

		flock_remove(link);
		removed = 1;
	}

	if(removed) waiter_wakeup(&flock_wait);

	spinlock_unlock_irqrestore(&flock_lock, flags);
}

struct rlock_entry {
	struct flock_key    key;
	pid_t		    pid;
	int		    type;
	off_t		    start;
	off_t		    end; /* exclusive, -1 = to EOF */
	struct rlock_entry* next;
};

static struct rlock_entry* rlock_list;
static spinlock_t	   rlock_lock;
static waiter_t		   rlock_wait;

static int rlock_overlap(off_t as, off_t ae, off_t bs, off_t be) {
	if(ae != -1 && ae <= bs) return 0;
	if(be != -1 && be <= as) return 0;
	return 1;
}

static struct rlock_entry* rlock_conflict(struct flock_key* key, pid_t pid, int type, off_t start, off_t end) {
	struct rlock_entry* entry;

	for(entry = rlock_list; entry != NULL; entry = entry->next) {
		if(entry->pid == pid) continue;
		if(!flock_key_equal(&entry->key, key)) continue;
		if(type != F_WRLCK && entry->type != F_WRLCK) continue;
		if(rlock_overlap(start, end, entry->start, entry->end)) return entry;
	}

	return NULL;
}

/* caller holds rlock_lock */
static void rlock_apply(struct flock_key* key, pid_t pid, int type, off_t start, off_t end, struct rlock_entry* pool) {
	struct rlock_entry** link;

	for(link = &rlock_list; *link != NULL;) {
		struct rlock_entry* entry = *link;

		if(entry->pid != pid || !flock_key_equal(&entry->key, key) ||
		   !rlock_overlap(start, end, entry->start, entry->end)) {
			link = &entry->next;
			continue;
		}

		*link = entry->next;

		if(entry->start < start) {
			struct rlock_entry* left = pool++;

			*left	   = *entry;
			left->end  = start;
			left->next = rlock_list;
			rlock_list = left;
		}
		if(end != -1 && (entry->end == -1 || entry->end > end)) {
			struct rlock_entry* right = pool++;

			*right	     = *entry;
			right->start = end;
			right->next  = rlock_list;
			rlock_list   = right;
		}
		free(entry);
	}

	if(type != F_UNLCK) {
		struct rlock_entry* entry = pool;

		entry->key   = *key;
		entry->pid   = pid;
		entry->type  = type;
		entry->start = start;
		entry->end   = end;
		entry->next  = rlock_list;
		rlock_list   = entry;
	}

	waiter_wakeup(&rlock_wait);
}

static int rlock_own_count(struct flock_key* key, pid_t pid, off_t start, off_t end) {
	struct rlock_entry* entry;
	int		    count = 0;

	for(entry = rlock_list; entry != NULL; entry = entry->next) {
		if(entry->pid != pid || !flock_key_equal(&entry->key, key)) continue;
		if(rlock_overlap(start, end, entry->start, entry->end)) count++;
	}

	return count;
}

static void rlock_close(proc_t* proc, struct file* file) {
	struct flock_key     key;
	struct rlock_entry** link;
	int		     removed = 0;
	intr_flags_t	     flags;

	if(proc == NULL || file == NULL || file->vnode == NULL) return;

	flock_key_fill(&key, file->vnode);
	flags = spinlock_lock_irqsave(&rlock_lock);

	for(link = &rlock_list; *link != NULL;) {
		struct rlock_entry* entry = *link;

		if(entry->pid != proc->pid || !flock_key_equal(&entry->key, &key)) {
			link = &entry->next;
			continue;
		}
		*link = entry->next;
		free(entry);
		removed = 1;
	}

	if(removed) waiter_wakeup(&rlock_wait);
	spinlock_unlock_irqrestore(&rlock_lock, flags);
}

static int sys_fcntl_lock(proc_t* proc, struct file* file, int cmd, struct flock* user) {
	struct flock	    fl;
	struct flock_key    key;
	struct rlock_entry* pool;
	off_t		    base;
	off_t		    start;
	off_t		    end;
	int		    count;

	if(copyin(&fl, user, sizeof(fl)) != 0) return -EFAULT;
	if(fl.l_type != F_RDLCK && fl.l_type != F_WRLCK && fl.l_type != F_UNLCK) return -EINVAL;
	if(cmd == F_GETLK && fl.l_type == F_UNLCK) return -EINVAL;
	if(fl.l_type == F_RDLCK && (file->flags & O_ACCMODE) == O_WRONLY) return -EBADF;
	if(fl.l_type == F_WRLCK && (file->flags & O_ACCMODE) == O_RDONLY) return -EBADF;

	switch(fl.l_whence) {
	case SEEK_SET:
		base = 0;
		break;
	case SEEK_CUR:
		base = file->offset;
		break;
	case SEEK_END:
		base = 0;
		if(file->vnode->ops != NULL && file->vnode->ops->size != NULL) file->vnode->ops->size(file->vnode, &base);
		break;
	default:
		return -EINVAL;
	}

	start = base + fl.l_start;
	if(fl.l_len < 0) {
		end   = start;
		start = start + fl.l_len;
	} else if(fl.l_len == 0) {
		end = -1;
	} else {
		end = start + fl.l_len;
		if(end < start) end = -1;
	}
	if(start < 0) return -EINVAL;

	flock_key_fill(&key, file->vnode);

	if(cmd == F_GETLK) {
		struct rlock_entry* conflict;
		intr_flags_t	    flags = spinlock_lock_irqsave(&rlock_lock);

		conflict = rlock_conflict(&key, proc->pid, fl.l_type, start, end);
		if(conflict == NULL) {
			fl.l_type = F_UNLCK;
		} else {
			fl.l_type   = (short)conflict->type;
			fl.l_whence = SEEK_SET;
			fl.l_start  = conflict->start;
			fl.l_len    = conflict->end == -1 ? 0 : conflict->end - conflict->start;
			fl.l_pid    = conflict->pid;
		}
		spinlock_unlock_irqrestore(&rlock_lock, flags);
		if(copyout(user, &fl, sizeof(fl)) != 0) return -EFAULT;
		return 0;
	}

	for(;;) {
		intr_flags_t flags = spinlock_lock_irqsave(&rlock_lock);

		count = rlock_own_count(&key, proc->pid, start, end);
		spinlock_unlock_irqrestore(&rlock_lock, flags);

		pool = malloc(sizeof(*pool) * (size_t)(count * 2 + 1));
		if(pool == NULL) return -ENOMEM;

		flags = spinlock_lock_irqsave(&rlock_lock);
		if(rlock_own_count(&key, proc->pid, start, end) > count) {
			spinlock_unlock_irqrestore(&rlock_lock, flags);
			free(pool);
			continue;
		}

		if(fl.l_type != F_UNLCK && rlock_conflict(&key, proc->pid, fl.l_type, start, end) != NULL) {
			if(cmd == F_SETLK) {
				spinlock_unlock_irqrestore(&rlock_lock, flags);
				free(pool);
				return -EAGAIN;
			}
			if(signal_pending_eintr(proc)) {
				spinlock_unlock_irqrestore(&rlock_lock, flags);
				free(pool);
				return -EINTR;
			}
			waiter_sleep(&rlock_wait, &rlock_lock, flags);
			spinlock_unlock_irqrestore(&rlock_lock, flags);
			free(pool);
			continue;
		}

		rlock_apply(&key, proc->pid, fl.l_type, start, end, pool);
		spinlock_unlock_irqrestore(&rlock_lock, flags);
		return 0;
	}
}

static int file_block_io(struct file* file, int read) {
	struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(file->dev));
	struct buf     b;

	memset(&b, 0, sizeof(b));
	b.dev	 = file->dev;
	b.blkno	 = file->cache_blkno;
	b.data	 = file->cache;
	b.bcount = FILE_BLOCK_SIZE;
	b.flags	 = read ? BUF_READ : BUF_WRITE;

	sw->strategy(&b);

	if(b.flags & BUF_ERROR) return b.error != 0 ? b.error : EIO;

	return 0;
}

static int file_block_flush(struct file* file) {
	int error;

	if(!file->cache_valid || !file->cache_dirty) return 0;

	error = file_block_io(file, 0);
	if(error != 0) return error;

	file->cache_dirty = 0;

	return 0;
}

static int file_block_fill(struct file* file, off_t blkno) {
	int error;

	if(file->cache_valid && file->cache_blkno == blkno) return 0;

	error = file_block_flush(file);
	if(error != 0) return error;

	file->cache_blkno = blkno;
	file->cache_valid = 0;

	error = file_block_io(file, 1);
	if(error != 0) return error;

	file->cache_valid = 1;

	return 0;
}

static void file_release(struct file* file) {
	if(file->ref != 0) return;

	flock_release_owner(file);

	if(file->pipe != NULL) {
		if((file->flags & 3) != O_WRONLY) pipe_detach(file->pipe, 1, file->fifo == NULL);
		if((file->flags & 3) != O_RDONLY) pipe_detach(file->pipe, 0, file->fifo == NULL);
		if(file->fifo != NULL) fifo_close_side(file->fifo, file->flags);
		if(file->vnode != NULL) vnode_put(file->vnode);
		free(file->path);
		free(file);
		return;
	}

	if(file->socket != NULL) {
		socket_close(file->socket);
		free(file);
		return;
	}

	if(file->vnode != NULL && file->vnode->type == VNODE_DIR) {
		/* nothing to close */
	} else if(file->is_block) {
		struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(file->dev));

		file_block_flush(file);

		if(sw != NULL && sw->close != NULL) sw->close(file->dev, file->flags, 0);
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(file->dev));

		if(sw != NULL && sw->close != NULL) sw->close(file->dev, file->flags, 0);
	}

	if(file->vnode != NULL) vnode_put(file->vnode);

	free(file->path);

	free(file);
}

static int file_fdalloc(struct file* file) {
	proc_t* proc = file_current();
	int	fd;
	int	limit = NFILE;

	if(proc == NULL) return -EMFILE;

	if(proc->rlimit[RLIMIT_NOFILE].rlim_cur < limit) limit = (int)proc->rlimit[RLIMIT_NOFILE].rlim_cur;

	for(fd = 0; fd < limit; fd++) {
		if(proc->files[fd] == NULL) {
			proc->files[fd]	   = file;
			proc->fd_flags[fd] = 0;
			return fd;
		}
	}

	return -EMFILE;
}

static int file_fd_available(void) {
	proc_t* proc = file_current();
	int	fd;
	int	limit = NFILE;

	if(proc == NULL) return 0;

	if(proc->rlimit[RLIMIT_NOFILE].rlim_cur < limit) limit = (int)proc->rlimit[RLIMIT_NOFILE].rlim_cur;

	for(fd = 0; fd < limit; fd++) {
		if(proc->files[fd] == NULL) return 1;
	}

	return 0;
}

static struct file* file_open_device(dev_t dev, int is_block, int flags, int* error) {
	struct file* file;
	int	     err;

	file = malloc(sizeof(*file));
	if(file == NULL) {
		*error = ENOMEM;
		return NULL;
	}

	memset(file, 0, sizeof(*file));
	file->dev      = dev;
	file->flags    = flags;
	file->is_block = is_block;
	file->ref      = 1;

	if(!is_block && dev == DEVICE_MAKE(CDEV_MAJOR_PTY, PTY_MINOR_PTMX)) {
		err = pty_open_ptmx(&file->dev);
	} else if(is_block) {
		struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(dev));

		err = (sw != NULL && sw->open != NULL) ? sw->open(dev, flags, 0) : ENXIO;
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(dev));

		err = (sw != NULL && sw->open != NULL) ? sw->open(dev, flags, 0) : ENXIO;
	}

	if(err != 0) {
		free(file);
		*error = err;
		return NULL;
	}

	return file;
}

void file_init(void) {
	file_std_valid = cdev_first_device(CDEV_MAJOR_TTY, &file_std_dev) == 0;

	spinlock_init(&fifo_lock);
	spinlock_init(&flock_lock);
	waiter_init(&flock_wait);
	spinlock_init(&rlock_lock);
	waiter_init(&rlock_wait);
}

static struct file* file_open_vnode(struct vnode* vnode, int flags, int* error) {
	struct file* file;

	if(vnode->type == VNODE_DIR || vnode->type == VNODE_REG) {
		if(vnode->type == VNODE_REG) {
			struct stat stat;
			int	    err;

			err = vnode_stat(vnode, &stat);
			if(err != 0) {
				*error = err;
				return NULL;
			}

			if((flags & 3) != O_WRONLY && !perm_allowed(proc_current(), &stat, PERM_READ, 0)) {
				*error = EACCES;
				return NULL;
			}

			if((flags & 3) != O_RDONLY && !perm_allowed(proc_current(), &stat, PERM_WRITE, 0)) {
				*error = EACCES;
				return NULL;
			}
		}

		if(vnode->type == VNODE_REG && (flags & 3) != O_RDONLY && (vnode->ops == NULL || vnode->ops->write == NULL)) {
			*error = EROFS;
			return NULL;
		}

		file = malloc(sizeof(*file));
		if(file == NULL) {
			*error = ENOMEM;
			return NULL;
		}

		memset(file, 0, sizeof(*file));
		file->flags = flags;
		file->ref   = 1;
		file->vnode = vnode;

		return file;
	}

	if(vnode->type == VNODE_FIFO) {
		struct stat	   stat;
		struct fifo_entry* entry;
		int		   err;

		err = vnode_stat(vnode, &stat);
		if(err != 0) {
			*error = err;
			return NULL;
		}
		if((flags & 3) != O_WRONLY && !perm_allowed(proc_current(), &stat, PERM_READ, 0)) {
			*error = EACCES;
			return NULL;
		}
		if((flags & 3) != O_RDONLY && !perm_allowed(proc_current(), &stat, PERM_WRITE, 0)) {
			*error = EACCES;
			return NULL;
		}

		if(!file_fd_available()) {
			*error = EMFILE;
			return NULL;
		}

		file = malloc(sizeof(*file));
		if(file == NULL) {
			*error = ENOMEM;
			return NULL;
		}

		entry = fifo_entry_get(vnode, stat.st_ino, error);
		if(entry == NULL) {
			free(file);
			return NULL;
		}

		err = fifo_open_wait(entry, flags);
		if(err != 0) {
			fifo_entry_drop(entry);
			free(file);
			*error = err;
			return NULL;
		}

		memset(file, 0, sizeof(*file));
		file->flags = flags;
		file->ref   = 1;
		file->vnode = vnode;
		file->pipe  = entry->pipe;
		file->fifo  = entry;
		if((flags & 3) != O_WRONLY) pipe_attach(entry->pipe, 1);
		if((flags & 3) != O_RDONLY) pipe_attach(entry->pipe, 0);
		return file;
	}

	if(vnode->type != VNODE_CHR && vnode->type != VNODE_BLK) {
		*error = ENXIO;
		return NULL;
	}

	{
		struct stat stat;
		int	    err;

		err = vnode_stat(vnode, &stat);
		if(err != 0) {
			*error = err;
			return NULL;
		}
		if((flags & 3) != O_WRONLY && !perm_allowed(proc_current(), &stat, PERM_READ, 0)) {
			*error = EACCES;
			return NULL;
		}
		if((flags & 3) != O_RDONLY && !perm_allowed(proc_current(), &stat, PERM_WRITE, 0)) {
			*error = EACCES;
			return NULL;
		}
	}

	file = file_open_device(vnode->rdev, vnode->type == VNODE_BLK, flags, error);
	if(file == NULL) return NULL;

	file->vnode = vnode;

	return file;
}

static int file_check_dir_write(struct vnode* dir) {
	struct stat stat;
	int	    error;

	error = vnode_stat(dir, &stat);
	if(error != 0) return error;

	if(!perm_allowed(proc_current(), &stat, PERM_WRITE, 0)) return EACCES;

	return 0;
}

int sys_open(const char* path, int flags, mode_t mode) {
	char	      name[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* vnode;
	struct vnode* dir;
	struct file*  file;
	proc_t*	      proc;
	int	      error;
	int	      fd;
	int	      cloexec;

	if((flags & 3) == 3) return -EINVAL;

	cloexec = (flags & O_CLOEXEC) != 0;
	flags &= ~(O_CLOEXEC | O_NOCTTY);

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_flags(name, &vnode, (flags & O_NOFOLLOW) ? VFS_NOFOLLOW : 0);
	if(error == 0 && (flags & O_NOFOLLOW) && vnode->type == VNODE_LNK) {
		vnode_put(vnode);
		return -ELOOP;
	}
	if(error == 0 && (flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL)) {
		vnode_put(vnode);
		return -EEXIST;
	}

	if(error == ENOENT && (flags & O_CREAT)) {
		error = vfs_lookup_parent(name, &dir, base, sizeof(base));
		if(error != 0) return -error;

		if(dir->ops == NULL || dir->ops->create == NULL) {
			vnode_put(dir);
			return -EROFS;
		}

		error = file_check_dir_write(dir);
		if(error != 0) {
			vnode_put(dir);
			return -error;
		}

		proc = proc_current();
		if(proc != NULL) mode &= ~proc->umask;

		error = dir->ops->create(dir, base, mode, &vnode);

		vnode_put(dir);

		if(error != 0) return -error;
	} else if(error != 0) {
		return -error;
	}

	if((flags & O_TRUNC) && vnode->type == VNODE_REG && (flags & 3) != O_RDONLY) {
		if(vnode->ops == NULL || vnode->ops->truncate == NULL) {
			vnode_put(vnode);
			return -EROFS;
		}

		error = vnode->ops->truncate(vnode, 0);
		if(error != 0) {
			vnode_put(vnode);
			return -error;
		}
	}

	file = file_open_vnode(vnode, flags, &error);
	if(file == NULL) {
		vnode_put(vnode);
		return -error;
	}

	if(vnode->type == VNODE_DIR) {
		char* canon = malloc(256);

		if(canon != NULL) {
			if(canon_global(name, canon, 256) == 0) {
				file->path = malloc(strlen(canon) + 1);
				if(file->path != NULL) strcpy(file->path, canon);
			}

			free(canon);
		}
	}

	fd = file_fdalloc(file);
	if(fd < 0) {
		file->ref = 0;
		file_release(file);
		return fd;
	}

	if(cloexec) {
		proc = proc_current();
		if(proc != NULL) proc->fd_flags[fd] = FD_CLOEXEC;
	}

	return fd;
}

int sys_close(int fd) {
	proc_t*	     proc = file_current();
	struct file* file;

	if(proc == NULL) return -EBADF;
	if(fd < 0 || fd >= NFILE) return -EBADF;

	file = proc->files[fd];
	if(file == NULL) return -EBADF;

	proc->files[fd]	   = NULL;
	proc->fd_flags[fd] = 0;

	rlock_close(proc, file);
	file_put(file);
	file_release(file);

	return 0;
}

int sys_dup2(int oldfd, int newfd) {
	proc_t*	     proc = file_current();
	struct file* file;
	struct file* old;

	if(proc == NULL) return -EBADF;
	if(oldfd < 0 || oldfd >= NFILE) return -EBADF;
	if(newfd < 0 || newfd >= NFILE) return -EBADF;

	file = proc->files[oldfd];
	if(file == NULL) return -EBADF;

	if(oldfd == newfd) return newfd;

	old = proc->files[newfd];
	if(old != NULL) {
		proc->files[newfd] = NULL;

		rlock_close(proc, old);
		file_put(old);
		file_release(old);
	}

	proc->files[newfd]    = file;
	proc->fd_flags[newfd] = 0;
	file->ref++;

	return newfd;
}

#define FILE_STATUS_FLAGS (O_NONBLOCK | O_APPEND)
#define FILE_GETFL_MASK	  (0x03 | FILE_STATUS_FLAGS)

int sys_fcntl(int fd, int cmd, int arg) {
	proc_t*	     proc = file_current();
	struct file* file;
	int	     newfd;

	if(proc == NULL) return -EBADF;

	switch(cmd) {
	case F_GETFD:
		if(fd < 0 || fd >= NFILE) return -EBADF;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;

		return (proc->fd_flags[fd] & FD_CLOEXEC) != 0 ? FD_CLOEXEC : 0;
	case F_SETFD:
		if(fd < 0 || fd >= NFILE) return -EBADF;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;

		proc->fd_flags[fd] = (arg & FD_CLOEXEC) != 0 ? FD_CLOEXEC : 0;

		return 0;
	case F_GETFL:
		if(fd < 0 || fd >= NFILE) return -EBADF;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;

		return file->flags & FILE_GETFL_MASK;
	case F_SETFL:
		if(fd < 0 || fd >= NFILE) return -EBADF;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;

		file->flags = (file->flags & ~FILE_STATUS_FLAGS) | (arg & FILE_STATUS_FLAGS);

		return 0;
	case F_DUPFD:
		if(fd < 0 || fd >= NFILE) return -EBADF;
		if(arg < 0 || arg >= NFILE) return -EINVAL;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;

		for(newfd = arg; newfd < NFILE; newfd++) {
			if(proc->files[newfd] == NULL) {
				proc->files[newfd]    = file;
				proc->fd_flags[newfd] = 0;
				file->ref++;
				return newfd;
			}
		}

		return -EMFILE;
	case F_GETLK:
	case F_SETLK:
	case F_SETLKW:
		if(fd < 0 || fd >= NFILE) return -EBADF;

		file = proc->files[fd];
		if(file == NULL) return -EBADF;
		if(file->vnode == NULL ||
		   (file->vnode->type != VNODE_REG && file->vnode->type != VNODE_DIR)) return -EOPNOTSUPP;

		return sys_fcntl_lock(proc, file, cmd, (struct flock*)arg);
	default:
		return -EINVAL;
	}
}

int sys_flock(int fd, int how) {
	struct file*	     file;
	struct flock_key     key;
	struct flock_entry*  fresh;
	struct flock_entry** link;
	struct flock_entry*  own;
	proc_t*		     proc;
	intr_flags_t	     flags;
	int		     type;
	int		     nonblock;

	file = file_get(fd);
	if(file == NULL) return -EBADF;

	if(file->vnode == NULL ||
	   (file->vnode->type != VNODE_REG && file->vnode->type != VNODE_DIR)) {
		file_put(file);
		return -EOPNOTSUPP;
	}

	flock_key_fill(&key, file->vnode);

	if(how & LOCK_UN) {
		flags = spinlock_lock_irqsave(&flock_lock);
		link  = flock_find(&key, file);
		if(link != NULL) {
			flock_remove(link);
			waiter_wakeup(&flock_wait);
		}
		spinlock_unlock_irqrestore(&flock_lock, flags);
		file_put(file);
		return 0;
	}

	if(how & LOCK_EX) type = LOCK_EX;
	else if(how & LOCK_SH)
		type = LOCK_SH;
	else {
		file_put(file);
		return -EBADF;
	}

	fresh = malloc(sizeof(*fresh));
	if(fresh == NULL) {
		file_put(file);
		return -ENOMEM;
	}

	nonblock = (how & LOCK_NB) != 0;
	proc	 = proc_current();

	flags = spinlock_lock_irqsave(&flock_lock);

	for(;;) {
		own  = NULL;
		link = flock_find(&key, file);
		if(link != NULL) own = *link;

		if(!flock_conflict(&key, file, type)) {
			if(own != NULL) {
				int oldtype = own->type;

				own->type = type;

				if(oldtype == LOCK_EX && type == LOCK_SH) waiter_wakeup(&flock_wait);
			} else {
				fresh->key   = key;
				fresh->owner = file;
				fresh->type  = type;
				fresh->next  = flock_list;
				flock_list   = fresh;
				fresh	     = NULL;
			}

			spinlock_unlock_irqrestore(&flock_lock, flags);
			if(fresh != NULL) free(fresh);
			file_put(file);
			return 0;
		}

		if(nonblock) {
			spinlock_unlock_irqrestore(&flock_lock, flags);
			free(fresh);
			file_put(file);
			return -EWOULDBLOCK;
		}

		if(type == LOCK_EX && own != NULL && own->type == LOCK_SH) {
			flock_remove(link);
			waiter_wakeup(&flock_wait);
		}

		if(signal_pending_eintr(proc)) {
			spinlock_unlock_irqrestore(&flock_lock, flags);
			free(fresh);
			file_put(file);
			return -EINTR;
		}

		waiter_sleep(&flock_wait, &flock_lock, flags);
	}
}

void file_close_proc(proc_t* proc) {
	int fd;

	if(proc == NULL) return;
	if(!proc->files_inited) return;

	for(fd = 0; fd < NFILE; fd++) {
		struct file* file = proc->files[fd];

		if(file == NULL) continue;

		proc->files[fd]	   = NULL;
		proc->fd_flags[fd] = 0;

		rlock_close(proc, file);
		file_put(file);
		file_release(file);
	}

	proc->files_inited = 0;
}

void file_close_cloexec(proc_t* proc) {
	int fd;

	if(proc == NULL) return;
	if(!proc->files_inited) return;

	for(fd = 0; fd < NFILE; fd++) {
		struct file* file = proc->files[fd];

		if(file == NULL) continue;
		if((proc->fd_flags[fd] & FD_CLOEXEC) == 0) continue;

		proc->files[fd]	   = NULL;
		proc->fd_flags[fd] = 0;

		rlock_close(proc, file);
		file_put(file);
		file_release(file);
	}
}

void file_fork_proc(proc_t* parent, proc_t* child) {
	int fd;

	child->files_inited = parent->files_inited;

	if(!parent->files_inited) return;

	for(fd = 0; fd < NFILE; fd++) {
		struct file* file = parent->files[fd];

		child->files[fd]    = file;
		child->fd_flags[fd] = parent->fd_flags[fd];

		if(file != NULL) file->ref++;
	}
}

static struct file* file_alloc_pipe(pipe_t* pipe, int flags) {
	struct file* file = malloc(sizeof(*file));

	if(file == NULL) return NULL;

	memset(file, 0, sizeof(*file));

	file->flags = flags;
	file->ref   = 1;
	file->pipe  = pipe;

	return file;
}

int sys_pipe(int* fds) {
	pipe_t*	     pipe;
	struct file* rfile;
	struct file* wfile;
	proc_t*	     proc;
	int	     fds_k[2];
	int	     error;

	error = pipe_create(&pipe);
	if(error != 0) return -error;

	rfile = file_alloc_pipe(pipe, O_RDONLY);
	if(rfile == NULL) {
		free(pipe);
		return -ENOMEM;
	}
	pipe_attach(pipe, 1);

	wfile = file_alloc_pipe(pipe, O_WRONLY);
	if(wfile == NULL) {
		rfile->ref = 0;
		file_release(rfile);
		return -ENOMEM;
	}
	pipe_attach(pipe, 0);

	fds_k[0] = file_fdalloc(rfile);
	if(fds_k[0] < 0) {
		error	   = fds_k[0];
		rfile->ref = 0;
		file_release(rfile);
		wfile->ref = 0;
		file_release(wfile);
		return error;
	}

	fds_k[1] = file_fdalloc(wfile);
	if(fds_k[1] < 0) {
		error		      = fds_k[1];
		proc		      = file_current();
		proc->files[fds_k[0]] = NULL;
		rfile->ref	      = 0;
		file_release(rfile);
		wfile->ref = 0;
		file_release(wfile);
		return error;
	}

	error = copyout(fds, fds_k, sizeof(fds_k));
	if(error != 0) {
		proc		      = file_current();
		proc->files[fds_k[0]] = NULL;
		proc->files[fds_k[1]] = NULL;
		rfile->ref	      = 0;
		file_release(rfile);
		wfile->ref = 0;
		file_release(wfile);
		return -error;
	}

	return 0;
}

int file_poll(int fd, int events, int* ready) {
	struct file* file = file_get(fd);

	*ready = 0;

	if(file == NULL) return EBADF;

	if(file->socket != NULL) {
		*ready = file->socket->ops->poll(file->socket, events);
	} else if(file->pipe != NULL) {
		if((file->flags & 3) == O_RDWR) {
			*ready = pipe_poll(file->pipe, 1, events) | pipe_poll(file->pipe, 0, events);
		} else {
			*ready = pipe_poll(file->pipe, (file->flags & 3) == O_RDONLY, events);
		}
	} else if(file->vnode != NULL && (file->vnode->type == VNODE_REG || file->vnode->type == VNODE_DIR)) {
		*ready = events;
	} else if(file->is_block) {
		*ready = events;
	} else if(DEVICE_MAJOR(file->dev) == CDEV_MAJOR_TTY) {
		struct tty* tty = ttydev_find(file->dev);

		*ready = tty != NULL ? tty_poll(tty, events) : events;
	} else if(DEVICE_MAJOR(file->dev) == CDEV_MAJOR_KLOG) {
		*ready = klog_poll(events, (unsigned int)file->offset);
	} else if((DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTY || DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTYSLAVE)) {
		*ready = pty_poll(file->dev, events);
	} else if(!file->is_block && cdev_lookup(DEVICE_MAJOR(file->dev)) != NULL && cdev_lookup(DEVICE_MAJOR(file->dev))->poll != NULL) {
		*ready = cdev_lookup(DEVICE_MAJOR(file->dev))->poll(file->dev, events);
	} else {
		*ready = events;
	}

	file_put(file);

	return 0;
}

struct selinfo* file_selinfo(int fd, int write) {
	struct file*	file = file_get(fd);
	struct selinfo* si   = NULL;

	if(file == NULL) return NULL;

	if(file->socket != NULL) {
		si = file->socket->ops->selinfo(file->socket, write);
	} else if(file->pipe != NULL) {
		si = pipe_selinfo(file->pipe, write);
	} else if(!file->is_block && DEVICE_MAJOR(file->dev) == CDEV_MAJOR_TTY) {
		struct tty* tty = ttydev_find(file->dev);

		if(tty != NULL) si = write ? &tty->sel_write : &tty->sel_read;
	} else if(!file->is_block && DEVICE_MAJOR(file->dev) == CDEV_MAJOR_KLOG) {
		if(!write) si = klog_selinfo();
	} else if(!file->is_block && (DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTY || DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTYSLAVE)) {
		si = pty_selinfo(file->dev, write);
	} else if(!file->is_block && cdev_lookup(DEVICE_MAJOR(file->dev)) != NULL && cdev_lookup(DEVICE_MAJOR(file->dev))->selinfo != NULL) {
		si = cdev_lookup(DEVICE_MAJOR(file->dev))->selinfo(file->dev, write);
	}

	file_put(file);

	return si;
}

static int file_read_msg(struct file* file, struct iovec* iov, int iovcnt, int flags, struct sockaddr* addr, int* addrlen, int* msgflags) {
	size_t total;
	int    result;
	int    i;

	if(file->vnode != NULL && file->vnode->type == VNODE_DIR) return -EISDIR;

	if((file->flags & 3) == O_WRONLY) return -EBADF;

	total = 0;

	for(i = 0; i < iovcnt; i++) total += iov[i].iov_len;

	if(total == 0 && !(file->socket != NULL && file->socket->type == SOCK_DGRAM)) return 0;

	if(file->socket != NULL) {
		struct uio uio;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, 0, UIO_READ, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = file->socket->ops->recv(file->socket, &uio, (file->flags & O_NONBLOCK) != 0, flags, addr, addrlen, msgflags);

		result = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->pipe != NULL) {
		struct uio uio;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_READ, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = pipe_read(file->pipe, &uio, (file->flags & O_NONBLOCK) != 0);

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->vnode != NULL && file->vnode->type == VNODE_REG) {
		struct uio uio;
		int	   error;

		if(file->vnode->ops == NULL || file->vnode->ops->read == NULL) {
			return -ENXIO;
		}

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_READ, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = file->vnode->ops->read(file->vnode, &uio);

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->is_block) {
		struct uio uio;
		off_t	   size;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_READ, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		if(file_device_size(file, &size) == 0 && uio.uio_offset >= size) {
			return 0;
		}

		while(uio.uio_resid > 0) {
			off_t  blkno = uio.uio_offset / FILE_BLOCK_SIZE;
			size_t off   = (size_t)(uio.uio_offset % FILE_BLOCK_SIZE);
			size_t n     = FILE_BLOCK_SIZE - off;

			if(n > uio.uio_resid) n = uio.uio_resid;

			error = file_block_fill(file, blkno);
			if(error != 0) break;

			error = uiomove(file->cache + off, n, &uio);
			if(error != 0) break;
		}

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(file->dev));
		struct uio     uio;
		int	       error;

		if(sw == NULL || sw->read == NULL) {
			return -ENXIO;
		}

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_READ, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = sw->read(file->dev, &uio, file->flags & O_NONBLOCK);
		if(error != 0) {
			return -error;
		}

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);
	}

	return result;
}

static int file_write_msg(struct file* file, struct iovec* iov, int iovcnt, int flags, const struct sockaddr* addr, int addrlen) {
	size_t total;
	int    result;
	int    i;

	if(file->vnode != NULL && file->vnode->type == VNODE_DIR) return -EISDIR;

	if((file->flags & 3) == O_RDONLY) return -EBADF;

	total = 0;

	for(i = 0; i < iovcnt; i++) total += iov[i].iov_len;

	if(total == 0 && !(file->socket != NULL && file->socket->type == SOCK_DGRAM)) return 0;

	if(file->socket != NULL) {
		struct uio uio;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, 0, UIO_WRITE, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = file->socket->ops->send(file->socket, &uio, (file->flags & O_NONBLOCK) != 0, flags, addr, addrlen);

		result = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->pipe != NULL) {
		struct uio uio;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_WRITE, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = pipe_write(file->pipe, &uio, (file->flags & O_NONBLOCK) != 0);

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->vnode != NULL && file->vnode->type == VNODE_REG) {
		struct uio uio;
		int	   error;

		if(file->vnode->ops == NULL || file->vnode->ops->write == NULL) {
			return -EROFS;
		}

		if(file->flags & O_APPEND) {
			off_t size;

			if(file->vnode->ops->size != NULL && file->vnode->ops->size(file->vnode, &size) == 0) file->offset = size;
		}

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_WRITE, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = file->vnode->ops->write(file->vnode, &uio);

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;

		return result;
	}

	if(file->is_block) {
		struct uio uio;
		int	   error;

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_WRITE, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		if(file_device_readonly(file)) {
			return -EROFS;
		}

		while(uio.uio_resid > 0) {
			off_t  blkno = uio.uio_offset / FILE_BLOCK_SIZE;
			size_t off   = (size_t)(uio.uio_offset % FILE_BLOCK_SIZE);
			size_t n     = FILE_BLOCK_SIZE - off;
			size_t before;

			if(n > uio.uio_resid) n = uio.uio_resid;

			error = file_block_fill(file, blkno);
			if(error != 0) break;

			before = uio.uio_resid;

			error = uiomove(file->cache + off, n, &uio);

			if(uio.uio_resid < before) file->cache_dirty = 1;

			if(error != 0) break;
		}

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);

		if(result == 0 && error != 0) result = -error;
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(file->dev));
		struct uio     uio;
		int	       error;

		if(sw == NULL || sw->write == NULL) {
			return -ENXIO;
		}

		error = uio_init(&uio, iov, iovcnt, file->offset, UIO_WRITE, UIO_USERSPACE);
		if(error != 0) {
			return -error;
		}

		error = sw->write(file->dev, &uio, file->flags & O_NONBLOCK);
		if(error != 0) {
			return -error;
		}

		file->offset = uio.uio_offset;
		result	     = (int)(total - uio.uio_resid);
	}

	return result;
}

static int file_read(struct file* file, struct iovec* iov, int iovcnt) {
	return file_read_msg(file, iov, iovcnt, 0, NULL, NULL, NULL);
}

static int file_write(struct file* file, struct iovec* iov, int iovcnt) {
	return file_write_msg(file, iov, iovcnt, 0, NULL, 0);
}

int sys_read(int fd, void* buffer, size_t count) {
	struct file* file = file_get(fd);
	struct iovec iov;
	int	     result;

	if(file == NULL) return -EBADF;

	iov.iov_base = buffer;
	iov.iov_len  = count;

	result = file_read(file, &iov, 1);

	file_put(file);

	return result;
}

int sys_write(int fd, const void* buffer, size_t count) {
	struct file* file = file_get(fd);
	struct iovec iov;
	int	     result;

	if(file == NULL) return -EBADF;

	iov.iov_base = (void*)buffer;
	iov.iov_len  = count;

	result = file_write(file, &iov, 1);

	file_put(file);

	return result;
}

static int file_copy_iov(struct iovec** result, const struct iovec* uiov, int iovcnt) {
	struct iovec* iov;
	size_t	      total;
	int	      error;
	int	      i;

	*result = NULL;

	if(iovcnt == 0) return 0;

	iov = malloc(sizeof(*iov) * (size_t)iovcnt);

	if(iov == NULL) return ENOMEM;

	error = copyin(iov, uiov, sizeof(*iov) * (size_t)iovcnt);

	if(error != 0) {
		free(iov);
		return error;
	}

	total = 0;

	for(i = 0; i < iovcnt; i++) {
		if(iov[i].iov_len > (size_t)INT_MAX - total) {
			free(iov);
			return EINVAL;
		}

		total += iov[i].iov_len;
	}

	*result = iov;

	return 0;
}

int sys_readv(int fd, const struct iovec* uiov, int iovcnt) {
	struct file*  file;
	struct iovec* iov;
	int	      result;
	int	      error;

	if(iovcnt < 0 || iovcnt > IOV_MAX) return -EINVAL;

	error = file_copy_iov(&iov, uiov, iovcnt);

	if(error != 0) return -error;

	file = file_get(fd);

	if(file == NULL) {
		free(iov);
		return -EBADF;
	}

	result = file_read(file, iov, iovcnt);

	file_put(file);

	free(iov);

	return result;
}

int sys_writev(int fd, const struct iovec* uiov, int iovcnt) {
	struct file*  file;
	struct iovec* iov;
	int	      result;
	int	      error;

	if(iovcnt < 0 || iovcnt > IOV_MAX) return -EINVAL;

	error = file_copy_iov(&iov, uiov, iovcnt);

	if(error != 0) return -error;

	file = file_get(fd);

	if(file == NULL) {
		free(iov);
		return -EBADF;
	}

	result = file_write(file, iov, iovcnt);

	file_put(file);

	free(iov);

	return result;
}

static struct file* file_alloc_socket(struct socket* so) {
	struct file* file = malloc(sizeof(*file));

	if(file == NULL) return NULL;

	memset(file, 0, sizeof(*file));

	file->flags  = O_RDWR;
	file->ref    = 1;
	file->socket = so;

	return file;
}

static int file_socket_fd(struct socket* so) {
	struct file* file = file_alloc_socket(so);
	int	     fd;

	if(file == NULL) {
		socket_close(so);
		return -ENOMEM;
	}

	fd = file_fdalloc(file);
	if(fd < 0) {
		file->ref = 0;
		file_release(file);
		return fd;
	}

	return fd;
}

static struct socket* file_get_socket(int fd, struct file** filep, int* error) {
	struct file* file = file_get(fd);

	*filep = file;

	if(file == NULL) {
		*error = EBADF;
		return NULL;
	}

	if(file->socket == NULL) {
		file_put(file);
		*filep = NULL;
		*error = ENOTSOCK;
		return NULL;
	}

	*error = 0;

	return file->socket;
}

#define SOCKADDR_MAX 128

static int file_copy_sockaddr(const struct sockaddr* addr, int len, char* buf, int* copied) {
	int n = len;
	int error;

	if(len < 0) return EINVAL;
	if(n > SOCKADDR_MAX) n = SOCKADDR_MAX;

	memset(buf, 0, SOCKADDR_MAX);

	error = copyin(buf, addr, (size_t)n);
	if(error != 0) return error;

	*copied = n;

	return 0;
}

int sys_socket(int domain, int type, int protocol) {
	struct socket* so;
	int	       error = socket_create(domain, type, protocol, &so);

	if(error != 0) return -error;

	return file_socket_fd(so);
}

int sys_bind(int fd, const struct sockaddr* addr, int len) {
	struct file*   file;
	struct socket* so;
	char	       buf[SOCKADDR_MAX];
	int	       copied;
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = file_copy_sockaddr(addr, len, buf, &copied);
	if(error == 0) error = so->ops->bind(so, (const struct sockaddr*)buf, copied);

	file_put(file);

	return -error;
}

int sys_listen(int fd, int backlog) {
	struct file*   file;
	struct socket* so;
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = so->ops->listen(so, backlog);

	file_put(file);

	return -error;
}

int sys_connect(int fd, const struct sockaddr* addr, int len) {
	struct file*   file;
	struct socket* so;
	char	       buf[SOCKADDR_MAX];
	int	       copied;
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = file_copy_sockaddr(addr, len, buf, &copied);
	if(error == 0) error = so->ops->connect(so, (const struct sockaddr*)buf, copied, (file->flags & O_NONBLOCK) != 0);

	file_put(file);

	return -error;
}

int sys_accept(int fd, struct sockaddr* addr, int* len) {
	struct file*   file;
	struct socket* so;
	struct socket* newso;
	char	       buf[SOCKADDR_MAX];
	int	       userlen = 0;
	int	       error;
	int	       newfd;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	if(addr != NULL) {
		if(len == NULL) {
			file_put(file);
			return -EINVAL;
		}

		error = copyin(&userlen, len, sizeof(userlen));
		if(error != 0) {
			file_put(file);
			return -error;
		}

		if(userlen < 0) {
			file_put(file);
			return -EINVAL;
		}
	}

	error = so->ops->accept(so, &newso, (file->flags & O_NONBLOCK) != 0);

	file_put(file);

	if(error != 0) return -error;

	/* peer name before the fd is published: another thread
	 * could close the new fd and free newso under us */
	{
		int fulllen = SOCKADDR_MAX;
		int have    = 0;

		if(addr != NULL &&
		   newso->ops->sockname(newso, (struct sockaddr*)buf, &fulllen, 1) == 0)
			have = 1;

		newfd = file_socket_fd(newso);
		if(newfd < 0) return newfd;

		if(have) {
			int n = userlen < fulllen ? userlen : fulllen;

			copyout(addr, buf, (size_t)n);
			copyout(len, &fulllen, sizeof(fulllen));
		}
	}

	return newfd;
}

int sys_socketpair(int domain, int type, int protocol, int* sv) {
	struct socket* so1;
	struct socket* so2;
	int	       fds[2];
	int	       error;

	error = socket_create(domain, type, protocol, &so1);
	if(error != 0) return -error;

	error = socket_create(domain, type, protocol, &so2);
	if(error != 0) {
		socket_close(so1);
		return -error;
	}

	error = so1->ops->socketpair(so1, so2);
	if(error != 0) {
		socket_close(so1);
		socket_close(so2);
		return -error;
	}

	fds[0] = file_socket_fd(so1);
	if(fds[0] < 0) {
		socket_close(so2);
		return fds[0];
	}

	fds[1] = file_socket_fd(so2);
	if(fds[1] < 0) {
		sys_close(fds[0]);
		return fds[1];
	}

	error = copyout(sv, fds, sizeof(fds));
	if(error != 0) {
		sys_close(fds[0]);
		sys_close(fds[1]);
		return -error;
	}

	return 0;
}

int sys_shutdown(int fd, int how) {
	struct file*   file;
	struct socket* so;
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = so->ops->shutdown(so, how);

	file_put(file);

	return -error;
}

static int sys_sockname(int fd, struct sockaddr* addr, int* len, int peer) {
	struct file*   file;
	struct socket* so;
	char	       buf[SOCKADDR_MAX];
	int	       userlen;
	int	       fulllen = SOCKADDR_MAX;
	int	       error;
	int	       n;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = copyin(&userlen, len, sizeof(userlen));
	if(error == 0 && userlen < 0) error = EINVAL;
	if(error == 0) error = so->ops->sockname(so, (struct sockaddr*)buf, &fulllen, peer);

	file_put(file);

	if(error != 0) return -error;

	n = userlen < fulllen ? userlen : fulllen;

	error = copyout(addr, buf, (size_t)n);
	if(error != 0) return -error;

	error = copyout(len, &fulllen, sizeof(fulllen));
	if(error != 0) return -error;

	return 0;
}

int sys_getsockname(int fd, struct sockaddr* addr, int* len) {
	return sys_sockname(fd, addr, len, 0);
}

int sys_getpeername(int fd, struct sockaddr* addr, int* len) {
	return sys_sockname(fd, addr, len, 1);
}

int sys_setsockopt(int fd, int level, int name, const void* val, int len) {
	struct file*   file;
	struct socket* so;
	char	       buf[64];
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;
	if(len < 0 || len > (int)sizeof(buf)) {
		file_put(file);
		return -EINVAL;
	}
	error = copyin(buf, val, (size_t)len);
	if(error == 0) error = so->ops->sockopt(so, level, name, buf, &len, 1);
	file_put(file);
	return -error;
}

int sys_getsockopt(int fd, int level, int name, void* val, int* len) {
	struct file*   file;
	struct socket* so;
	char	       buf[64];
	int	       userlen;
	int	       error;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;
	error = copyin(&userlen, len, sizeof(userlen));
	if(error == 0 && (userlen < 0 || userlen > (int)sizeof(buf))) error = EINVAL;
	if(error == 0) {
		int n = userlen;

		error = so->ops->sockopt(so, level, name, buf, &n, 0);
		if(error == 0) {
			int c = userlen < n ? userlen : n;

			error = copyout(val, buf, (size_t)c);
			if(error == 0) error = copyout(len, &n, sizeof(n));
		}
	}
	file_put(file);
	return -error;
}

int sys_send(int fd, const void* buf, size_t len, int flags) {
	struct file*   file;
	struct socket* so;
	struct iovec   iov;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	iov.iov_base = (void*)buf;
	iov.iov_len  = len;

	result = file_write_msg(file, &iov, 1, flags, NULL, 0);

	file_put(file);

	return result;
}

int sys_recv(int fd, void* buf, size_t len, int flags) {
	struct file*   file;
	struct socket* so;
	struct iovec   iov;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	iov.iov_base = buf;
	iov.iov_len  = len;

	result = file_read_msg(file, &iov, 1, flags, NULL, NULL, NULL);

	file_put(file);

	return result;
}

int sys_sendmsg(int fd, const struct msghdr* msg, int flags) {
	struct file*   file;
	struct socket* so;
	struct msghdr  hdr;
	struct iovec*  iov;
	char	       addrbuf[SOCKADDR_MAX];
	int	       copied = 0;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = copyin(&hdr, msg, sizeof(hdr));
	if(error != 0) {
		file_put(file);
		return -error;
	}

	if(hdr.msg_control != NULL || hdr.msg_controllen != 0) {
		file_put(file);
		return -EOPNOTSUPP;
	}

	if(hdr.msg_iovlen < 0 || hdr.msg_iovlen > IOV_MAX) {
		file_put(file);
		return -EINVAL;
	}

	error = file_copy_iov(&iov, hdr.msg_iov, hdr.msg_iovlen);
	if(error != 0) {
		file_put(file);
		return -error;
	}

	if(hdr.msg_name != NULL) {
		error = file_copy_sockaddr((const struct sockaddr*)hdr.msg_name, (int)hdr.msg_namelen, addrbuf, &copied);
		if(error != 0) {
			free(iov);
			file_put(file);
			return -error;
		}
	}

	result = file_write_msg(file, iov, hdr.msg_iovlen, flags, hdr.msg_name != NULL ? (const struct sockaddr*)addrbuf : NULL, copied);

	free(iov);
	file_put(file);

	return result;
}

int sys_recvmsg(int fd, struct msghdr* msg, int flags) {
	struct file*   file;
	struct socket* so;
	struct msghdr  hdr;
	struct iovec*  iov;
	char	       addrbuf[SOCKADDR_MAX];
	int	       addrlen	= 0;
	int	       msgflags = 0;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	error = copyin(&hdr, msg, sizeof(hdr));
	if(error != 0) {
		file_put(file);
		return -error;
	}

	if(hdr.msg_control != NULL || hdr.msg_controllen != 0) {
		file_put(file);
		return -EOPNOTSUPP;
	}

	if(hdr.msg_iovlen < 0 || hdr.msg_iovlen > IOV_MAX) {
		file_put(file);
		return -EINVAL;
	}

	error = file_copy_iov(&iov, hdr.msg_iov, hdr.msg_iovlen);
	if(error != 0) {
		file_put(file);
		return -error;
	}

	if(hdr.msg_name != NULL) {
		addrlen = (int)hdr.msg_namelen;
		if(addrlen < 0) {
			free(iov);
			file_put(file);
			return -EINVAL;
		}
		if(addrlen > SOCKADDR_MAX) addrlen = SOCKADDR_MAX;
	}

	result = file_read_msg(file, iov, hdr.msg_iovlen, flags, hdr.msg_name != NULL ? (struct sockaddr*)addrbuf : NULL, hdr.msg_name != NULL ? &addrlen : NULL, &msgflags);

	free(iov);
	file_put(file);

	if(result < 0) return result;

	if(hdr.msg_name != NULL) {
		int n = addrlen < (int)hdr.msg_namelen ? addrlen : (int)hdr.msg_namelen;

		if(n > 0) {
			error = copyout(hdr.msg_name, addrbuf, (size_t)n);
			if(error != 0) return -error;
		}
	}

	hdr.msg_namelen	   = (socklen_t)addrlen;
	hdr.msg_controllen = 0;
	hdr.msg_flags	   = msgflags;

	error = copyout(msg, &hdr, sizeof(hdr));
	if(error != 0) return -error;

	return result;
}

int sys_sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, int addrlen) {
	struct file*   file;
	struct socket* so;
	struct iovec   iov;
	char	       addrbuf[SOCKADDR_MAX];
	int	       copied = 0;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	if(addr != NULL) {
		error = file_copy_sockaddr(addr, addrlen, addrbuf, &copied);
		if(error != 0) {
			file_put(file);
			return -error;
		}
	}

	iov.iov_base = (void*)buf;
	iov.iov_len  = len;

	result = file_write_msg(file, &iov, 1, flags, addr != NULL ? (const struct sockaddr*)addrbuf : NULL, copied);

	file_put(file);

	return result;
}

int sys_recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, int* addrlen) {
	struct file*   file;
	struct socket* so;
	struct iovec   iov;
	char	       addrbuf[SOCKADDR_MAX];
	int	       userlen = 0;
	int	       fulllen = 0;
	int	       error;
	int	       result;

	so = file_get_socket(fd, &file, &error);
	if(so == NULL) return -error;

	if(addr != NULL) {
		error = copyin(&userlen, addrlen, sizeof(userlen));
		if(error == 0 && userlen < 0) error = EINVAL;
		if(error != 0) {
			file_put(file);
			return -error;
		}
		fulllen = SOCKADDR_MAX;
	}

	iov.iov_base = buf;
	iov.iov_len  = len;

	result = file_read_msg(file, &iov, 1, flags, addr != NULL ? (struct sockaddr*)addrbuf : NULL, addr != NULL ? &fulllen : NULL, NULL);

	file_put(file);

	if(result < 0) return result;

	if(addr != NULL) {
		int n = userlen < fulllen ? userlen : fulllen;

		if(n > 0) {
			error = copyout(addr, addrbuf, (size_t)n);
			if(error != 0) return -error;
		}

		error = copyout(addrlen, &fulllen, sizeof(fulllen));
		if(error != 0) return -error;
	}

	return result;
}

static int file_device_size(struct file* file, off_t* size) {
	if(file->vnode != NULL && file->vnode->type == VNODE_REG) {
		if(file->vnode->ops == NULL || file->vnode->ops->size == NULL) return ENOTTY;

		return file->vnode->ops->size(file->vnode, size);
	}

	if(file->is_block) {
		struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(file->dev));

		if(sw == NULL || sw->ioctl == NULL) return ENOTTY;

		return sw->ioctl(file->dev, DIOCGSIZE, size, file->flags);
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(file->dev));

		if(sw == NULL || sw->ioctl == NULL) return ENOTTY;

		return sw->ioctl(file->dev, DIOCGSIZE, size, file->flags);
	}
}

static int file_device_readonly(struct file* file) {
	struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(file->dev));
	int	       ro = 0;

	if(sw == NULL || sw->ioctl == NULL) return 0;

	if(sw->ioctl(file->dev, DIOCGRO, &ro, file->flags) != 0) return 0;

	return ro;
}

int sys_lseek(int fd, off_t offset, int whence) {
	struct file* file = file_get(fd);
	off_t	     size;
	off_t	     new_offset;

	if(file == NULL) return -EBADF;

	if(file->socket != NULL) {
		file_put(file);
		return -ESPIPE;
	}

	if(file->vnode != NULL && file->vnode->type == VNODE_DIR) {
		/* a directory offset is an entry index */
		switch(whence) {
		case SEEK_SET:
			new_offset = offset;
			break;
		case SEEK_CUR:
			new_offset = file->offset + offset;
			break;
		default:
			file_put(file);
			return -EINVAL;
		}

		if(new_offset < 0) {
			file_put(file);
			return -EINVAL;
		}

		file->offset = new_offset;

		file_put(file);

		return new_offset;
	}

	if(file_device_size(file, &size) != 0) {
		file_put(file);
		return -ESPIPE;
	}

	switch(whence) {
	case SEEK_SET:
		new_offset = offset;
		break;
	case SEEK_CUR:
		new_offset = file->offset + offset;
		break;
	case SEEK_END:
		new_offset = size + offset;
		break;
	default:
		file_put(file);
		return -EINVAL;
	}

	if(new_offset < 0) {
		file_put(file);
		return -EINVAL;
	}

	file->offset = new_offset;

	file_put(file);

	return new_offset;
}

int sys_ioctl(int fd, unsigned long cmd, void* data) {
	struct file*  file = file_get(fd);
	unsigned long dir;
	size_t	      plen;
	char	      buffer[128];
	char*	      kbuffer = buffer;
	void*	      kdata   = data;
	int	      error   = 0;

	if(file == NULL) return -EBADF;

	if(cmd == FIOCLEX || cmd == FIONCLEX) {
		proc_t* proc = file_current();

		if(proc != NULL) {
			if(cmd == FIOCLEX)
				proc->fd_flags[fd] |= FD_CLOEXEC;
			else
				proc->fd_flags[fd] &= ~FD_CLOEXEC;
		}

		file_put(file);

		return 0;
	}

	if(cmd == FIONBIO) {
		int value;
		int error = copyin(&value, data, sizeof(value));

		if(error != 0) {
			file_put(file);
			return -error;
		}

		if(value)
			file->flags |= O_NONBLOCK;
		else
			file->flags &= ~O_NONBLOCK;

		file_put(file);

		return 0;
	}

	if(cmd == FIONREAD) {
		int value;
		int handled = 1;

		if(file->socket != NULL) {
			value = file->socket->ops->size(file->socket);
		} else if(file->pipe != NULL) {
			value = pipe_size(file->pipe);
		} else if(file->is_block || (file->vnode != NULL && file->vnode->type == VNODE_REG)) {
			off_t size;

			if(file_device_size(file, &size) != 0) {
				file_put(file);
				return -ENOTTY;
			}

			value = size > file->offset ? (int)(size - file->offset) : 0;
		} else if((DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTY || DEVICE_MAJOR(file->dev) == CDEV_MAJOR_PTYSLAVE)) {
			value = pty_fionread(file->dev);
		} else if(DEVICE_MAJOR(file->dev) == CDEV_MAJOR_TTY) {
			struct tty* tty = ttydev_find(file->dev);

			value = tty != NULL ? tty_fionread(tty) : 0;
		} else {
			handled = 0;
			value	= 0;
		}

		if(handled) {
			error = copyout(data, &value, sizeof(value));

			file_put(file);

			return -error;
		}
	}

	if(file->vnode != NULL && file->vnode->type == VNODE_DIR) {
		file_put(file);
		return -ENOTTY;
	}

	if(file->socket != NULL && IOC_GRP(cmd) == 'i') {
		char   buf[128];
		size_t plen = IOC_PLEN(cmd);

		if(plen > sizeof(buf)) {
			file_put(file);
			return -EINVAL;
		}
		error = copyin(buf, data, plen);
		if(error == 0 && cmd == SIOCGIFCONF) error = inet_ifconf((struct ifconf*)buf);
		else if(error == 0)
			error = inet_ioctl(cmd, buf);
		if(error == 0 && (IOC_DIR(cmd) & IOC_OUT) != 0) error = copyout(data, buf, plen);
		file_put(file);
		return -error;
	}

	if(file->pipe != NULL || file->socket != NULL) {
		file_put(file);
		return -ENOTTY;
	}

	dir  = IOC_DIR(cmd);
	plen = IOC_PLEN(cmd);

	if(dir != IOC_VOID && plen > 0) {
		if(plen > sizeof(buffer)) {
			kbuffer = malloc(plen);
			if(kbuffer == NULL) {
				file_put(file);
				return -ENOMEM;
			}
		}

		kdata = kbuffer;

		if((dir & IOC_IN) != 0) {
			error = copyin(kdata, data, plen);
			if(error != 0) goto out;
		} else {
			memset(kdata, 0, plen);
		}
	}

	if(file->is_block) {
		struct bdevsw* sw = bdev_lookup(DEVICE_MAJOR(file->dev));

		if(sw == NULL || sw->ioctl == NULL) {
			error = ENOTTY;
		} else {
			error = sw->ioctl(file->dev, cmd, kdata, file->flags);
		}
	} else {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(file->dev));

		if(sw == NULL || sw->ioctl == NULL) {
			error = ENOTTY;
		} else {
			error = sw->ioctl(file->dev, cmd, kdata, file->flags);
		}
	}

	if(error == 0 && (dir & IOC_OUT) != 0 && kdata != data) error = copyout(data, kdata, plen);

out:
	if(kbuffer != buffer) free(kbuffer);

	file_put(file);

	return -error;
}

int sys_getdents(int fd, void* buffer, size_t count) {
	struct file*  file = file_get(fd);
	struct dirent entry;
	size_t	      done  = 0;
	int	      error = 0;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL || file->vnode->type != VNODE_DIR || file->vnode->ops == NULL || file->vnode->ops->readdir == NULL) {
		file_put(file);
		return -ENOTDIR;
	}

	while(done + sizeof(entry) <= count) {
		memset(&entry, 0, sizeof(entry));

		error = file->vnode->ops->readdir(file->vnode, file->offset, &entry.d_ino, entry.d_name, sizeof(entry.d_name));
		if(error != 0) break;

		entry.d_namlen = strlen(entry.d_name);

		error = copyout((char*)buffer + done, &entry, sizeof(entry));
		if(error != 0) break;

		done += sizeof(entry);
		file->offset++;
	}

	file_put(file);

	if(done > 0) return (int)done;

	if(error == ENOENT) return 0;

	if(error != 0) return -error;

	return -EINVAL;
}

int sys_mount(const char* path, const char* type, const char* source) {
	char	      pathbuf[128];
	char	      typebuf[32];
	char	      srcbuf[128];
	char	      mnton[128];
	struct vnode* vnode;
	proc_t*	      proc;
	dev_t	      dev = 0;
	int	      error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(proc->euid != 0) return -EPERM;

	error = copyinstr(pathbuf, path, sizeof(pathbuf), NULL);
	if(error != 0) return -error;

	error = copyinstr(typebuf, type, sizeof(typebuf), NULL);
	if(error != 0) return -error;

	if(source != NULL) {
		error = copyinstr(srcbuf, source, sizeof(srcbuf), NULL);
		if(error != 0) return -error;

		error = vfs_lookup(srcbuf, &vnode);
		if(error != 0) return -error;

		if(vnode->type != VNODE_BLK) {
			vnode_put(vnode);
			return -ENOTBLK;
		}

		dev = vnode->rdev;

		vnode_put(vnode);
	}

	if(file_canon_path(pathbuf, mnton, sizeof(mnton)) != 0) strcpy(mnton, pathbuf);

	error = vfs_mount(pathbuf, typebuf, dev, source != NULL ? srcbuf : NULL, mnton);

	return -error;
}

int sys_statfs(const char* path, struct statfs* buf) {
	char	      name[128];
	struct vnode* vnode;
	struct statfs statfs;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	error = vfs_statfs(vnode->mount, &statfs);

	vnode_put(vnode);

	if(error != 0) return -error;

	error = copyout(buf, &statfs, sizeof(statfs));
	if(error != 0) return -error;

	return 0;
}

int sys_fstatfs(int fd, struct statfs* buf) {
	struct file*  file = file_get(fd);
	struct statfs statfs;
	int	      error;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL) {
		file_put(file);
		return -EINVAL;
	}

	error = vfs_statfs(file->vnode->mount, &statfs);

	file_put(file);

	if(error != 0) return -error;

	error = copyout(buf, &statfs, sizeof(statfs));
	if(error != 0) return -error;

	return 0;
}

int sys_getfsstat(struct statfs* buf, long bufsize, int flags) {
	struct statfs* tmp;
	int	       count;
	int	       max;
	int	       error;

	(void)flags; /* ignored */

	if(bufsize < 0) return -EINVAL;

	if(buf == NULL || bufsize == 0) return vfs_getfsstat(NULL, 0);

	count = vfs_getfsstat(NULL, 0);
	if(bufsize >= (long)count * (long)sizeof(struct statfs))
		max = count;
	else
		max = (int)(bufsize / (long)sizeof(struct statfs));
	if(max == 0) return 0;

	tmp = malloc(sizeof(*tmp) * max);
	if(tmp == NULL) return -ENOMEM;

	count = vfs_getfsstat(tmp, max);

	error = copyout(buf, tmp, sizeof(*tmp) * count);

	free(tmp);

	if(error != 0) return -error;

	return count;
}

int sys_umount(const char* path) {
	char	pathbuf[128];
	proc_t* proc;
	int	error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(proc->euid != 0) return -EPERM;

	error = copyinstr(pathbuf, path, sizeof(pathbuf), NULL);
	if(error != 0) return -error;

	error = vfs_umount(pathbuf);

	return -error;
}

int vnode_stat(struct vnode* vnode, struct stat* stat) {
	if(vnode->ops != NULL && vnode->ops->getattr != NULL) return vnode->ops->getattr(vnode, stat);

	memset(stat, 0, sizeof(*stat));

	stat->st_nlink = 1;

	switch(vnode->type) {
	case VNODE_REG:
		stat->st_mode = S_IFREG | 0644;
		break;
	case VNODE_LNK:
		stat->st_mode = S_IFLNK | 0777;
		break;
	case VNODE_DIR:
		stat->st_mode = S_IFDIR | 0755;
		break;
	case VNODE_CHR:
		stat->st_mode = S_IFCHR | 0666;
		stat->st_rdev = vnode->rdev;
		stat->st_ino  = vnode->data.dev;
		break;
	case VNODE_BLK:
		stat->st_mode = S_IFBLK | 0666;
		stat->st_rdev = vnode->rdev;
		stat->st_ino  = vnode->data.dev;
		break;
	case VNODE_FIFO:
		stat->st_mode = S_IFIFO | 0666;
		break;
	default:
		stat->st_mode = 0;
		break;
	}

	if(vnode->ops != NULL && vnode->ops->size != NULL) vnode->ops->size(vnode, &stat->st_size);

	return 0;
}

int perm_allowed(struct proc* proc, struct stat* stat, int want, int use_real) {
	uid_t uid;
	gid_t gid;
	int   bits;

	if(proc == NULL) {
		uid = 0;
		gid = 0;
	} else if(use_real) {
		uid = proc->ruid;
		gid = proc->rgid;
	} else {
		uid = proc->euid;
		gid = proc->egid;
	}

	if(uid == 0) {
		if((want & PERM_EXEC) && (stat->st_mode & 0111) == 0) return 0;

		return 1;
	}

	if(uid == stat->st_uid)
		bits = (stat->st_mode >> 6) & 7;
	else if(gid == stat->st_gid)
		bits = (stat->st_mode >> 3) & 7;
	else
		bits = stat->st_mode & 7;

	return (bits & want) == want;
}

int sys_stat(const char* path, struct stat* buf) {
	char	      name[128];
	struct vnode* vnode;
	struct stat   stat;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	error = vnode_stat(vnode, &stat);

	vnode_put(vnode);

	if(error != 0) return -error;

	error = copyout(buf, &stat, sizeof(stat));
	if(error != 0) return -error;

	return 0;
}

int sys_lstat(const char* path, struct stat* buf) {
	char	      name[128];
	struct vnode* vnode;
	struct stat   stat;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_flags(name, &vnode, VFS_NOFOLLOW);
	if(error != 0) return -error;

	error = vnode_stat(vnode, &stat);

	vnode_put(vnode);

	if(error != 0) return -error;

	error = copyout(buf, &stat, sizeof(stat));
	if(error != 0) return -error;

	return 0;
}

int sys_readlink(const char* path, char* buf, size_t bufsiz) {
	char	      name[128];
	char	      target[256];
	struct vnode* vnode;
	size_t	      len = 0;
	size_t	      n;
	int	      error;

	if(bufsiz == 0) return -EINVAL;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_flags(name, &vnode, VFS_NOFOLLOW);
	if(error != 0) return -error;

	if(vnode->type != VNODE_LNK || vnode->ops == NULL || vnode->ops->readlink == NULL) {
		vnode_put(vnode);
		return -EINVAL;
	}

	error = vnode->ops->readlink(vnode, target, sizeof(target), &len);

	vnode_put(vnode);

	if(error != 0) return -error;

	n = len < bufsiz ? len : bufsiz;
	if(n > sizeof(target)) n = sizeof(target);

	error = copyout(buf, target, n);
	if(error != 0) return -error;

	return (int)n;
}

int sys_symlink(const char* target, const char* path) {
	char	      name[128];
	char	      tbuf[256];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* dir;
	int	      error;

	error = copyinstr(tbuf, target, sizeof(tbuf), NULL);
	if(error != 0) return -error;

	if(tbuf[0] == '\0') return -ENOENT;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_parent(name, &dir, base, sizeof(base));
	if(error != 0) return -error;

	if(dir->ops == NULL || dir->ops->symlink == NULL) {
		vnode_put(dir);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		return -error;
	}

	error = dir->ops->symlink(dir, base, tbuf);

	vnode_put(dir);

	return -error;
}

int sys_link(const char* oldpath, const char* newpath) {
	char	      oldname[128];
	char	      newname[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* vnode;
	struct vnode* dir;
	int	      error;

	error = copyinstr(oldname, oldpath, sizeof(oldname), NULL);
	if(error != 0) return -error;

	error = copyinstr(newname, newpath, sizeof(newname), NULL);
	if(error != 0) return -error;

	/* link the symlink itself, BSD style */
	error = vfs_lookup_flags(oldname, &vnode, VFS_NOFOLLOW);
	if(error != 0) return -error;

	if(vnode->type == VNODE_DIR) {
		vnode_put(vnode);
		return -EPERM;
	}

	error = vfs_lookup_parent(newname, &dir, base, sizeof(base));
	if(error != 0) {
		vnode_put(vnode);
		return -error;
	}

	if(dir->mount != vnode->mount) {
		vnode_put(dir);
		vnode_put(vnode);
		return -EXDEV;
	}

	if(dir->ops == NULL || dir->ops->link == NULL) {
		vnode_put(dir);
		vnode_put(vnode);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		vnode_put(vnode);
		return -error;
	}

	error = dir->ops->link(dir, base, vnode);

	vnode_put(dir);
	vnode_put(vnode);

	return -error;
}

int sys_fstat(int fd, struct stat* buf) {
	struct file* file = file_get(fd);
	struct stat  stat;
	int	     error;

	if(file == NULL) return -EBADF;

	memset(&stat, 0, sizeof(stat));

	if(file->vnode != NULL) {
		error = vnode_stat(file->vnode, &stat);
	} else if(file->socket != NULL) {
		stat.st_mode  = S_IFSOCK | 0600;
		stat.st_nlink = 1;
		stat.st_size  = file->socket->ops->size(file->socket);

		error = 0;
	} else if(file->pipe != NULL) {
		stat.st_mode  = S_IFIFO | 0600;
		stat.st_nlink = 1;
		stat.st_size  = pipe_size(file->pipe);

		error = 0;
	} else {
		off_t size;

		stat.st_mode  = (file->is_block ? S_IFBLK : S_IFCHR) | 0666;
		stat.st_nlink = 1;
		stat.st_ino   = file->dev;
		stat.st_rdev  = file->dev;

		if(file_device_size(file, &size) == 0) stat.st_size = size;

		error = 0;
	}

	file_put(file);

	if(error != 0) return -error;

	error = copyout(buf, &stat, sizeof(stat));
	if(error != 0) return -error;

	return 0;
}

int sys_unlink(const char* path) {
	char	      name[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* dir;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	if(socket_unlink_path(name) == 0) return 0;

	error = vfs_lookup_parent(name, &dir, base, sizeof(base));
	if(error != 0) return -error;

	if(dir->ops == NULL || dir->ops->remove == NULL) {
		vnode_put(dir);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		return -error;
	}

	error = dir->ops->remove(dir, base);

	vnode_put(dir);

	return -error;
}

int sys_mkdir(const char* path, mode_t mode) {
	char	      name[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* dir;
	struct vnode* vnode;
	proc_t*	      proc;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_parent(name, &dir, base, sizeof(base));
	if(error != 0) return -error;

	if(dir->ops == NULL || dir->ops->mkdir == NULL) {
		vnode_put(dir);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		return -error;
	}

	proc = proc_current();
	if(proc != NULL) mode &= ~proc->umask;

	error = dir->ops->mkdir(dir, base, mode, &vnode);

	vnode_put(dir);

	if(error != 0) return -error;

	vnode_put(vnode);

	return 0;
}

int sys_mknod(const char* path, mode_t mode, dev_t dev) {
	char	      name[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* dir;
	struct vnode* vnode;
	proc_t*	      proc;
	int	      error;
	mode_t	      type;

	type = mode & S_IFMT;
	if(type == 0) type = S_IFREG;
	if(type != S_IFREG && type != S_IFIFO && type != S_IFCHR && type != S_IFBLK) return -EINVAL;

	if(type != S_IFCHR && type != S_IFBLK) dev = 0;

	proc = proc_current();
	if((type == S_IFCHR || type == S_IFBLK) && (proc == NULL || proc->euid != 0)) return -EPERM;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_parent(name, &dir, base, sizeof(base));
	if(error != 0) return -error;

	if(strcmp(base, ".") == 0 || strcmp(base, "..") == 0) {
		vnode_put(dir);
		return -EINVAL;
	}

	if(dir->ops == NULL || dir->ops->mknod == NULL) {
		vnode_put(dir);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		return -error;
	}

	if(proc != NULL) mode = type | ((mode & 07777) & ~proc->umask);
	else
		mode = type | (mode & 07777);

	error = dir->ops->mknod(dir, base, mode, dev, &vnode);

	vnode_put(dir);

	if(error != 0) return -error;

	vnode_put(vnode);

	return 0;
}

int sys_rmdir(const char* path) {
	char	      name[128];
	char	      base[DIRENT_NAME_MAX];
	struct vnode* dir;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_parent(name, &dir, base, sizeof(base));
	if(error != 0) return -error;

	if(dir->ops == NULL || dir->ops->rmdir == NULL) {
		vnode_put(dir);
		return -EROFS;
	}

	error = file_check_dir_write(dir);
	if(error != 0) {
		vnode_put(dir);
		return -error;
	}

	error = dir->ops->rmdir(dir, base);

	vnode_put(dir);

	return -error;
}

int sys_rename(const char* oldpath, const char* newpath) {
	char	      oldname[128];
	char	      newname[128];
	char	      oldbase[DIRENT_NAME_MAX];
	char	      newbase[DIRENT_NAME_MAX];
	struct vnode* olddir;
	struct vnode* newdir;
	int	      error;

	error = copyinstr(oldname, oldpath, sizeof(oldname), NULL);
	if(error != 0) return -error;

	error = copyinstr(newname, newpath, sizeof(newname), NULL);
	if(error != 0) return -error;

	error = vfs_lookup_parent(oldname, &olddir, oldbase, sizeof(oldbase));
	if(error != 0) return -error;

	error = vfs_lookup_parent(newname, &newdir, newbase, sizeof(newbase));
	if(error != 0) {
		vnode_put(olddir);
		return -error;
	}

	if(olddir->mount != newdir->mount) {
		vnode_put(olddir);
		vnode_put(newdir);
		return -EXDEV;
	}

	if(olddir->ops == NULL || olddir->ops->rename == NULL) {
		vnode_put(olddir);
		vnode_put(newdir);
		return -EROFS;
	}

	error = file_check_dir_write(olddir);
	if(error == 0) error = file_check_dir_write(newdir);
	if(error != 0) {
		vnode_put(olddir);
		vnode_put(newdir);
		return -error;
	}

	error = olddir->ops->rename(olddir, oldbase, newdir, newbase);

	vnode_put(olddir);
	vnode_put(newdir);

	return -error;
}

int sys_access(const char* path, int mode) {
	char	      name[128];
	struct vnode* vnode;
	struct stat   stat;
	proc_t*	      proc;
	int	      error;

	proc = proc_current();

	if(mode & ~(R_OK | W_OK | X_OK)) return -EINVAL;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	if(mode != F_OK) {
		error = vnode_stat(vnode, &stat);
		if(error != 0) {
			vnode_put(vnode);
			return -error;
		}

		if((mode & R_OK) && !perm_allowed(proc, &stat, PERM_READ, 1)) {
			vnode_put(vnode);
			return -EACCES;
		}

		if((mode & W_OK) && (!perm_allowed(proc, &stat, PERM_WRITE, 1) ||
				     (vnode->type == VNODE_REG &&
				      (vnode->ops == NULL || vnode->ops->write == NULL)))) {
			vnode_put(vnode);
			return -EACCES;
		}

		if((mode & X_OK) && !perm_allowed(proc, &stat, PERM_EXEC, 1)) {
			vnode_put(vnode);
			return -EACCES;
		}
	}

	vnode_put(vnode);

	return 0;
}

static int file_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which) {
	struct stat stat;
	proc_t*	    proc;
	uid_t	    euid;
	gid_t	    egid;
	int	    error;

	if(vnode->ops == NULL || vnode->ops->setattr == NULL) return EROFS;

	error = vnode_stat(vnode, &stat);
	if(error != 0) return error;

	proc = proc_current();
	euid = proc != NULL ? proc->euid : 0;
	egid = proc != NULL ? proc->egid : 0;

	if(which & (VNODE_SATTR_MODE | VNODE_SATTR_ATIME | VNODE_SATTR_MTIME | VNODE_SATTR_FLAGS)) {
		if(euid != 0 && euid != stat.st_uid) return EPERM;
	}

	if(which & (VNODE_SATTR_UID | VNODE_SATTR_GID)) {
		if(euid != 0) return EPERM;
	}

	if(which & VNODE_SATTR_MODE) {
		mode &= 07777;

		if(euid != 0 && (mode & S_ISGID) && stat.st_gid != egid) mode &= ~(mode_t)S_ISGID;
	}

	if(which & (VNODE_SATTR_UID | VNODE_SATTR_GID)) {
		which |= VNODE_SATTR_MODE;
		mode = (stat.st_mode & 07777) & ~(mode_t)(S_ISUID | S_ISGID);
	}

	return vnode->ops->setattr(vnode, mode, uid, gid, atime, mtime, flags, which);
}

int sys_chmod(const char* path, mode_t mode) {
	char	      name[128];
	struct vnode* vnode;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	error = file_setattr(vnode, mode, 0, 0, 0, 0, 0, VNODE_SATTR_MODE);

	vnode_put(vnode);

	return -error;
}

int sys_fchmod(int fd, mode_t mode) {
	struct file* file = file_get(fd);
	int	     error;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL) {
		file_put(file);
		return -EINVAL;
	}

	error = file_setattr(file->vnode, mode, 0, 0, 0, 0, 0, VNODE_SATTR_MODE);

	file_put(file);

	return -error;
}

int sys_chown(const char* path, uid_t uid, gid_t gid) {
	char	      name[128];
	struct vnode* vnode;
	int	      which;
	int	      error;

	which = 0;
	if(uid != (uid_t)-1) which |= VNODE_SATTR_UID;
	if(gid != (gid_t)-1) which |= VNODE_SATTR_GID;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	if(which != 0) error = file_setattr(vnode, 0, uid, gid, 0, 0, 0, which);

	vnode_put(vnode);

	return -error;
}

int sys_fchown(int fd, uid_t uid, gid_t gid) {
	struct file* file = file_get(fd);
	int	     which;
	int	     error;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL) {
		file_put(file);
		return -EINVAL;
	}

	which = 0;
	if(uid != (uid_t)-1) which |= VNODE_SATTR_UID;
	if(gid != (gid_t)-1) which |= VNODE_SATTR_GID;

	error = 0;
	if(which != 0) error = file_setattr(file->vnode, 0, uid, gid, 0, 0, 0, which);

	file_put(file);

	return -error;
}

int sys_utimes(const char* path, const struct timeval* times) {
	char	       name[128];
	struct timeval ktimes[2];
	struct vnode*  vnode;
	int	       error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	if(times == NULL) {
		microtime(&ktimes[0]);
		ktimes[1] = ktimes[0];
	} else {
		error = copyin(ktimes, times, sizeof(ktimes));
		if(error != 0) return -error;
	}

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	error = file_setattr(vnode, 0, 0, 0, ktimes[0].tv_sec, ktimes[1].tv_sec, 0, VNODE_SATTR_ATIME | VNODE_SATTR_MTIME);

	vnode_put(vnode);

	return -error;
}

int sys_chflags(const char* path, u_long flags) {
	char	      name[128];
	struct vnode* vnode;
	int	      error;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	error = vfs_lookup(name, &vnode);
	if(error != 0) return -error;

	error = file_setattr(vnode, 0, 0, 0, 0, 0, flags, VNODE_SATTR_FLAGS);

	vnode_put(vnode);

	return -error;
}

int sys_fchflags(int fd, u_long flags) {
	struct file* file = file_get(fd);
	int	     error;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL) {
		file_put(file);
		return -EINVAL;
	}

	error = file_setattr(file->vnode, 0, 0, 0, 0, 0, flags, VNODE_SATTR_FLAGS);

	file_put(file);

	return -error;
}

static int path_within(const char* path, const char* root) {
	size_t len;

	if(strcmp(root, "/") == 0) return 1;
	if(strcmp(path, root) == 0) return 1;

	len = strlen(root);

	return strncmp(path, root, len) == 0 && path[len] == '/';
}

/* translate path to global path */
static int canon_global(const char* name, char* out, size_t out_size) {
	proc_t*	    proc = proc_current();
	const char* root = "/";
	char	    joined[256];
	char	    rel[256];
	int	    error;

	if(proc != NULL && proc->root[0] != '\0') root = proc->root;

	if(name[0] == '/') {
		if(strcmp(root, "/") == 0) return path_canonicalize(name, out, out_size);

		error = path_canonicalize(name, rel, sizeof(rel));
		if(error != 0) return error;

		if(strcmp(rel, "/") == 0) {
			if(strlen(root) >= out_size) return ENAMETOOLONG;
			strcpy(out, root);
			return 0;
		}

		if(strlen(root) + strlen(rel) >= out_size) return ENAMETOOLONG;
		strcpy(out, root);
		strcat(out, rel);
		return 0;
	}

	if(proc == NULL) return ENOENT;

	if(strlen(proc->cwd) + 1 + strlen(name) >= sizeof(joined)) return ENAMETOOLONG;

	strcpy(joined, proc->cwd);
	if(strcmp(joined, "/") != 0) strcat(joined, "/");
	strcat(joined, name);

	if(strcmp(root, "/") == 0) return path_canonicalize(joined, out, out_size);

	error = path_canonicalize(joined + strlen(root), rel, sizeof(rel));
	if(error != 0) return error;

	if(strcmp(rel, "/") == 0) {
		if(strlen(root) >= out_size) return ENAMETOOLONG;
		strcpy(out, root);
		return 0;
	}

	if(strlen(root) + strlen(rel) >= out_size) return ENAMETOOLONG;
	strcpy(out, root);
	strcat(out, rel);
	return 0;
}

int file_canon_path(const char* path, char* out, size_t out_size) {
	return canon_global(path, out, out_size);
}

static int path_canonicalize(const char* path, char* out, size_t out_size) {
	const char* p;
	char*	    o;

	if(path[0] != '/') return EINVAL;

	p = path;
	o = out;

	*o++ = '/';

	while(*p != '\0') {
		const char* start;
		size_t	    len;

		while(*p == '/') p++;
		if(*p == '\0') break;

		start = p;
		while(*p != '\0' && *p != '/') p++;
		len = (size_t)(p - start);

		if(len == 1 && start[0] == '.') continue;

		if(len == 2 && start[0] == '.' && start[1] == '.') {
			if(o > out + 1) {
				o--;
				while(o > out + 1 && *(o - 1) != '/') o--;
			}
			continue;
		}

		if((size_t)(o - out) + len + 1 >= out_size) return ENAMETOOLONG;

		memcpy(o, start, len);
		o += len;
		*o++ = '/';
	}

	if(o > out + 1) o--;
	*o = '\0';

	return 0;
}

int sys_chdir(const char* path) {
	char	      name[128];
	char	      canon[256];
	proc_t*	      proc;
	struct vnode* vnode;
	int	      error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	if(name[0] == '\0') return -ENOENT;

	error = canon_global(name, canon, sizeof(canon));
	if(error != 0) return -error;

	error = vfs_lookup_abs(canon, &vnode);
	if(error != 0) return -error;

	if(vnode->type != VNODE_DIR) {
		vnode_put(vnode);
		return -ENOTDIR;
	}

	vnode_put(vnode);

	if(strlen(canon) >= sizeof(proc->cwd)) return -ENAMETOOLONG;

	strcpy(proc->cwd, canon);

	return 0;
}

int sys_getcwd(char* buf, size_t size) {
	proc_t*	    proc = proc_current();
	const char* cwd;
	size_t	    len;
	int	    error;

	if(proc == NULL) return -ESRCH;

	cwd = proc->cwd;

	if(proc->root[0] != '\0' && strcmp(proc->root, "/") != 0 && path_within(cwd, proc->root)) {
		cwd += strlen(proc->root);
		if(*cwd == '\0') cwd = "/";
	}

	len = strlen(cwd) + 1;

	if(size < len) return -ERANGE;

	error = copyout(buf, cwd, len);
	if(error != 0) return -error;

	return 0;
}

int sys_fchdir(int fd) {
	struct file* file = file_get(fd);
	proc_t*	     proc;

	if(file == NULL) return -EBADF;

	if(file->vnode == NULL) {
		file_put(file);
		return -EINVAL;
	}

	if(file->vnode->type != VNODE_DIR) {
		file_put(file);
		return -ENOTDIR;
	}

	if(file->path == NULL) {
		file_put(file);
		return -ENAMETOOLONG;
	}

	proc = proc_current();
	if(proc == NULL) {
		file_put(file);
		return -ESRCH;
	}

	if(!path_within(file->path, proc->root)) {
		file_put(file);
		return -EPERM;
	}

	if(strlen(file->path) >= sizeof(proc->cwd)) {
		file_put(file);
		return -ENAMETOOLONG;
	}

	strcpy(proc->cwd, file->path);

	file_put(file);

	return 0;
}

int sys_chroot(const char* path) {
	char	      name[128];
	char	      canon[256];
	proc_t*	      proc;
	struct vnode* vnode;
	int	      error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(proc->euid != 0) return -EPERM;

	error = copyinstr(name, path, sizeof(name), NULL);
	if(error != 0) return -error;

	if(name[0] == '\0') return -ENOENT;

	error = canon_global(name, canon, sizeof(canon));
	if(error != 0) return -error;

	error = vfs_lookup_abs(canon, &vnode);
	if(error != 0) return -error;

	if(vnode->type != VNODE_DIR) {
		vnode_put(vnode);
		return -ENOTDIR;
	}

	vnode_put(vnode);

	if(strlen(canon) >= sizeof(proc->root)) return -ENAMETOOLONG;

	strcpy(proc->root, canon);

	if(!path_within(proc->cwd, canon)) strcpy(proc->cwd, canon);

	return 0;
}

int sys_ftruncate(int fd, off_t length) {
	struct file* file = file_get(fd);
	int	     error;

	if(file == NULL) return -EBADF;

	if(length < 0) {
		file_put(file);
		return -EINVAL;
	}

	if((file->flags & 3) == O_RDONLY) {
		file_put(file);
		return -EINVAL;
	}

	if(file->vnode == NULL || file->vnode->type != VNODE_REG) {
		file_put(file);
		return -EINVAL;
	}

	if(file->vnode->ops == NULL || file->vnode->ops->truncate == NULL) {
		file_put(file);
		return -EROFS;
	}

	error = file->vnode->ops->truncate(file->vnode, length);

	file_put(file);

	return -error;
}
