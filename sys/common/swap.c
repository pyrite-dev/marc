#include <sys/swap.h>
#include <sys/bdev.h>
#include <sys/buf.h>
#include <sys/cons.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/ioctl.h>
#include <sys/kmem.h>
#include <sys/mutex.h>
#include <sys/proc.h>
#include <sys/spinlock.h>
#include <sys/uaccess.h>
#include <sys/uio.h>
#include <sys/vfs.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct swap_backend {
	struct swap_backend* next;
	char		     path[128];
	int		     is_file;
	dev_t		     dev;
	struct bdevsw*	     sw;
	struct vnode*	     vnode;
	unsigned int	     total_extents;
	unsigned int	     used_extents;
	unsigned char*	     bitmap;
	unsigned short*	     refs;
	unsigned int	     hint;
};

static struct swap_backend* swap_backends;
static mutex_t		    swap_io_lock;
static spinlock_t	    swap_backend_lock;
static int		    swap_backend_lock_inited;

static unsigned long swap_total_out;
static unsigned long swap_total_in;
static unsigned long swap_total_evict;
static unsigned long swap_total_fail;

static void swap_lock_init(void) {
	if(!swap_backend_lock_inited) {
		spinlock_init(&swap_backend_lock);
		mutex_init(&swap_io_lock);
		swap_backend_lock_inited = 1;
	}
}

int swap_enabled(void) {
	return swap_backends != NULL;
}

int swap_low_memory(void) {
	return kmem_avail < SWAP_LOW_WATER;
}

unsigned long swap_free_extents(void) {
	struct swap_backend* be;
	unsigned long	     free_extents = 0;
	intr_flags_t	     flags;

	swap_lock_init();
	flags = spinlock_lock_irqsave(&swap_backend_lock);
	for(be = swap_backends; be != NULL; be = be->next) free_extents += be->total_extents - be->used_extents;
	spinlock_unlock_irqrestore(&swap_backend_lock, flags);
	return free_extents;
}

void swap_stat_out(size_t bytes) {
	swap_total_out += bytes;
}

void swap_stat_in(size_t bytes) {
	swap_total_in += bytes;
}

void swap_stat_evict(size_t bytes) {
	swap_total_evict += bytes;
}

void swap_stat_fail(void) {
	swap_total_fail++;
}

static unsigned int swap_extents_for(size_t size) {
	return (unsigned int)((size + SWAP_EXTENT_SIZE - 1) / SWAP_EXTENT_SIZE);
}

int swap_extent_alloc(size_t size, struct swap_backend** bep, long* offp) {
	struct swap_backend* be;
	unsigned int	     need;
	intr_flags_t	     flags;

	if(size == 0) return -EINVAL;
	need = swap_extents_for(size);
	swap_lock_init();
	flags = spinlock_lock_irqsave(&swap_backend_lock);
	for(be = swap_backends; be != NULL; be = be->next) {
		unsigned int run   = 0;
		unsigned int start = 0;
		unsigned int i;

		if(be->total_extents - be->used_extents < need) continue;
		for(i = 0; i < be->total_extents; i++) {
			unsigned int idx = be->hint + i;
			if(idx >= be->total_extents) idx -= be->total_extents;
			if(idx == 0) run = 0;
			if(be->bitmap[idx / 8] & (1 << (idx % 8))) {
				run = 0;
				continue;
			}
			if(run == 0) start = idx;
			if(++run >= need) {
				unsigned int j;

				for(j = start; j < start + need; j++) {
					be->bitmap[j / 8] |= (unsigned char)(1 << (j % 8));
					be->refs[j] = 1;
				}
				be->used_extents += need;
				be->hint = start + need;
				if(be->hint >= be->total_extents) be->hint = 0;
				*bep  = be;
				*offp = (long)start * SWAP_EXTENT_SIZE;
				spinlock_unlock_irqrestore(&swap_backend_lock, flags);
				return 0;
			}
		}
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, flags);
	return -ENOSPC;
}

void swap_extent_free(struct swap_backend* be, long off, size_t size) {
	unsigned int start;
	unsigned int need;
	unsigned int i;
	intr_flags_t flags;

	if(be == NULL || off < 0 || size == 0) return;
	start = (unsigned int)(off / SWAP_EXTENT_SIZE);
	need  = swap_extents_for(size);
	swap_lock_init();
	flags = spinlock_lock_irqsave(&swap_backend_lock);
	for(i = start; i < start + need && i < be->total_extents; i++) {
		if(be->refs[i] > 1) {
			be->refs[i]--;
			continue;
		}
		be->refs[i] = 0;
		if(be->bitmap[i / 8] & (1 << (i % 8))) {
			be->bitmap[i / 8] &= (unsigned char)~(1 << (i % 8));
			if(be->used_extents > 0) be->used_extents--;
		}
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, flags);
}

void swap_extent_ref(struct swap_backend* be, long off, size_t size) {
	unsigned int start;
	unsigned int need;
	unsigned int i;
	intr_flags_t flags;

	if(be == NULL || off < 0 || size == 0) return;
	start = (unsigned int)(off / SWAP_EXTENT_SIZE);
	need  = swap_extents_for(size);
	swap_lock_init();
	flags = spinlock_lock_irqsave(&swap_backend_lock);
	for(i = start; i < start + need && i < be->total_extents; i++) {
		if(be->refs[i] < 0xffff) be->refs[i]++;
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, flags);
}

static int swap_backend_io(struct swap_backend* be, long off, void* data, size_t size, int read) {
	unsigned char* p    = (unsigned char*)data;
	size_t	       done = 0;

	while(done < size) {
		size_t chunk = size - done;

		if(chunk > SWAP_EXTENT_SIZE) chunk = SWAP_EXTENT_SIZE;
		if(be->is_file) {
			struct iovec iov;
			struct uio   uio;
			int	     error;

			iov.iov_base = p + done;
			iov.iov_len  = chunk;
			error	     = uio_init(&uio, &iov, 1, (off_t)(off + (long)done), read ? UIO_READ : UIO_WRITE, UIO_SYSSPACE);
			if(error != 0) return -error;
			error = read ? be->vnode->ops->read(be->vnode, &uio) : be->vnode->ops->write(be->vnode, &uio);
			if(error != 0) return -error;
			if(uio.uio_resid != 0) return -EIO;
		} else {
			static unsigned char bounce[SWAP_EXTENT_SIZE];
			size_t		     pos;

			swap_lock_init();
			mutex_lock(&swap_io_lock);
			for(pos = 0; pos < chunk; pos += SWAP_EXTENT_SIZE) {
				struct buf b;
				size_t	   n = chunk - pos;

				if(n > SWAP_EXTENT_SIZE) n = SWAP_EXTENT_SIZE;
				memset(bounce + pos, 0, SWAP_EXTENT_SIZE);
				if(!read) memcpy(bounce + pos, p + done + pos, n);
				memset(&b, 0, sizeof(b));
				b.dev	 = be->dev;
				b.blkno	 = (unsigned int)((off + (long)done + (long)pos) / 512);
				b.data	 = bounce + pos;
				b.bcount = SWAP_EXTENT_SIZE;
				b.flags	 = read ? BUF_READ : BUF_WRITE;
				be->sw->strategy(&b);
				if((b.flags & BUF_ERROR) || b.resid != 0) {
					mutex_unlock(&swap_io_lock);
					return -EIO;
				}
				if(read) memcpy(p + done + pos, bounce + pos, n);
			}
			mutex_unlock(&swap_io_lock);
		}
		done += chunk;
	}
	return 0;
}

int swap_extent_write(struct swap_backend* be, long off, void* data, size_t size) {
	if(be == NULL) return -ENODEV;
	return swap_backend_io(be, off, data, size, 0);
}

int swap_extent_read(struct swap_backend* be, long off, void* data, size_t size) {
	if(be == NULL) return -ENODEV;
	return swap_backend_io(be, off, data, size, 1);
}

/* avoid linux swap, so we do not destroy random swap partition */
static int swap_linux_signature(struct swap_backend* be, off_t size) {
	static unsigned char	  bounce[SWAP_EXTENT_SIZE];
	static const unsigned int pages[] = {4096, 8192, 16384, 32768, 65536};
	unsigned int		  i;

	for(i = 0; i < sizeof(pages) / sizeof(pages[0]); i++) {
		struct buf b;
		long	   off;

		if((off_t)pages[i] > size) break;
		off = (long)pages[i] - SWAP_EXTENT_SIZE;
		memset(&b, 0, sizeof(b));
		b.dev	 = be->dev;
		b.blkno	 = (unsigned int)(off / 512);
		b.data	 = bounce;
		b.bcount = SWAP_EXTENT_SIZE;
		b.flags	 = BUF_READ;
		be->sw->strategy(&b);
		if((b.flags & BUF_ERROR) || b.resid != 0) return -1;
		if(memcmp(bounce + SWAP_EXTENT_SIZE - 10, "SWAPSPACE2", 10) == 0) return 1;
		if(memcmp(bounce + SWAP_EXTENT_SIZE - 10, "SWAP-SPACE", 10) == 0) return 1;
	}
	return 0;
}

int swap_add_slice(dev_t dev, const char* path, int automatic) {
	struct swap_backend* be;
	struct swap_backend* scan;
	off_t		     size = 0;
	int		     error;
	int		     ro = 0;
	intr_flags_t	     iflags;

	swap_lock_init();
	iflags = spinlock_lock_irqsave(&swap_backend_lock);
	for(scan = swap_backends; scan != NULL; scan = scan->next) {
		if(!scan->is_file && scan->dev == dev) {
			spinlock_unlock_irqrestore(&swap_backend_lock, iflags);
			return -EBUSY;
		}
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, iflags);

	be = malloc(sizeof(*be));
	if(be == NULL) return -ENOMEM;
	memset(be, 0, sizeof(*be));
	strncpy(be->path, path, sizeof(be->path) - 1);
	be->dev = dev;
	be->sw	= bdev_lookup(DEVICE_MAJOR(dev));
	if(be->sw == NULL || be->sw->strategy == NULL || be->sw->ioctl == NULL) error = ENODEV;
	else if(be->sw->open != NULL && be->sw->open(dev, O_RDWR, 0) != 0)
		error = ENODEV;
	else {
		error = be->sw->ioctl(dev, DIOCGSIZE, &size, 0);
		if(error == 0 && be->sw->ioctl(dev, DIOCGRO, &ro, 0) == 0 && ro) error = EROFS;
	}
	if(error != 0 || size < SWAP_EXTENT_SIZE) {
		free(be);
		return error != 0 ? -error : -EINVAL;
	}
	if(automatic) {
		int sig = swap_linux_signature(be, size);

		if(sig != 0) {
			kprintf("swap: %s %s, auto-swapon skipped\r\n", path, sig == 1 ? "Linux swap signature" : "signature unreadable");
			free(be);
			return 0;
		}
	}
	be->total_extents = (unsigned int)(size / SWAP_EXTENT_SIZE);
	be->bitmap	  = malloc((be->total_extents + 7) / 8);
	be->refs	  = malloc(sizeof(*be->refs) * be->total_extents);
	if(be->bitmap == NULL || be->refs == NULL) {
		free(be->bitmap);
		free(be->refs);
		free(be);
		return -ENOMEM;
	}
	memset(be->bitmap, 0, (be->total_extents + 7) / 8);
	memset(be->refs, 0, sizeof(*be->refs) * be->total_extents);

	iflags	      = spinlock_lock_irqsave(&swap_backend_lock);
	be->next      = swap_backends;
	swap_backends = be;
	spinlock_unlock_irqrestore(&swap_backend_lock, iflags);

	kprintf("swap: slice %s %u extents (%luK) free_ext=%lu\r\n", be->path, be->total_extents, (unsigned long)be->total_extents * (SWAP_EXTENT_SIZE / 1024), swap_free_extents());
	return 0;
}

int sys_swapon(const char* path) {
	char		     pathbuf[128];
	struct vnode*	     vnode;
	struct swap_backend* be;
	struct swap_backend* scan;
	proc_t*		     proc;
	off_t		     size = 0;
	int		     error;
	intr_flags_t	     iflags;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	if(proc->euid != 0) return -EPERM;
	error = copyinstr(pathbuf, path, sizeof(pathbuf), NULL);
	if(error != 0) return -error;

	swap_lock_init();
	iflags = spinlock_lock_irqsave(&swap_backend_lock);
	for(scan = swap_backends; scan != NULL; scan = scan->next) {
		if(strcmp(scan->path, pathbuf) == 0) {
			spinlock_unlock_irqrestore(&swap_backend_lock, iflags);
			return -EBUSY;
		}
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, iflags);

	error = vfs_lookup(pathbuf, &vnode);
	if(error != 0) return -error;

	if(vnode->type == VNODE_BLK) {
		dev_t dev = vnode->rdev;

		vnode_put(vnode);
		return swap_add_slice(dev, pathbuf, 0);
	}

	be = malloc(sizeof(*be));
	if(be == NULL) {
		vnode_put(vnode);
		return -ENOMEM;
	}
	memset(be, 0, sizeof(*be));
	strcpy(be->path, pathbuf);

	if(vnode->type == VNODE_REG) {
		be->is_file = 1;
		be->vnode   = vnode;
		if(vnode->mount != NULL && vnode->mount->vfs != NULL && strcmp(vnode->mount->vfs->name, "tmpfs") == 0) error = EINVAL;
		else if(vnode->ops == NULL || vnode->ops->read == NULL || vnode->ops->write == NULL || vnode->ops->size == NULL)
			error = EINVAL;
		else
			error = vnode->ops->size(vnode, &size);
		if(error != 0) {
			vnode_put(vnode);
			free(be);
			return -error;
		}
	} else {
		vnode_put(vnode);
		free(be);
		return -EINVAL;
	}

	if(size < SWAP_EXTENT_SIZE) {
		if(be->is_file) vnode_put(be->vnode);
		free(be);
		return -EINVAL;
	}
	be->total_extents = (unsigned int)(size / SWAP_EXTENT_SIZE);
	be->bitmap	  = malloc((be->total_extents + 7) / 8);
	be->refs	  = malloc(sizeof(*be->refs) * be->total_extents);
	if(be->bitmap == NULL || be->refs == NULL) {
		if(be->is_file) vnode_put(be->vnode);
		free(be->bitmap);
		free(be->refs);
		free(be);
		return -ENOMEM;
	}
	memset(be->bitmap, 0, (be->total_extents + 7) / 8);
	memset(be->refs, 0, sizeof(*be->refs) * be->total_extents);

	iflags	      = spinlock_lock_irqsave(&swap_backend_lock);
	be->next      = swap_backends;
	swap_backends = be;
	spinlock_unlock_irqrestore(&swap_backend_lock, iflags);

	kprintf("swap: %s %s %u extents (%luK) free_ext=%lu\r\n", be->is_file ? "file" : "slice", be->path, be->total_extents, (unsigned long)be->total_extents * (SWAP_EXTENT_SIZE / 1024), swap_free_extents());
	return 0;
}

int sys_swapoff(const char* path) {
	char		      pathbuf[128];
	struct swap_backend** link;
	struct swap_backend*  be = NULL;
	proc_t*		      proc;
	int		      error;
	intr_flags_t	      iflags;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	if(proc->euid != 0) return -EPERM;
	error = copyinstr(pathbuf, path, sizeof(pathbuf), NULL);
	if(error != 0) return -error;

	swap_lock_init();
	iflags = spinlock_lock_irqsave(&swap_backend_lock);
	for(link = &swap_backends; *link != NULL; link = &(*link)->next) {
		if(strcmp((*link)->path, pathbuf) != 0) continue;
		if((*link)->used_extents > 0) {
			spinlock_unlock_irqrestore(&swap_backend_lock, iflags);
			return -EBUSY;
		}
		be    = *link;
		*link = be->next;
		break;
	}
	spinlock_unlock_irqrestore(&swap_backend_lock, iflags);
	if(be == NULL) return -EINVAL;

	kprintf("swap: off %s\r\n", be->path);
	if(be->is_file) vnode_put(be->vnode);
	else if(be->sw->close != NULL)
		be->sw->close(be->dev, O_RDWR, 0);
	free(be->bitmap);
	free(be->refs);
	free(be);
	return 0;
}
