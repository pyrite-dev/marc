#include <sys/cdfs.h>
#include <sys/bdev.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/vfs.h>
#include <sys/fcntl.h>
#include <sys/uio.h>

#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>

struct cdfs_int16 {
#ifdef __LITTLE_ENDIAN__
	unsigned short host;
	unsigned short _;
#else
	unsigned short _;
	unsigned short host;
#endif
} __packed;

struct cdfs_int32 {
#ifdef __LITTLE_ENDIAN__
	unsigned int host;
	unsigned int _;
#else
	unsigned int _;
	unsigned int host;
#endif
} __packed;

struct cdfs_dir {
	unsigned char	  rec_len;
	unsigned char	  ext_attr_len;
	struct cdfs_int32 lba;
	struct cdfs_int32 size;
	unsigned char	  date[7];
	unsigned char	  flags;
	unsigned char	  unit_size;
	unsigned char	  gap_size;
	struct cdfs_int16 vol_seq;
	unsigned char	  name_len;
	char		  name[255];
} __packed;

#define CDFS_CACHE_SECTORS 4

struct cdfs_data {
	dev_t	       dev;
	struct bdevsw* sw;

	struct cdfs_dir root;
	unsigned int	vol_blocks;
	unsigned int	block_size;

	/* Since sectors are immutable, cache can be used... */
	int	      cache_sector[CDFS_CACHE_SECTORS];
	unsigned char cache_block[CDFS_CACHE_SECTORS][2048];
	int	      cache_next;
};

static int cdfs_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int cdfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int cdfs_read(struct vnode* vnode, struct uio* uio);
static int cdfs_size(struct vnode* vnode, off_t* size);
static int cdfs_getattr(struct vnode* vnode, struct stat* stat);

static const struct vnode_ops cdfs_ops = {
    cdfs_lookup,
    cdfs_readdir,
    cdfs_read,
    NULL,
    cdfs_size,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    cdfs_getattr,
    NULL,
    NULL,
    NULL,
    NULL};

static int read_sector(struct cdfs_data* data, int sector, void* block) {
	struct buf b;
	int	   i;

	for(i = 0; i < CDFS_CACHE_SECTORS; i++) {
		if(data->cache_sector[i] == sector) {
			memcpy(block, data->cache_block[i], 2048);
			return 0;
		}
	}

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = sector * 4;
	b.data	 = block;
	b.bcount = 2048;
	b.flags	 = BUF_READ;

	data->sw->strategy(&b);

	if(b.flags & BUF_ERROR) {
		return b.error != 0 ? b.error : EIO;
	}

	i		      = data->cache_next;
	data->cache_next      = (data->cache_next + 1) % CDFS_CACHE_SECTORS;
	data->cache_sector[i] = sector;
	memcpy(data->cache_block[i], block, 2048);

	return 0;
}

static int cdfs_mount(struct mount* mount, dev_t dev) {
	struct vnode*	  vnode = vnode_alloc(VNODE_DIR, &cdfs_ops, mount);
	struct cdfs_data* data;
	int		  st;
	unsigned char*	  block	 = NULL;
	int		  s	 = 16;
	int		  opened = 0;
	int		  found	 = 0;
	int		  i;

	if(vnode == NULL) return ENOMEM;

	mount->root = vnode;
	mount->data = data = malloc(sizeof(*data));
	if(data == NULL) {
		vnode_put(vnode);

		return ENOMEM;
	}

	for(i = 0; i < CDFS_CACHE_SECTORS; i++) data->cache_sector[i] = -1;
	data->cache_next = 0;

	data->dev = dev;
	if((data->sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) {
		st = ENODEV;
		goto out;
	}

	if(data->sw->open != NULL && (st = data->sw->open(dev, O_RDONLY, 0)) != 0) {
		goto out;
	}

	opened = 1;

	block = malloc(2048);
	if(block == NULL) {
		st = ENOMEM;
		goto out;
	}

	do {
		if((st = read_sector(data, s, block)) != 0) {
			goto out;
		}

		if(memcmp(block + 1, "CD001", 5) != 0 || block[6] != 1) {
			st = EINVAL;
			goto out;
		}

		if(block[0] == 1) {
			data->vol_blocks = block[80] | (block[81] << 8) | (block[82] << 16) | ((unsigned int)block[83] << 24);
			data->block_size = block[128] | (block[129] << 8);
			if(data->block_size == 0) data->block_size = 2048;

			memcpy(&data->root, block + 156, block[156]);

			vnode->vfs.off = -1;

			found = 1;

			break;
		}

		s++;
	} while(block[0] != 255);

	if(!found) {
		st = EINVAL;
		goto out;
	}

	free(block);

	return 0;
out:
	if(block != NULL) free(block);
	if(opened && data->sw->close != NULL) data->sw->close(dev, O_RDONLY, 0);

	free(data);
	vnode_put(vnode);

	return st;
}

static int cdfs_unmount(struct mount* mount) {
	struct cdfs_data* data = mount->data;
	int		  st;

	if(data->sw->close != NULL && (st = data->sw->close(data->dev, O_RDONLY, 0)) != 0) {
		free(data);
		return st;
	}

	free(data);

	return 0;
}

static int cdfs_statfs(struct mount* mount, struct statfs* buf) {
	struct cdfs_data* data = mount->data;

	buf->f_flags  = MNT_RDONLY;
	buf->f_bsize  = data->block_size;
	buf->f_iosize = data->block_size;
	buf->f_blocks = data->vol_blocks;
	buf->f_bfree  = 0;
	buf->f_bavail = 0;
	buf->f_files  = 0;
	buf->f_ffree  = 0;

	return 0;
}

struct vfs_ops cdfs = {
    cdfs_mount,
    cdfs_unmount,
    cdfs_statfs};

#define CDFS_NM_CONTINUE 1
#define CDFS_NM_CURRENT	 2
#define CDFS_NM_PARENT	 4

struct cdfs_nm {
	char*  name;
	size_t size;
	int    len;
	int    found;
	int    done;
	int    special; /* 1: ".", 2: ".." */
	int    ce_lba;
	int    ce_off;
	int    ce_len;
};

static void cdfs_nm_walk(struct cdfs_nm* nm, const unsigned char* area, int len) {
	int off = 0;

	while(off + 4 <= len) {
		const unsigned char* entry = area + off;
		int		     elen  = entry[2];

		if(elen < 4 || off + elen > len) break;

		if(entry[0] == 'S' && entry[1] == 'T') break;

		if(entry[0] == 'N' && entry[1] == 'M' && elen >= 5) {
			int flags = entry[4];
			int n	  = elen - 5;

			nm->found = 1;

			if(flags & CDFS_NM_CURRENT) {
				nm->special = 1;
				nm->done    = 1;
			} else if(flags & CDFS_NM_PARENT) {
				nm->special = 2;
				nm->done    = 1;
			} else {
				if(nm->len + n > (int)nm->size - 1) n = (int)nm->size - 1 - nm->len;
				if(n > 0) {
					memcpy(nm->name + nm->len, entry + 5, n);
					nm->len += n;
				}

				if(!(flags & CDFS_NM_CONTINUE)) nm->done = 1;
			}
		} else if(entry[0] == 'C' && entry[1] == 'E' && elen >= 28 && nm->ce_lba < 0) {
			nm->ce_lba = ((struct cdfs_int32*)(entry + 4))->host;
			nm->ce_off = ((struct cdfs_int32*)(entry + 12))->host;
			nm->ce_len = ((struct cdfs_int32*)(entry + 20))->host;
		}

		off += elen;
	}
}

static int cdfs_nm_name(struct cdfs_data* data, struct cdfs_dir* cur, char* name, size_t size) {
	struct cdfs_nm	     nm;
	unsigned char*	     block = NULL;
	const unsigned char* rec   = (const unsigned char*)cur;
	int		     su	   = 33 + cur->name_len + ((cur->name_len % 2 == 0) ? 1 : 0);
	int		     guard;

	memset(&nm, 0, sizeof(nm));
	nm.name	  = name;
	nm.size	  = size;
	nm.ce_lba = -1;

	if(su < cur->rec_len) cdfs_nm_walk(&nm, rec + su, cur->rec_len - su);

	for(guard = 0; !nm.done && nm.ce_lba >= 0 && guard < 8; guard++) {
		int lba = nm.ce_lba;
		int off = nm.ce_off;
		int len = nm.ce_len;

		nm.ce_lba = -1;

		if(block == NULL) {
			block = malloc(2048);
			if(block == NULL) return -1;
		}

		while(len > 0 && !nm.done) {
			int n = 2048 - off;

			if(n > len) n = len;
			if(n <= 0) break;

			if(read_sector(data, lba, block) != 0) {
				free(block);
				return -1;
			}

			cdfs_nm_walk(&nm, block + off, n);

			len -= n;
			lba++;
			off = 0;
		}
	}

	if(block != NULL) free(block);

	if(!nm.done) return -1;

	if(nm.special == 1) {
		strcpy(name, ".");
		return 0;
	}

	if(nm.special == 2) {
		strcpy(name, "..");
		return 0;
	}

	if(!nm.found || nm.len == 0) return -1;

	name[nm.len] = 0;

	return 0;
}

static off_t cdfs_find(struct cdfs_data* data, struct cdfs_dir* dir, const char* match_name, int index, struct cdfs_dir* output, char* name, size_t name_size) {
	int	       i = 0, j;
	int	       st;
	unsigned char* block  = malloc(2048);
	int	       loaded = -1;
	off_t	       off    = 0;

	if(block == NULL) return -ENOMEM;

	while(off < dir->size.host) {
		struct cdfs_dir* cur;
		int		 sector = dir->lba.host + (int)(off / 2048);
		char		 fname[256];
		int		 exact;

		if(sector != loaded) {
			if((st = read_sector(data, sector, block)) != 0) {
				free(block);
				return -st;
			}
			loaded = sector;
		}

		if(block[off % 2048] == 0) {
			off += 2048 - (off % 2048);
			continue;
		}

		cur = (struct cdfs_dir*)(block + (off % 2048));

		if(cdfs_nm_name(data, cur, fname, sizeof(fname)) == 0) {
			exact = 1;
		} else {
			memcpy(fname, cur->name, cur->name_len);
			fname[cur->name_len] = 0;

			if(cur->name_len >= 2 && memcmp(fname + cur->name_len - 2, ";1", 2) == 0) fname[cur->name_len - 2] = 0;

			for(j = 0; fname[j] != 0; j++) {
				if(fname[j] >= 'A' && fname[j] <= 'Z') fname[j] = (char)(fname[j] + ('a' - 'A'));
			}

			exact = 0;
		}

		if(i == index || (match_name != NULL && (exact ? strcmp(match_name, fname) : strcasecmp(match_name, fname)) == 0)) {
			if(name != NULL) snprintf(name, name_size, "%s", fname);
			if(output != NULL) *output = *cur;

			free(block);

			return dir->lba.host * 2048 + off;
		}

		off += cur->rec_len;

		i++;
	}

	free(block);

	return -ENOENT;
}

static int cdfs_file_record(struct cdfs_data* data, struct vnode* vnode, unsigned char* block, struct cdfs_dir** result) {
	int st;

	if((st = read_sector(data, (int)(vnode->vfs.off / 2048), block)) != 0) return st;

	*result = (struct cdfs_dir*)(block + (vnode->vfs.off % 2048));

	return 0;
}

static int cdfs_read(struct vnode* vnode, struct uio* uio) {
	struct cdfs_data* data = (struct cdfs_data*)vnode->mount->data;
	struct cdfs_dir*  rec;
	unsigned char*	  block;
	off_t		  lba;
	off_t		  size;
	int		  st;

	block = malloc(2048);
	if(block == NULL) return ENOMEM;

	if((st = cdfs_file_record(data, vnode, block, &rec)) != 0) {
		free(block);
		return st;
	}

	lba  = rec->lba.host;
	size = rec->size.host;

	while(uio->uio_resid > 0 && uio->uio_offset < size) {
		int    sector = (int)(lba + uio->uio_offset / 2048);
		size_t off    = (size_t)(uio->uio_offset % 2048);
		size_t n      = 2048 - off;

		if(n > uio->uio_resid) n = uio->uio_resid;
		if(n > (size_t)(size - uio->uio_offset)) n = (size_t)(size - uio->uio_offset);

		if((st = read_sector(data, sector, block)) != 0) {
			free(block);
			return st;
		}

		if((st = uiomove(block + off, n, uio)) != 0) {
			free(block);
			return st;
		}
	}

	free(block);

	return 0;
}

static int cdfs_size(struct vnode* vnode, off_t* size) {
	struct cdfs_data* data = (struct cdfs_data*)vnode->mount->data;
	struct cdfs_dir*  rec;
	unsigned char*	  block;
	int		  st;

	block = malloc(2048);
	if(block == NULL) return ENOMEM;

	if((st = cdfs_file_record(data, vnode, block, &rec)) != 0) {
		free(block);
		return st;
	}

	*size = rec->size.host;

	free(block);

	return 0;
}

static time_t cdfs_date_to_time(const unsigned char* date) {
	int	     year, month, day, y, era;
	unsigned int yoe, doy, doe;
	long	     days;

	if(date[1] < 1 || date[1] > 12 || date[2] < 1 || date[2] > 31) return 0;

	year  = 1900 + date[0];
	month = date[1];
	day   = date[2];

	y    = year - (month <= 2);
	era  = (y >= 0 ? y : y - 399) / 400;
	yoe  = (unsigned int)(y - era * 400);
	doy  = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
	doe  = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	days = (long)era * 146097 + (long)doe - 719468;

	return (time_t)(days * 86400 + date[3] * 3600 + date[4] * 60 + date[5]);
}

static int cdfs_getattr(struct vnode* vnode, struct stat* stat) {
	struct cdfs_data* data = (struct cdfs_data*)vnode->mount->data;
	struct cdfs_dir*  rec;
	unsigned char*	  block;
	int		  st;

	memset(stat, 0, sizeof(*stat));

	stat->st_nlink = 1;

	if(vnode->type == VNODE_DIR) {
		stat->st_mode = S_IFDIR | 0555;
		stat->st_ino  = vnode->vfs.off < 0 ? 2 : (ino_t)vnode->vfs.off * 2048;

		if(vnode->vfs.off < 0) stat->st_mtime = cdfs_date_to_time(data->root.date);

		return 0;
	}

	block = malloc(2048);
	if(block == NULL) return ENOMEM;

	if((st = cdfs_file_record(data, vnode, block, &rec)) != 0) {
		free(block);
		return st;
	}

	stat->st_mode	= S_IFREG | 0555;
	stat->st_ino	= (ino_t)vnode->vfs.off;
	stat->st_size	= rec->size.host;
	stat->st_mtime	= cdfs_date_to_time(rec->date);
	stat->st_blocks = (stat->st_size + 511) / 512;

	free(block);

	return 0;
}

static int cdfs_lookup(struct vnode* dir, const char* name, struct vnode** result) {
	struct cdfs_data* data;
	struct cdfs_dir	  cddir, tdir;
	off_t		  off;
	int		  st;
	struct vnode*	  vnode;
	enum vtype	  type;

	if(dir->type != VNODE_DIR || dir->ops != &cdfs_ops) return ENOENT;

	data = dir->mount->data;

	if(dir->vfs.off < 0) {
		cddir = data->root;
	} else {
		unsigned char* block = malloc(2048);

		if(block == NULL) return ENOMEM;

		if((st = read_sector(data, dir->vfs.off, block)) != 0) {
			free(block);
			return st;
		}

		memcpy(&cddir, block, block[0]);

		free(block);
	}

	if((off = cdfs_find(data, &cddir, name, -1, &tdir, NULL, 0)) < 0) return -off;

	if(tdir.flags & (1 << 1)) {
		type = VNODE_DIR;
	} else {
		type = VNODE_REG;
	}

	vnode = vnode_alloc(type, &cdfs_ops, dir->mount);
	if(vnode == NULL) return ENOMEM;

	if(type == VNODE_DIR) {
		vnode->vfs.off = tdir.lba.host;
	} else {
		vnode->vfs.off = off;
	}

	*result = vnode;

	return 0;
}

static int cdfs_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size) {
	struct cdfs_data* data;
	struct cdfs_dir	  cddir;
	off_t		  off;
	int		  st;

	if(dir->type != VNODE_DIR || dir->ops != &cdfs_ops) return ENOENT;

	data = dir->mount->data;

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

	if(dir->vfs.off < 0) {
		cddir = data->root;
	} else {
		unsigned char* block = malloc(2048);

		if(block == NULL) return ENOMEM;

		if((st = read_sector(data, dir->vfs.off, block)) != 0) {
			free(block);
			return st;
		}

		memcpy(&cddir, block, block[0]);

		free(block);
	}

	if((off = cdfs_find(data, &cddir, NULL, index, NULL, name, name_size)) < 0) return -off;

	*ino = off;

	return 0;
}
