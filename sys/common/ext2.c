#include <sys/ext2.h>
#include <sys/bdev.h>
#include <sys/buf.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/mutex.h>
#include <sys/proc.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <sys/endian.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define EXT2_SUPER_MAGIC 0xEF53

struct ext2_superblock {
	unsigned int   s_inodes_count;
	unsigned int   s_blocks_count;
	unsigned int   s_r_blocks_count;
	unsigned int   s_free_blocks_count;
	unsigned int   s_free_inodes_count;
	unsigned int   s_first_data_block;
	unsigned int   s_log_block_size;
	unsigned int   s_log_frag_size;
	unsigned int   s_blocks_per_group;
	unsigned int   s_frags_per_group;
	unsigned int   s_inodes_per_group;
	unsigned int   s_mtime;
	unsigned int   s_wtime;
	unsigned short s_mnt_count;
	unsigned short s_max_mnt_count;
	unsigned short s_magic;
	unsigned short s_state;
	unsigned short s_errors;
	unsigned short s_minor_rev_level;
	unsigned int   s_lastcheck;
	unsigned int   s_checkinterval;
	unsigned int   s_creator_os;
	unsigned int   s_rev_level;
	unsigned short s_def_resuid;
	unsigned short s_def_resgid;
	// -- Extended Superblock Fields --
	unsigned int   s_first_ino;
	unsigned short s_inode_size;
	unsigned short s_block_group_nr;
	unsigned int   s_feature_compat;
	unsigned int   s_feature_incompat;
	unsigned int   s_feature_ro_compat;
	unsigned char  s_uuid[16];
	char	       s_volume_name[16];
	char	       s_last_mounted[64];
	unsigned int   s_algo_bitmap;
	// -- Performance Hints --
	unsigned char  s_prealloc_blocks;
	unsigned char  s_prealloc_dir_blocks;
	unsigned short s_padding1;
	// -- Journaling Support --
	unsigned char s_journal_uuid[16];
	unsigned int  s_journal_inum;
	unsigned int  s_journal_dev;
	unsigned int  s_last_orphan;
	// -- Directory Indexing Support --
	unsigned int  s_hash_seed[4];
	unsigned char s_def_hash_version;
	unsigned char s_padding2[3];
	// -- Other --
	unsigned int  s_default_mount_opts;
	unsigned int  s_first_meta_bg;
	unsigned char s_unused[760];
} __packed;

struct ext2_group_desc {
	unsigned int   bg_block_bitmap;
	unsigned int   bg_inode_bitmap;
	unsigned int   bg_inode_table;
	unsigned short bg_free_blocks_count;
	unsigned short bg_free_inodes_count;
	unsigned short bg_used_dirs_count;
	unsigned short bg_pad;
	unsigned char  bg_reserved[12];
} __packed;

#define EXT2_S_IFSOCK 0xC000
#define EXT2_S_IFLNK  0xA000
#define EXT2_S_IFREG  0x8000
#define EXT2_S_IFBLK  0x6000
#define EXT2_S_IFDIR  0x4000
#define EXT2_S_IFCHR  0x2000
#define EXT2_S_IFIFO  0x1000

struct ext2_inode {
	unsigned short i_mode;
	unsigned short i_uid;
	unsigned int   i_size;
	unsigned int   i_atime;
	unsigned int   i_ctime;
	unsigned int   i_mtime;
	unsigned int   i_dtime;
	unsigned short i_gid;
	unsigned short i_links_count;
	unsigned int   i_blocks;
	unsigned int   i_flags;
	unsigned int   i_osd1;
	unsigned int   i_block[15];
	unsigned int   i_generation;
	unsigned int   i_file_acl;
	unsigned int   i_dir_acl;
	unsigned int   i_faddr;
	unsigned char  i_osd2[12];
} __packed;

struct ext2_dirent {
	unsigned int   inode;
	unsigned short rec_len;
	unsigned char  name_len;
	unsigned char  file_type;
	char	       name[1];
} __packed;

#define EXT2_FT_UNKNOWN	 0
#define EXT2_FT_REG_FILE 1
#define EXT2_FT_DIR	 2
#define EXT2_FT_CHRDEV	 3
#define EXT2_FT_BLKDEV	 4
#define EXT2_FT_FIFO	 5
#define EXT2_FT_SOCK	 6
#define EXT2_FT_SYMLINK	 7

#define EXT2_INODE_CACHE 32

struct ext2_inode_cache {
	unsigned int	  inum;
	struct ext2_inode inode;
};

struct ext2_inode_ref {
	unsigned int	       ino;
	unsigned int	       refs;
	int		       orphan; /* links_count reached 0 while referenced */
	int		       is_dir;
	struct ext2_inode_ref* next;
};

struct ext2_data {
	dev_t			dev;
	struct bdevsw*		sw;
	struct ext2_superblock	sb;
	struct ext2_group_desc* bgd;
	unsigned int		block_size;
	unsigned int		groups_count;
	unsigned int		inode_size;
	unsigned int		bgd_start;
	unsigned int		block_rotor;
	unsigned int		inode_rotor;
	mutex_t			lock;
	spinlock_t		refs_lock;
	struct ext2_inode_ref*	refs;
	struct ext2_inode_ref*	refs_free;

	struct ext2_inode_cache inode_cache[EXT2_INODE_CACHE];

	/* cached directory block for sequential readdir */
	unsigned int   dir_block;
	unsigned char* dir_buffer;

	/* cached indirect block contents, invalidated on writes */
	unsigned int  ind_key;
	unsigned int  dind_key;
	unsigned int  dind_sub_key;
	unsigned int* ind;
	unsigned int* dind;
	unsigned int* dind_sub;
};

static int  ext2_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int  ext2_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int  ext2_read(struct vnode* vnode, struct uio* uio);
static int  ext2_write(struct vnode* vnode, struct uio* uio);
static int  ext2_size(struct vnode* vnode, off_t* size);
static int  ext2_create(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
static int  ext2_mkdir(struct vnode* dir, const char* name, mode_t mode, struct vnode** result);
static int  ext2_remove(struct vnode* dir, const char* name);
static int  ext2_rmdir(struct vnode* dir, const char* name);
static int  ext2_rename(struct vnode* dir, const char* name, struct vnode* newdir, const char* newname);
static int  ext2_truncate(struct vnode* vnode, off_t size);
static int  ext2_getattr(struct vnode* vnode, struct stat* stat);
static int  ext2_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which);
static int  ext2_readlink(struct vnode* vnode, char* buf, size_t size, size_t* len);
static int  ext2_symlink(struct vnode* dir, const char* name, const char* target);
static int  ext2_link(struct vnode* dir, const char* name, struct vnode* target);
static int  ext2_mknod(struct vnode* dir, const char* name, mode_t mode, dev_t dev, struct vnode** result);
static void ext2_release(struct vnode* vnode);

static const struct vnode_ops ext2_ops = {
    ext2_lookup,
    ext2_readdir,
    ext2_read,
    ext2_write,
    ext2_size,
    ext2_create,
    ext2_mkdir,
    ext2_remove,
    ext2_rmdir,
    ext2_rename,
    ext2_truncate,
    ext2_getattr,
    ext2_setattr,
    ext2_release,
    ext2_readlink,
    ext2_symlink,
    ext2_link,
    ext2_mknod};

static int ext2_read_block(struct ext2_data* data, unsigned int block, void* buffer) {
	struct buf b;

	if(block == 0) {
		memset(buffer, 0, data->block_size);
		return 0;
	}

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = block * (data->block_size / 512);
	b.data	 = buffer;
	b.bcount = data->block_size;
	b.flags	 = BUF_READ;

	data->sw->strategy(&b);

	if(b.flags & BUF_ERROR) return b.error != 0 ? b.error : EIO;

	return 0;
}

static int ext2_read_blocks(struct ext2_data* data, unsigned int block, void* buffer, unsigned int count) {
	struct buf b;

	if(count == 0) return 0;

	if(block == 0) {
		memset(buffer, 0, data->block_size * count);
		return 0;
	}

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = block * (data->block_size / 512);
	b.data	 = buffer;
	b.bcount = data->block_size * count;
	b.flags	 = BUF_READ;

	data->sw->strategy(&b);

	if(b.flags & BUF_ERROR) return b.error != 0 ? b.error : EIO;

	return 0;
}

static void ext2_invalidate_caches(struct ext2_data* data) {
	unsigned int i;

	for(i = 0; i < EXT2_INODE_CACHE; i++) data->inode_cache[i].inum = 0;

	data->ind_key	   = 0;
	data->dind_key	   = 0;
	data->dind_sub_key = 0;
}

static int ext2_write_block(struct ext2_data* data, unsigned int block, void* buffer) {
	struct buf b;

	if(block == data->dir_block) data->dir_block = 0;

	if(block == 0) return EIO;

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = block * (data->block_size / 512);
	b.data	 = buffer;
	b.bcount = data->block_size;
	b.flags	 = BUF_WRITE;

	data->sw->strategy(&b);

	ext2_invalidate_caches(data);

	if(b.flags & BUF_ERROR) return b.error != 0 ? b.error : EIO;

	return 0;
}

static int ext2_write_super(struct ext2_data* data) {
	struct buf     b;
	unsigned char* sb;
	int	       error = 0;

	sb = malloc(1024);
	if(sb == NULL) return ENOMEM;

	memset(sb, 0, 1024);
	memcpy(sb, &data->sb, sizeof(data->sb));

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = 2;
	b.data	 = sb;
	b.bcount = 1024;
	b.flags	 = BUF_WRITE;

	data->sw->strategy(&b);

	if(b.flags & BUF_ERROR) error = b.error != 0 ? b.error : EIO;

	free(sb);
	return error;
}

static int ext2_write_bgd(struct ext2_data* data, unsigned int group) {
	unsigned int index = (group * sizeof(struct ext2_group_desc)) / data->block_size;

	return ext2_write_block(data, data->bgd_start + index, (unsigned char*)data->bgd + index * data->block_size);
}

static int ext2_alloc_block(struct ext2_data* data, unsigned int* result) {
	unsigned int   first_data = ltohl(data->sb.s_first_data_block);
	unsigned int   bpg	  = ltohl(data->sb.s_blocks_per_group);
	unsigned int   total	  = ltohl(data->sb.s_blocks_count);
	unsigned int   start_group;
	unsigned int   g;
	unsigned char* bitmap;
	int	       error;

	bitmap = malloc(data->block_size);
	if(bitmap == NULL) return ENOMEM;

	start_group = 0;
	if(data->block_rotor >= first_data) start_group = (data->block_rotor - first_data) / bpg;
	if(start_group >= data->groups_count) start_group = 0;

	for(g = 0; g < data->groups_count; g++) {
		unsigned int group = (start_group + g) % data->groups_count;
		unsigned int base  = first_data + group * bpg;
		unsigned int count;
		unsigned int start = 0;
		unsigned int i;

		if(base >= total) continue;
		count = total - base;
		if(count > bpg) count = bpg;

		if(group == start_group && data->block_rotor >= base) start = data->block_rotor - base;

		error = ext2_read_block(data, ltohl(data->bgd[group].bg_block_bitmap), bitmap);
		if(error != 0) {
			free(bitmap);
			return error;
		}

		for(i = start; i < count; i++) {
			if((bitmap[i / 8] & (1 << (i % 8))) == 0) {
				unsigned int block = base + i;

				bitmap[i / 8] |= (1 << (i % 8));

				error = ext2_write_block(data, ltohl(data->bgd[group].bg_block_bitmap), bitmap);
				if(error != 0) break;

				data->bgd[group].bg_free_blocks_count = htols(ltohs(data->bgd[group].bg_free_blocks_count) - 1);
				if((error = ext2_write_bgd(data, group)) != 0) break;

				data->sb.s_free_blocks_count = htoll(ltohl(data->sb.s_free_blocks_count) - 1);
				if((error = ext2_write_super(data)) != 0) break;

				data->block_rotor = block;
				*result		  = block;

				free(bitmap);
				return 0;
			}
		}
		if(error != 0) {
			free(bitmap);
			return error;
		}
	}

	free(bitmap);
	return ENOSPC;
}

static int ext2_free_block(struct ext2_data* data, unsigned int block) {
	unsigned int   first_data = ltohl(data->sb.s_first_data_block);
	unsigned int   bpg	  = ltohl(data->sb.s_blocks_per_group);
	unsigned int   total	  = ltohl(data->sb.s_blocks_count);
	unsigned int   group;
	unsigned int   bit;
	unsigned char* bitmap;
	int	       error;

	if(block < first_data || block >= total) return EINVAL;

	group = (block - first_data) / bpg;
	bit   = (block - first_data) % bpg;

	bitmap = malloc(data->block_size);
	if(bitmap == NULL) return ENOMEM;

	error = ext2_read_block(data, ltohl(data->bgd[group].bg_block_bitmap), bitmap);
	if(error != 0) {
		free(bitmap);
		return error;
	}

	if((bitmap[bit / 8] & (1 << (bit % 8))) == 0) {
		free(bitmap);
		return 0;
	}

	bitmap[bit / 8] &= ~(1 << (bit % 8));

	error = ext2_write_block(data, ltohl(data->bgd[group].bg_block_bitmap), bitmap);
	free(bitmap);
	if(error != 0) return error;

	data->bgd[group].bg_free_blocks_count = htols(ltohs(data->bgd[group].bg_free_blocks_count) + 1);
	if((error = ext2_write_bgd(data, group)) != 0) return error;

	data->sb.s_free_blocks_count = htoll(ltohl(data->sb.s_free_blocks_count) + 1);
	if((error = ext2_write_super(data)) != 0) return error;

	if(data->block_rotor > block) data->block_rotor = block;

	return 0;
}

static int ext2_alloc_inode(struct ext2_data* data, int is_dir, unsigned int* result) {
	unsigned int   ipg	 = ltohl(data->sb.s_inodes_per_group);
	unsigned int   first_ino = ltohl(data->sb.s_first_ino);
	unsigned int   start_group;
	unsigned int   g;
	unsigned char* bitmap;
	int	       error;

	bitmap = malloc(data->block_size);
	if(bitmap == NULL) return ENOMEM;

	start_group = 0;
	if(data->inode_rotor > 0) start_group = (data->inode_rotor - 1) / ipg;
	if(start_group >= data->groups_count) start_group = 0;

	for(g = 0; g < data->groups_count; g++) {
		unsigned int group = (start_group + g) % data->groups_count;
		unsigned int start = 0;
		unsigned int i;

		if(group == 0 && first_ino > 0) start = first_ino - 1;
		if(group == start_group && data->inode_rotor > 0) {
			unsigned int r = (data->inode_rotor - 1) % ipg;

			if(r > start) start = r;
		}

		error = ext2_read_block(data, ltohl(data->bgd[group].bg_inode_bitmap), bitmap);
		if(error != 0) {
			free(bitmap);
			return error;
		}

		for(i = start; i < ipg; i++) {
			if((bitmap[i / 8] & (1 << (i % 8))) == 0) {
				unsigned int ino = group * ipg + i + 1;

				bitmap[i / 8] |= (1 << (i % 8));

				error = ext2_write_block(data, ltohl(data->bgd[group].bg_inode_bitmap), bitmap);
				if(error != 0) break;

				data->bgd[group].bg_free_inodes_count = htols(ltohs(data->bgd[group].bg_free_inodes_count) - 1);
				if(is_dir) data->bgd[group].bg_used_dirs_count = htols(ltohs(data->bgd[group].bg_used_dirs_count) + 1);
				if((error = ext2_write_bgd(data, group)) != 0) break;

				data->sb.s_free_inodes_count = htoll(ltohl(data->sb.s_free_inodes_count) - 1);
				if((error = ext2_write_super(data)) != 0) break;

				data->inode_rotor = ino;
				*result		  = ino;

				free(bitmap);
				return 0;
			}
		}
		if(error != 0) {
			free(bitmap);
			return error;
		}
	}

	free(bitmap);
	return ENOSPC;
}

static int ext2_free_inode(struct ext2_data* data, unsigned int ino, int is_dir) {
	unsigned int   ipg = ltohl(data->sb.s_inodes_per_group);
	unsigned int   group;
	unsigned int   bit;
	unsigned char* bitmap;
	int	       error;

	if(ino == 0) return EINVAL;

	group = (ino - 1) / ipg;
	bit   = (ino - 1) % ipg;

	bitmap = malloc(data->block_size);
	if(bitmap == NULL) return ENOMEM;

	error = ext2_read_block(data, ltohl(data->bgd[group].bg_inode_bitmap), bitmap);
	if(error != 0) {
		free(bitmap);
		return error;
	}

	if((bitmap[bit / 8] & (1 << (bit % 8))) == 0) {
		free(bitmap);
		return 0;
	}

	bitmap[bit / 8] &= ~(1 << (bit % 8));

	error = ext2_write_block(data, ltohl(data->bgd[group].bg_inode_bitmap), bitmap);
	free(bitmap);
	if(error != 0) return error;

	data->bgd[group].bg_free_inodes_count = htols(ltohs(data->bgd[group].bg_free_inodes_count) + 1);
	if(is_dir) data->bgd[group].bg_used_dirs_count = htols(ltohs(data->bgd[group].bg_used_dirs_count) - 1);
	if((error = ext2_write_bgd(data, group)) != 0) return error;

	data->sb.s_free_inodes_count = htoll(ltohl(data->sb.s_free_inodes_count) + 1);
	if((error = ext2_write_super(data)) != 0) return error;

	if(data->inode_rotor > ino) data->inode_rotor = ino;

	return 0;
}

static int ext2_read_inode(struct ext2_data* data, unsigned int inode_num, struct ext2_inode* inode) {
	unsigned int		 group	= (inode_num - 1) / ltohl(data->sb.s_inodes_per_group);
	unsigned int		 index	= (inode_num - 1) % ltohl(data->sb.s_inodes_per_group);
	unsigned int		 block	= ltohl(data->bgd[group].bg_inode_table) + (index * data->inode_size) / data->block_size;
	unsigned int		 offset = (index * data->inode_size) % data->block_size;
	struct ext2_inode_cache* cache	= &data->inode_cache[inode_num % EXT2_INODE_CACHE];
	unsigned char*		 buffer;
	int			 error;

	if(cache->inum == inode_num) {
		memcpy(inode, &cache->inode, sizeof(*inode));
		return 0;
	}

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	error = ext2_read_block(data, block, buffer);
	if(error != 0) {
		free(buffer);
		return error;
	}

	memcpy(inode, buffer + offset, sizeof(struct ext2_inode));
	free(buffer);

	cache->inum = inode_num;
	memcpy(&cache->inode, inode, sizeof(*inode));

	return 0;
}

static int ext2_write_inode(struct ext2_data* data, unsigned int inode_num, struct ext2_inode* inode) {
	unsigned int   group  = (inode_num - 1) / ltohl(data->sb.s_inodes_per_group);
	unsigned int   index  = (inode_num - 1) % ltohl(data->sb.s_inodes_per_group);
	unsigned int   block  = ltohl(data->bgd[group].bg_inode_table) + (index * data->inode_size) / data->block_size;
	unsigned int   offset = (index * data->inode_size) % data->block_size;
	unsigned char* buffer;
	int	       error;

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	error = ext2_read_block(data, block, buffer);
	if(error != 0) {
		free(buffer);
		return error;
	}

	memcpy(buffer + offset, inode, sizeof(struct ext2_inode));

	error = ext2_write_block(data, block, buffer);

	if(error == 0) {
		struct ext2_inode_cache* cache = &data->inode_cache[inode_num % EXT2_INODE_CACHE];

		cache->inum = inode_num;
		memcpy(&cache->inode, inode, sizeof(*inode));
	}

	free(buffer);
	return error;
}

static unsigned int ext2_get_block_address(struct ext2_data* data, struct ext2_inode* inode, unsigned int logical_block) {
	unsigned int p_per_b = data->block_size / 4;
	unsigned int key;
	unsigned int sub;
	unsigned int phys;

	if(logical_block < 12) {
		return ltohl(inode->i_block[logical_block]);
	}
	logical_block -= 12;

	if(logical_block < p_per_b) {
		key = ltohl(inode->i_block[12]);
		if(key == 0) return 0;

		if(data->ind_key != key) {
			if(ext2_read_block(data, key, data->ind) != 0) return 0;
			data->ind_key = key;
		}

		return ltohl(data->ind[logical_block]);
	}
	logical_block -= p_per_b;

	if(logical_block < p_per_b * p_per_b) {
		key = ltohl(inode->i_block[13]);
		if(key == 0) return 0;

		if(data->dind_key != key) {
			if(ext2_read_block(data, key, data->dind) != 0) return 0;
			data->dind_key = key;
		}

		sub = ltohl(data->dind[logical_block / p_per_b]);
		if(sub == 0) return 0;

		if(data->dind_sub_key != sub) {
			if(ext2_read_block(data, sub, data->dind_sub) != 0) return 0;
			data->dind_sub_key = sub;
		}

		phys = ltohl(data->dind_sub[logical_block % p_per_b]);
		return phys;
	}

	return 0;
}

#define EXT2_READ_RUN 16

static int ext2_read(struct vnode* vnode, struct uio* uio) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	off_t		  offset = uio->uio_offset;
	size_t		  size;
	unsigned int	  block_start;
	unsigned int	  block_end;
	unsigned int	  offset_in_block;
	unsigned char*	  temp;
	unsigned int	  run_max    = EXT2_READ_RUN;
	size_t		  total_read = 0;
	unsigned int	  b;
	int		  error;

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) return error;

	if(offset < 0) return EINVAL;
	if(offset >= (off_t)ltohl(inode.i_size)) return 0;
	if(offset + uio->uio_resid > (off_t)ltohl(inode.i_size))
		size = ltohl(inode.i_size) - offset;
	else
		size = uio->uio_resid;

	if(size == 0) return 0;

	block_start	= offset / data->block_size;
	block_end	= (offset + size - 1) / data->block_size;
	offset_in_block = offset % data->block_size;

	temp = malloc(data->block_size * run_max);
	if(temp == NULL) {
		run_max = 1;
		temp	= malloc(data->block_size);
		if(temp == NULL) return ENOMEM;
	}

	b = block_start;

	while(b <= block_end) {
		unsigned int phys = ext2_get_block_address(data, &inode, b);
		unsigned int run  = 1;
		unsigned int k;

		while(run < run_max && b + run <= block_end) {
			if(phys == 0 || ext2_get_block_address(data, &inode, b + run) != phys + run) break;
			run++;
		}

		if(phys == 0)
			memset(temp, 0, data->block_size * run);
		else {
			error = ext2_read_blocks(data, phys, temp, run);
			if(error != 0) {
				free(temp);
				return error;
			}
		}

		for(k = 0; k < run; k++) {
			unsigned int copy_offset = (b + k == block_start) ? offset_in_block : 0;
			unsigned int copy_size	 = data->block_size - copy_offset;

			if(total_read + copy_size > size) copy_size = size - total_read;

			error = uiomove(temp + k * data->block_size + copy_offset, copy_size, uio);
			if(error != 0) {
				free(temp);
				return error;
			}

			total_read += copy_size;
			if(total_read >= size) break;
		}

		b += run;
	}

	free(temp);

	return 0;
}

static void ext2_blocks_add(struct ext2_data* data, struct ext2_inode* inode, int delta) {
	inode->i_blocks = htoll((unsigned int)((int)ltohl(inode->i_blocks) + delta * (int)(data->block_size / 512)));
}

static int ext2_get_indirect(struct ext2_data* data, struct ext2_inode* inode, int slot, int alloc, unsigned int* phys) {
	unsigned int   p = ltohl(inode->i_block[slot]);
	unsigned char* buf;
	int	       error;

	*phys = 0;

	if(p != 0) {
		*phys = p;
		return 0;
	}

	if(!alloc) return 0;

	error = ext2_alloc_block(data, &p);
	if(error != 0) return error;

	buf = malloc(data->block_size);
	if(buf == NULL) {
		ext2_free_block(data, p);
		return ENOMEM;
	}

	memset(buf, 0, data->block_size);
	error = ext2_write_block(data, p, buf);
	free(buf);

	if(error != 0) {
		ext2_free_block(data, p);
		return error;
	}

	inode->i_block[slot] = htoll(p);
	ext2_blocks_add(data, inode, 1);

	*phys = p;
	return 0;
}

static int ext2_map_in_block(struct ext2_data* data, struct ext2_inode* inode, unsigned int ind_phys, unsigned int index, int alloc, unsigned int* phys, int* is_new) {
	unsigned int* buf;
	unsigned int  p;
	int	      error;

	*phys = 0;

	buf = malloc(data->block_size);
	if(buf == NULL) return ENOMEM;

	error = ext2_read_block(data, ind_phys, buf);
	if(error != 0) {
		free(buf);
		return error;
	}

	p = ltohl(buf[index]);

	if(p == 0 && alloc) {
		error = ext2_alloc_block(data, &p);
		if(error == 0) {
			buf[index] = htoll(p);

			error = ext2_write_block(data, ind_phys, buf);
			if(error == 0) {
				ext2_blocks_add(data, inode, 1);
				if(is_new != NULL) *is_new = 1;
			} else {
				ext2_free_block(data, p);
				p = 0;
			}
		}
	}

	free(buf);

	if(error == 0) *phys = p;
	return error;
}

static int ext2_block_map(struct ext2_data* data, struct ext2_inode* inode, unsigned int logical, int alloc, unsigned int* phys, int* is_new) {
	unsigned int  p_per_b = data->block_size / 4;
	unsigned int  ind_phys;
	unsigned int  sub_phys;
	unsigned int* root;
	unsigned int  entry;
	int	      error;

	*phys = 0;
	if(is_new != NULL) *is_new = 0;

	if(logical < 12) {
		unsigned int p = ltohl(inode->i_block[logical]);

		if(p == 0 && alloc) {
			error = ext2_alloc_block(data, &p);
			if(error != 0) return error;

			inode->i_block[logical] = htoll(p);
			ext2_blocks_add(data, inode, 1);
			if(is_new != NULL) *is_new = 1;
		}

		*phys = p;
		return 0;
	}
	logical -= 12;

	if(logical < p_per_b) {
		error = ext2_get_indirect(data, inode, 12, alloc, &ind_phys);
		if(error != 0) return error;
		if(ind_phys == 0) return 0;

		return ext2_map_in_block(data, inode, ind_phys, logical, alloc, phys, is_new);
	}
	logical -= p_per_b;

	if(logical >= p_per_b * p_per_b) return alloc ? EFBIG : 0;

	error = ext2_get_indirect(data, inode, 13, alloc, &ind_phys);
	if(error != 0) return error;
	if(ind_phys == 0) return 0;

	root = malloc(data->block_size);
	if(root == NULL) return ENOMEM;

	error = ext2_read_block(data, ind_phys, root);
	if(error != 0) {
		free(root);
		return error;
	}

	entry	 = logical / p_per_b;
	sub_phys = ltohl(root[entry]);

	if(sub_phys == 0 && alloc) {
		unsigned char* zero;

		error = ext2_alloc_block(data, &sub_phys);
		if(error != 0) {
			free(root);
			return error;
		}

		zero = malloc(data->block_size);
		if(zero == NULL) {
			ext2_free_block(data, sub_phys);
			free(root);
			return ENOMEM;
		}

		memset(zero, 0, data->block_size);
		error = ext2_write_block(data, sub_phys, zero);
		free(zero);

		if(error != 0) {
			ext2_free_block(data, sub_phys);
			free(root);
			return error;
		}

		root[entry] = htoll(sub_phys);

		error = ext2_write_block(data, ind_phys, root);
		if(error != 0) {
			ext2_free_block(data, sub_phys);
			free(root);
			return error;
		}

		ext2_blocks_add(data, inode, 1);
	}

	free(root);

	if(sub_phys == 0) return 0;

	return ext2_map_in_block(data, inode, sub_phys, logical % p_per_b, alloc, phys, is_new);
}

static int ext2_write(struct vnode* vnode, struct uio* uio) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	struct ext2_inode orig;
	off_t		  start = uio->uio_offset;
	size_t		  total = uio->uio_resid;
	size_t		  done	= 0;
	unsigned char*	  temp;
	int		  error = 0;

	if(start < 0) return EINVAL;
	if(total == 0) return 0;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) {
		mutex_unlock(&data->lock);
		return error;
	}

	orig = inode;

	temp = malloc(data->block_size);
	if(temp == NULL) {
		mutex_unlock(&data->lock);
		return ENOMEM;
	}

	while(done < total) {
		unsigned int logical = (unsigned int)((start + (off_t)done) / (off_t)data->block_size);
		unsigned int off_in  = (unsigned int)((start + (off_t)done) % (off_t)data->block_size);
		size_t	     n	     = data->block_size - off_in;
		unsigned int phys;
		int	     is_new = 0;

		if(n > total - done) n = total - done;

		error = ext2_block_map(data, &inode, logical, 1, &phys, &is_new);
		if(error != 0) break;

		if(is_new) {
			memset(temp, 0, data->block_size);
		} else {
			error = ext2_read_block(data, phys, temp);
			if(error != 0) break;
		}

		error = uiomove(temp + off_in, n, uio);
		if(error != 0) break;

		error = ext2_write_block(data, phys, temp);
		if(error != 0) {
			uio->uio_offset -= (off_t)n;
			uio->uio_resid += n;
			break;
		}

		done += n;
	}

	if(done > 0) {
		struct timeval now;

		if(start + (off_t)done > (off_t)ltohl(inode.i_size))
			inode.i_size = htoll((unsigned int)(start + (off_t)done));

		microtime(&now);
		inode.i_mtime = htoll((unsigned int)now.tv_sec);
		inode.i_ctime = htoll((unsigned int)now.tv_sec);
	}

	if(done > 0 || memcmp(&inode, &orig, sizeof(inode)) != 0) {
		int werr = ext2_write_inode(data, vnode->data.dev, &inode);

		if(error == 0) error = werr;
	}

	free(temp);
	mutex_unlock(&data->lock);

	return error;
}

static unsigned int ext2_count_ptr_entries(struct ext2_data* data, unsigned int* buf) {
	unsigned int i;
	unsigned int n = 0;

	for(i = 0; i < data->block_size / 4; i++)
		if(ltohl(buf[i]) != 0) n++;

	return n;
}

static int ext2_free_ptr_entries(struct ext2_data* data, unsigned int* buf) {
	unsigned int i;
	int	     error = 0;

	for(i = 0; i < data->block_size / 4; i++) {
		unsigned int p = ltohl(buf[i]);

		if(p != 0) {
			int e = ext2_free_block(data, p);

			if(error == 0) error = e;
		}
	}

	return error;
}

static int ext2_truncate_inode(struct ext2_data* data, unsigned int ino, struct ext2_inode* inodep, off_t size) {
	struct ext2_inode inode = *inodep;
	unsigned int	  bs;
	unsigned int	  p_per_b;
	unsigned int	  old_size;
	unsigned char*	  buf	= NULL;
	unsigned char*	  buf2	= NULL;
	unsigned char*	  buf3	= NULL;
	int		  error = 0;

	if(size < 0) return EINVAL;

	bs	 = data->block_size;
	p_per_b	 = bs / 4;
	old_size = ltohl(inode.i_size);

	if(size == (off_t)old_size) return 0;

	buf  = malloc(bs);
	buf2 = malloc(bs);
	if(buf == NULL || buf2 == NULL) {
		error = ENOMEM;
		goto out;
	}

	if(size > (off_t)old_size) {
		/* grow */
		if((unsigned int)((size - 1) / (off_t)bs) >= 12 + p_per_b + p_per_b * p_per_b) {
			error = EFBIG;
			goto out;
		}

		if(old_size % bs != 0) {
			unsigned int phys = ext2_get_block_address(data, &inode, old_size / bs);

			if(phys != 0) {
				error = ext2_read_block(data, phys, buf);
				if(error != 0) goto out;

				memset(buf + old_size % bs, 0, bs - old_size % bs);

				error = ext2_write_block(data, phys, buf);
				if(error != 0) goto out;
			}
		}

		inode.i_size = htoll((unsigned int)size);
	} else {
		/* shrink */
		unsigned int keep  = (unsigned int)((size + (off_t)bs - 1) / (off_t)bs);
		unsigned int freed = 0;
		unsigned int direct_free[12];
		unsigned int ndirect	 = 0;
		unsigned int single_phys = 0;
		unsigned int double_phys = 0;
		unsigned int i;

		if(size % (off_t)bs != 0 && keep > 0) {
			unsigned int phys = ext2_get_block_address(data, &inode, keep - 1);

			if(phys != 0) {
				unsigned int tail = (unsigned int)(size % (off_t)bs);

				error = ext2_read_block(data, phys, buf);
				if(error != 0) goto out;

				memset(buf + tail, 0, bs - tail);

				error = ext2_write_block(data, phys, buf);
				if(error != 0) goto out;
			}
		}

		for(i = keep < 12 ? keep : 12; i < 12; i++) {
			unsigned int p = ltohl(inode.i_block[i]);

			if(p != 0) {
				direct_free[ndirect++] = p;
				inode.i_block[i]       = 0;
				freed++;
			}
		}

		if(ltohl(inode.i_block[12]) != 0) {
			unsigned int ind = ltohl(inode.i_block[12]);

			if(keep <= 12) {
				single_phys	  = ind;
				inode.i_block[12] = 0;
				freed++;

				error = ext2_read_block(data, ind, buf);
				if(error != 0) goto out;

				freed += ext2_count_ptr_entries(data, (unsigned int*)buf);
			} else if(keep < 12 + p_per_b) {
				unsigned int from = keep - 12;

				error = ext2_read_block(data, ind, buf);
				if(error != 0) goto out;

				memcpy(buf2, buf, bs);

				for(i = from; i < p_per_b; i++) {
					if(ltohl(((unsigned int*)buf)[i]) != 0) freed++;
					((unsigned int*)buf)[i] = 0;
				}

				error = ext2_write_block(data, ind, buf);
				if(error != 0) goto out;

				for(i = from; i < p_per_b; i++) {
					unsigned int p = ltohl(((unsigned int*)buf2)[i]);

					if(p != 0) ext2_free_block(data, p);
				}
			}
		}

		if(ltohl(inode.i_block[13]) != 0) {
			unsigned int root	  = ltohl(inode.i_block[13]);
			unsigned int first_double = 12 + p_per_b;

			if(keep <= first_double) {
				double_phys	  = root;
				inode.i_block[13] = 0;
				freed++;

				error = ext2_read_block(data, root, buf);
				if(error != 0) goto out;

				for(i = 0; i < p_per_b; i++) {
					unsigned int sub = ltohl(((unsigned int*)buf)[i]);

					if(sub != 0) {
						freed++;

						error = ext2_read_block(data, sub, buf2);
						if(error != 0) goto out;

						freed += ext2_count_ptr_entries(data, (unsigned int*)buf2);
					}
				}
			} else if(keep < first_double + p_per_b * p_per_b) {
				unsigned int rel	= keep - first_double;
				unsigned int sub_index	= rel / p_per_b;
				unsigned int sub_off	= rel % p_per_b;
				unsigned int first_drop = sub_off > 0 ? sub_index + 1 : sub_index;
				unsigned int ndrop	= 0;
				unsigned int sub;

				error = ext2_read_block(data, root, buf);
				if(error != 0) goto out;

				buf3 = malloc(bs);
				if(buf3 == NULL) {
					error = ENOMEM;
					goto out;
				}

				sub = ltohl(((unsigned int*)buf)[sub_index]);
				if(sub_off > 0 && sub != 0) {
					error = ext2_read_block(data, sub, buf3);
					if(error != 0) goto out;

					memcpy(buf2, buf3, bs);

					for(i = sub_off; i < p_per_b; i++) {
						if(ltohl(((unsigned int*)buf3)[i]) != 0) freed++;
						((unsigned int*)buf3)[i] = 0;
					}

					error = ext2_write_block(data, sub, buf3);
					if(error != 0) goto out;

					for(i = sub_off; i < p_per_b; i++) {
						unsigned int p = ltohl(((unsigned int*)buf2)[i]);

						if(p != 0) ext2_free_block(data, p);
					}
				}

				for(i = first_drop; i < p_per_b; i++) {
					unsigned int s = ltohl(((unsigned int*)buf)[i]);

					if(s != 0) {
						((unsigned int*)buf2)[ndrop++] = htoll(s);
						((unsigned int*)buf)[i]	       = 0;
						freed++;
					}
				}

				if(ndrop > 0) {
					error = ext2_write_block(data, root, buf);
					if(error != 0) goto out;

					for(i = 0; i < ndrop; i++) {
						unsigned int s = ltohl(((unsigned int*)buf2)[i]);
						int	     e;

						error = ext2_read_block(data, s, buf3);
						if(error != 0) goto out;

						freed += ext2_count_ptr_entries(data, (unsigned int*)buf3);

						e = ext2_free_ptr_entries(data, (unsigned int*)buf3);
						if(error == 0) error = e;

						e = ext2_free_block(data, s);
						if(error == 0) error = e;
					}

					if(error != 0) goto out;
				}
			}
		}

		inode.i_size   = htoll((unsigned int)size);
		inode.i_blocks = htoll(ltohl(inode.i_blocks) - freed * (bs / 512));

		{
			struct timeval now;

			microtime(&now);
			inode.i_mtime = htoll((unsigned int)now.tv_sec);
			inode.i_ctime = htoll((unsigned int)now.tv_sec);
		}

		error = ext2_write_inode(data, ino, &inode);
		if(error != 0) goto out;

		for(i = 0; i < ndirect; i++) ext2_free_block(data, direct_free[i]);

		if(single_phys != 0) {
			if(ext2_read_block(data, single_phys, buf) == 0) {
				ext2_free_ptr_entries(data, (unsigned int*)buf);
				ext2_free_block(data, single_phys);
			}
		}

		if(double_phys != 0) {
			if(ext2_read_block(data, double_phys, buf) == 0) {
				for(i = 0; i < p_per_b; i++) {
					unsigned int sub = ltohl(((unsigned int*)buf)[i]);

					if(sub != 0) {
						if(ext2_read_block(data, sub, buf2) == 0) ext2_free_ptr_entries(data, (unsigned int*)buf2);
						ext2_free_block(data, sub);
					}
				}
				ext2_free_block(data, double_phys);
			}
		}

		goto out;
	}

	{
		struct timeval now;

		microtime(&now);
		inode.i_mtime = htoll((unsigned int)now.tv_sec);
		inode.i_ctime = htoll((unsigned int)now.tv_sec);
	}

	error = ext2_write_inode(data, ino, &inode);

out:
	free(buf);
	free(buf2);
	free(buf3);
	*inodep = inode;
	return error;
}

static int ext2_truncate(struct vnode* vnode, off_t size) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	int		  error;

	if(size < 0) return EINVAL;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error == 0) error = ext2_truncate_inode(data, vnode->data.dev, &inode, size);

	mutex_unlock(&data->lock);

	return error;
}

static unsigned int ext2_dir_rec_len(unsigned int name_len) {
	return ((name_len + 8 + 3) / 4) * 4;
}

static int ext2_find_entry(struct ext2_data* data, struct ext2_inode* dir, const char* name, unsigned int* ino_out, unsigned int* type_out) {
	unsigned char* buffer;
	unsigned int   blocks;
	unsigned int   b;
	size_t	       name_len = strlen(name);
	int	       error;

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	blocks = (ltohl(dir->i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks; b++) {
		unsigned int phys = ext2_get_block_address(data, dir, b);
		unsigned int offset;

		if(phys == 0) continue;

		error = ext2_read_block(data, phys, buffer);
		if(error != 0) {
			free(buffer);
			return error;
		}

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buffer + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0 && de->name_len == name_len && memcmp(de->name, name, name_len) == 0) {
				*ino_out = ltohl(de->inode);
				if(type_out != NULL) *type_out = de->file_type;

				free(buffer);
				return 0;
			}

			offset += rec_len;
		}
	}

	free(buffer);
	return ENOENT;
}

static int ext2_dir_add(struct ext2_data* data, unsigned int dir_ino, struct ext2_inode* dir, const char* name, unsigned int ino, unsigned int file_type) {
	unsigned char* buffer;
	unsigned int   blocks;
	unsigned int   needed;
	unsigned int   b;
	size_t	       name_len = strlen(name);
	int	       error;

	if(name_len == 0 || name_len > 255) return ENAMETOOLONG;

	needed = ext2_dir_rec_len((unsigned int)name_len);

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	blocks = (ltohl(dir->i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks; b++) {
		unsigned int phys = ext2_get_block_address(data, dir, b);
		unsigned int offset;

		if(phys == 0) continue;

		error = ext2_read_block(data, phys, buffer);
		if(error != 0) {
			free(buffer);
			return error;
		}

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buffer + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) == 0) {
				if(rec_len >= needed) {
					de->inode     = htoll(ino);
					de->name_len  = (unsigned char)name_len;
					de->file_type = (unsigned char)file_type;
					memcpy(de->name, name, name_len);

					error = ext2_write_block(data, phys, buffer);
					free(buffer);
					return error;
				}
			} else {
				unsigned int used = ext2_dir_rec_len(de->name_len);

				if(rec_len >= used + needed) {
					struct ext2_dirent* nde = (struct ext2_dirent*)(buffer + offset + used);

					de->rec_len = htols((unsigned short)used);

					nde->inode     = htoll(ino);
					nde->rec_len   = htols((unsigned short)(rec_len - used));
					nde->name_len  = (unsigned char)name_len;
					nde->file_type = (unsigned char)file_type;
					memcpy(nde->name, name, name_len);

					error = ext2_write_block(data, phys, buffer);
					free(buffer);
					return error;
				}
			}

			offset += rec_len;
		}
	}

	{
		unsigned int	    phys;
		int		    is_new = 0;
		struct ext2_dirent* de;

		error = ext2_block_map(data, dir, blocks, 1, &phys, &is_new);
		if(error != 0) {
			free(buffer);
			return error;
		}

		memset(buffer, 0, data->block_size);

		de	      = (struct ext2_dirent*)buffer;
		de->inode     = htoll(ino);
		de->rec_len   = htols((unsigned short)data->block_size);
		de->name_len  = (unsigned char)name_len;
		de->file_type = (unsigned char)file_type;
		memcpy(de->name, name, name_len);

		error = ext2_write_block(data, phys, buffer);
		if(error == 0) {
			dir->i_size = htoll(ltohl(dir->i_size) + data->block_size);
			error	    = ext2_write_inode(data, dir_ino, dir);
		}

		free(buffer);
		return error;
	}
}

static int ext2_dir_remove(struct ext2_data* data, struct ext2_inode* dir, const char* name) {
	unsigned char* buffer;
	unsigned int   blocks;
	unsigned int   b;
	size_t	       name_len = strlen(name);
	int	       error;

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	blocks = (ltohl(dir->i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks; b++) {
		unsigned int phys = ext2_get_block_address(data, dir, b);
		unsigned int offset;
		unsigned int prev_offset = 0;
		int	     have_prev	 = 0;

		if(phys == 0) continue;

		error = ext2_read_block(data, phys, buffer);
		if(error != 0) {
			free(buffer);
			return error;
		}

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buffer + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0 && de->name_len == name_len && memcmp(de->name, name, name_len) == 0) {
				if(have_prev) {
					struct ext2_dirent* prev = (struct ext2_dirent*)(buffer + prev_offset);

					prev->rec_len = htols((unsigned short)(ltohs(prev->rec_len) + rec_len));
				} else {
					de->inode = 0;
				}

				error = ext2_write_block(data, phys, buffer);
				free(buffer);
				return error;
			}

			prev_offset = offset;
			have_prev   = 1;
			offset += rec_len;
		}
	}

	free(buffer);
	return ENOENT;
}

static void ext2_fill_owner(struct ext2_inode* inode) {
	proc_t* proc = proc_current();

	if(proc != NULL) {
		inode->i_uid = htols((unsigned short)proc->euid);
		inode->i_gid = htols((unsigned short)proc->egid);
	}
}

static int ext2_delete_inode(struct ext2_data* data, unsigned int ino, struct ext2_inode* inode) {
	memset(inode, 0, sizeof(*inode));

	return ext2_write_inode(data, ino, inode);
}

static struct vnode* ext2_vnode_new(struct ext2_data* data, int type, struct mount* mount, unsigned int ino) {
	struct ext2_inode_ref* ref;
	struct vnode*	       node;

	node = vnode_alloc(type, &ext2_ops, mount);
	if(node == NULL) return NULL;

	for(;;) {
		spinlock_lock(&data->refs_lock);
		for(ref = data->refs; ref != NULL; ref = ref->next) {
			if(ref->ino == ino) break;
		}
		if(ref == NULL && data->refs_free != NULL) {
			ref		= data->refs_free;
			data->refs_free = ref->next;
			ref->ino	= ino;
			ref->refs	= 0;
			ref->orphan	= 0;
			ref->is_dir	= 0;
			ref->next	= data->refs;
			data->refs	= ref;
		}
		if(ref != NULL) {
			ref->refs++;
			spinlock_unlock(&data->refs_lock);
			node->data.dev = ino;
			return node;
		}
		spinlock_unlock(&data->refs_lock);

		ref = malloc(sizeof(*ref));
		if(ref == NULL) {
			vnode_put(node);
			return NULL;
		}
		spinlock_lock(&data->refs_lock);
		ref->next	= data->refs_free;
		data->refs_free = ref;
		spinlock_unlock(&data->refs_lock);
	}
}

static int ext2_drop_inode(struct ext2_data* data, unsigned int ino, struct ext2_inode* inode, int is_dir) {
	int error;

	/* fast symlink: i_block holds the target, not block pointers */
	if((ltohs(inode->i_mode) & 0xF000) == EXT2_S_IFLNK && ltohl(inode->i_blocks) == 0) error = 0;
	else
		error = ext2_truncate_inode(data, ino, inode, 0);
	if(error == 0) error = ext2_delete_inode(data, ino, inode);
	if(error == 0) ext2_free_inode(data, ino, is_dir);

	return error;
}

static int ext2_orphan_or_free(struct ext2_data* data, unsigned int ino, struct ext2_inode* inode, int is_dir) {
	struct ext2_inode_ref* ref;

	spinlock_lock(&data->refs_lock);
	for(ref = data->refs; ref != NULL; ref = ref->next) {
		if(ref->ino == ino) break;
	}
	if(ref != NULL && ref->refs > 0) {
		ref->orphan = 1;
		ref->is_dir = is_dir;
		spinlock_unlock(&data->refs_lock);
		return 0;
	}
	spinlock_unlock(&data->refs_lock);

	return ext2_drop_inode(data, ino, inode, is_dir);
}

static void ext2_release(struct vnode* vnode) {
	struct ext2_data*	data = vnode->mount != NULL ? vnode->mount->data : NULL;
	struct ext2_inode_ref*	ref;
	struct ext2_inode_ref** link;
	unsigned int		ino    = vnode->data.dev;
	int			orphan = 0;
	int			is_dir = 0;

	if(data == NULL) return;

	spinlock_lock(&data->refs_lock);
	for(link = &data->refs; (ref = *link) != NULL; link = &ref->next) {
		if(ref->ino == ino) break;
	}
	if(ref == NULL) {
		spinlock_unlock(&data->refs_lock);
		return;
	}
	if(--ref->refs > 0) {
		spinlock_unlock(&data->refs_lock);
		return;
	}
	*link		= ref->next;
	orphan		= ref->orphan;
	is_dir		= ref->is_dir;
	ref->next	= data->refs_free;
	data->refs_free = ref;
	spinlock_unlock(&data->refs_lock);

	if(!orphan) return;

	mutex_lock(&data->lock);
	{
		struct ext2_inode inode;

		if(ext2_read_inode(data, ino, &inode) == 0) ext2_drop_inode(data, ino, &inode, is_dir);
	}
	mutex_unlock(&data->lock);
}

static int ext2_create(struct vnode* dir, const char* name, mode_t mode, struct vnode** result) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	struct vnode*	  node;
	unsigned int	  ino;
	unsigned int	  existing;
	struct timeval	  now;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	if((ltohs(dir_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_find_entry(data, &dir_inode, name, &existing, NULL);
	if(error == 0) {
		error = EEXIST;
		goto out;
	}
	if(error != ENOENT) goto out;

	error = ext2_alloc_inode(data, 0, &ino);
	if(error != 0) goto out;

	memset(&inode, 0, sizeof(inode));
	inode.i_mode	    = htols(EXT2_S_IFREG | (mode & 07777));
	inode.i_links_count = htols(1);
	ext2_fill_owner(&inode);

	microtime(&now);
	inode.i_atime = htoll((unsigned int)now.tv_sec);
	inode.i_mtime = htoll((unsigned int)now.tv_sec);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	error = ext2_write_inode(data, ino, &inode);
	if(error != 0) {
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	error = ext2_dir_add(data, dir->data.dev, &dir_inode, name, ino, EXT2_FT_REG_FILE);
	if(error != 0) {
		ext2_delete_inode(data, ino, &inode);
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	node = ext2_vnode_new(data, VNODE_REG, dir->mount, ino);
	if(node == NULL) {
		error = ENOMEM;
		goto out;
	}

	*result = node;
	error	= 0;

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_mknod(struct vnode* dir, const char* name, mode_t mode, dev_t dev, struct vnode** result) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	struct vnode*	  node;
	unsigned int	  ino;
	unsigned int	  existing;
	struct timeval	  now;
	int		  error;
	int		  type;
	unsigned int	  imode;
	unsigned int	  ftype;

	switch(mode & S_IFMT) {
	case S_IFREG:
		type  = VNODE_REG;
		imode = EXT2_S_IFREG;
		ftype = EXT2_FT_REG_FILE;
		break;
	case S_IFIFO:
		type  = VNODE_FIFO;
		imode = EXT2_S_IFIFO;
		ftype = EXT2_FT_FIFO;
		break;
	case S_IFCHR:
		type  = VNODE_CHR;
		imode = EXT2_S_IFCHR;
		ftype = EXT2_FT_CHRDEV;
		break;
	case S_IFBLK:
		type  = VNODE_BLK;
		imode = EXT2_S_IFBLK;
		ftype = EXT2_FT_BLKDEV;
		break;
	default:
		return EINVAL;
	}

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	if((ltohs(dir_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_find_entry(data, &dir_inode, name, &existing, NULL);
	if(error == 0) {
		error = EEXIST;
		goto out;
	}
	if(error != ENOENT) goto out;

	error = ext2_alloc_inode(data, 0, &ino);
	if(error != 0) goto out;

	memset(&inode, 0, sizeof(inode));
	inode.i_mode	    = htols(imode | (mode & 07777));
	inode.i_links_count = htols(1);
	inode.i_block[0]    = (type == VNODE_CHR || type == VNODE_BLK) ? htoll((unsigned int)dev) : 0;
	ext2_fill_owner(&inode);

	microtime(&now);
	inode.i_atime = htoll((unsigned int)now.tv_sec);
	inode.i_mtime = htoll((unsigned int)now.tv_sec);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	error = ext2_write_inode(data, ino, &inode);
	if(error != 0) {
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	error = ext2_dir_add(data, dir->data.dev, &dir_inode, name, ino, ftype);
	if(error != 0) {
		ext2_delete_inode(data, ino, &inode);
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	node = ext2_vnode_new(data, type, dir->mount, ino);
	if(node == NULL) {
		error = ENOMEM;
		goto out;
	}
	node->rdev = (type == VNODE_CHR || type == VNODE_BLK) ? dev : 0;

	*result = node;
	error	= 0;

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_remove(struct vnode* dir, const char* name) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	unsigned int	  ino;
	struct timeval	  now;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	error = ext2_find_entry(data, &dir_inode, name, &ino, NULL);
	if(error != 0) goto out;

	error = ext2_read_inode(data, ino, &inode);
	if(error != 0) goto out;

	if((ltohs(inode.i_mode) & 0xF000) == EXT2_S_IFDIR) {
		error = EISDIR;
		goto out;
	}

	error = ext2_dir_remove(data, &dir_inode, name);
	if(error != 0) goto out;

	microtime(&now);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	if(ltohs(inode.i_links_count) > 1) {
		inode.i_links_count = htols(ltohs(inode.i_links_count) - 1);
		error		    = ext2_write_inode(data, ino, &inode);
		goto out;
	}

	inode.i_links_count = htols(0);
	inode.i_dtime	    = htoll((unsigned int)now.tv_sec);
	error		    = ext2_write_inode(data, ino, &inode);
	if(error != 0) goto out;

	error = ext2_orphan_or_free(data, ino, &inode, 0);

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_dir_is_empty(struct ext2_data* data, struct ext2_inode* inode) {
	unsigned char* buf;
	unsigned int   blocks;
	unsigned int   b;
	int	       error = 0;

	buf = malloc(data->block_size);
	if(buf == NULL) return ENOMEM;

	blocks = (ltohl(inode->i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks && error == 0; b++) {
		unsigned int phys = ext2_get_block_address(data, inode, b);
		unsigned int offset;

		error = ext2_read_block(data, phys, buf);
		if(error != 0) break;

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buf + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0) {
				int dot	   = de->name_len == 1 && de->name[0] == '.';
				int dotdot = de->name_len == 2 && de->name[0] == '.' && de->name[1] == '.';

				if(!dot && !dotdot) {
					error = ENOTEMPTY;
					break;
				}
			}

			offset += rec_len;
		}
	}

	free(buf);
	return error;
}

static int ext2_mkdir(struct vnode* dir, const char* name, mode_t mode, struct vnode** result) {
	struct ext2_data*   data = dir->mount->data;
	struct ext2_inode   dir_inode;
	struct ext2_inode   inode;
	struct vnode*	    node;
	struct ext2_dirent* de;
	unsigned char*	    buf;
	unsigned int	    ino;
	unsigned int	    blk;
	unsigned int	    existing;
	unsigned int	    dot_len;
	struct timeval	    now;
	int		    error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	if((ltohs(dir_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_find_entry(data, &dir_inode, name, &existing, NULL);
	if(error == 0) {
		error = EEXIST;
		goto out;
	}
	if(error != ENOENT) goto out;

	error = ext2_alloc_inode(data, 1, &ino);
	if(error != 0) goto out;

	error = ext2_alloc_block(data, &blk);
	if(error != 0) {
		ext2_free_inode(data, ino, 1);
		goto out;
	}

	buf = malloc(data->block_size);
	if(buf == NULL) {
		ext2_free_block(data, blk);
		ext2_free_inode(data, ino, 1);
		error = ENOMEM;
		goto out;
	}

	memset(buf, 0, data->block_size);

	dot_len = ext2_dir_rec_len(1);

	de	      = (struct ext2_dirent*)buf;
	de->inode     = htoll(ino);
	de->rec_len   = htols((unsigned short)dot_len);
	de->name_len  = 1;
	de->file_type = EXT2_FT_DIR;
	de->name[0]   = '.';

	de	      = (struct ext2_dirent*)(buf + dot_len);
	de->inode     = htoll(dir->data.dev);
	de->rec_len   = htols((unsigned short)(data->block_size - dot_len));
	de->name_len  = 2;
	de->file_type = EXT2_FT_DIR;
	de->name[0]   = '.';
	de->name[1]   = '.';

	error = ext2_write_block(data, blk, buf);
	free(buf);
	if(error != 0) {
		ext2_free_block(data, blk);
		ext2_free_inode(data, ino, 1);
		goto out;
	}

	memset(&inode, 0, sizeof(inode));
	inode.i_mode	    = htols(EXT2_S_IFDIR | (mode & 07777));
	inode.i_links_count = htols(2);
	inode.i_size	    = htoll(data->block_size);
	inode.i_blocks	    = htoll(data->block_size / 512);
	inode.i_block[0]    = htoll(blk);
	ext2_fill_owner(&inode);

	microtime(&now);
	inode.i_atime = htoll((unsigned int)now.tv_sec);
	inode.i_mtime = htoll((unsigned int)now.tv_sec);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	error = ext2_write_inode(data, ino, &inode);
	if(error != 0) {
		ext2_free_block(data, blk);
		ext2_free_inode(data, ino, 1);
		goto out;
	}

	dir_inode.i_links_count = htols(ltohs(dir_inode.i_links_count) + 1);

	error = ext2_write_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) {
		ext2_delete_inode(data, ino, &inode);
		ext2_free_block(data, blk);
		ext2_free_inode(data, ino, 1);
		goto out;
	}

	error = ext2_dir_add(data, dir->data.dev, &dir_inode, name, ino, EXT2_FT_DIR);
	if(error != 0) {
		dir_inode.i_links_count = htols(ltohs(dir_inode.i_links_count) - 1);
		ext2_write_inode(data, dir->data.dev, &dir_inode);
		ext2_delete_inode(data, ino, &inode);
		ext2_free_block(data, blk);
		ext2_free_inode(data, ino, 1);
		goto out;
	}

	node = ext2_vnode_new(data, VNODE_DIR, dir->mount, ino);
	if(node == NULL) {
		error = ENOMEM;
		goto out;
	}

	*result = node;
	error	= 0;

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_rmdir(struct vnode* dir, const char* name) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	unsigned int	  ino;
	int		  error;

	if(strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return EINVAL;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	error = ext2_find_entry(data, &dir_inode, name, &ino, NULL);
	if(error != 0) goto out;

	error = ext2_read_inode(data, ino, &inode);
	if(error != 0) goto out;

	if((ltohs(inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_dir_is_empty(data, &inode);
	if(error != 0) goto out;

	error = ext2_dir_remove(data, &dir_inode, name);
	if(error != 0) goto out;

	dir_inode.i_links_count = htols(ltohs(dir_inode.i_links_count) - 1);

	error = ext2_write_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	{
		struct timeval now;

		microtime(&now);
		inode.i_links_count = htols(0);
		inode.i_dtime	    = htoll((unsigned int)now.tv_sec);
		inode.i_ctime	    = htoll((unsigned int)now.tv_sec);
	}
	error = ext2_write_inode(data, ino, &inode);
	if(error != 0) goto out;

	error = ext2_orphan_or_free(data, ino, &inode, 1);

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_is_ancestor(struct ext2_data* data, unsigned int target, unsigned int dir_ino) {
	unsigned int cur = dir_ino;
	int	     depth;

	for(depth = 0; depth < 64; depth++) {
		struct ext2_inode inode;
		unsigned int	  parent;

		if(cur == target) return 1;

		if(ext2_read_inode(data, cur, &inode) != 0) return 0;

		if(ext2_find_entry(data, &inode, "..", &parent, NULL) != 0) return 0;

		if(parent == cur) return 0;

		cur = parent;
	}

	return 0;
}

static int ext2_dir_set_dotdot(struct ext2_data* data, struct ext2_inode* inode, unsigned int parent) {
	unsigned char* buf;
	unsigned int   blocks;
	unsigned int   b;
	int	       error = ENOENT;

	buf = malloc(data->block_size);
	if(buf == NULL) return ENOMEM;

	blocks = (ltohl(inode->i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks && error == ENOENT; b++) {
		unsigned int phys = ext2_get_block_address(data, inode, b);
		unsigned int offset;

		error = ext2_read_block(data, phys, buf);
		if(error != 0) break;

		error = ENOENT;

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buf + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0 && de->name_len == 2 && de->name[0] == '.' && de->name[1] == '.') {
				de->inode = htoll(parent);
				error	  = ext2_write_block(data, phys, buf);
				break;
			}

			offset += rec_len;
		}
	}

	free(buf);
	return error;
}

static int ext2_rename(struct vnode* dir, const char* name, struct vnode* newdir, const char* newname) {
	struct ext2_data*  data = dir->mount->data;
	struct ext2_inode  src_dir_inode;
	struct ext2_inode  dst_dir_inode_buf;
	struct ext2_inode* dst_dir_inode;
	struct ext2_inode  src_inode;
	struct ext2_inode  dst_inode;
	unsigned int	   src_ino;
	unsigned int	   dst_ino;
	unsigned int	   src_type;
	int		   have_dst;
	int		   same_dir;
	int		   src_is_dir;
	int		   dst_is_dir = 0;
	struct timeval	   now;
	int		   error;

	if(strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return EINVAL;
	if(strcmp(newname, ".") == 0 || strcmp(newname, "..") == 0) return EINVAL;

	mutex_lock(&data->lock);

	same_dir = dir->data.dev == newdir->data.dev;

	error = ext2_read_inode(data, dir->data.dev, &src_dir_inode);
	if(error != 0) goto out;

	error = ext2_find_entry(data, &src_dir_inode, name, &src_ino, NULL);
	if(error != 0) goto out;

	error = ext2_read_inode(data, src_ino, &src_inode);
	if(error != 0) goto out;

	src_is_dir = (ltohs(src_inode.i_mode) & 0xF000) == EXT2_S_IFDIR;
	src_type   = src_is_dir ? EXT2_FT_DIR : ((ltohs(src_inode.i_mode) & 0xF000) == EXT2_S_IFREG ? EXT2_FT_REG_FILE : ((ltohs(src_inode.i_mode) & 0xF000) == EXT2_S_IFLNK ? EXT2_FT_SYMLINK : EXT2_FT_UNKNOWN));

	if(same_dir) {
		dst_dir_inode = &src_dir_inode;
	} else {
		error = ext2_read_inode(data, newdir->data.dev, &dst_dir_inode_buf);
		if(error != 0) goto out;

		dst_dir_inode = &dst_dir_inode_buf;
	}

	error	 = ext2_find_entry(data, dst_dir_inode, newname, &dst_ino, NULL);
	have_dst = error == 0;
	if(error != 0 && error != ENOENT) goto out;

	if(have_dst && dst_ino == src_ino) {
		error = 0;
		goto out;
	}

	if(have_dst) {
		error = ext2_read_inode(data, dst_ino, &dst_inode);
		if(error != 0) goto out;

		dst_is_dir = (ltohs(dst_inode.i_mode) & 0xF000) == EXT2_S_IFDIR;

		if(!src_is_dir && dst_is_dir) {
			error = EISDIR;
			goto out;
		}

		if(src_is_dir && !dst_is_dir) {
			error = ENOTDIR;
			goto out;
		}

		if(dst_is_dir) {
			error = ext2_dir_is_empty(data, &dst_inode);
			if(error != 0) goto out;
		}
	}

	if(src_is_dir && ext2_is_ancestor(data, src_ino, newdir->data.dev)) {
		error = EINVAL;
		goto out;
	}

	if(have_dst) {
		error = ext2_dir_remove(data, dst_dir_inode, newname);
		if(error != 0) goto out;

		if(dst_is_dir) {
			dst_dir_inode->i_links_count = htols(ltohs(dst_dir_inode->i_links_count) - 1);

			error = ext2_write_inode(data, newdir->data.dev, dst_dir_inode);
			if(error != 0) goto out;

			microtime(&now);
			dst_inode.i_links_count = htols(0);
			dst_inode.i_dtime	= htoll((unsigned int)now.tv_sec);
			dst_inode.i_ctime	= htoll((unsigned int)now.tv_sec);
			error			= ext2_write_inode(data, dst_ino, &dst_inode);
			if(error != 0) goto out;

			error = ext2_orphan_or_free(data, dst_ino, &dst_inode, 1);
			if(error != 0) goto out;
		} else if(ltohs(dst_inode.i_links_count) > 1) {
			microtime(&now);
			dst_inode.i_ctime	= htoll((unsigned int)now.tv_sec);
			dst_inode.i_links_count = htols(ltohs(dst_inode.i_links_count) - 1);

			error = ext2_write_inode(data, dst_ino, &dst_inode);
			if(error != 0) goto out;
		} else {
			microtime(&now);
			dst_inode.i_links_count = htols(0);
			dst_inode.i_dtime	= htoll((unsigned int)now.tv_sec);
			dst_inode.i_ctime	= htoll((unsigned int)now.tv_sec);
			error			= ext2_write_inode(data, dst_ino, &dst_inode);
			if(error != 0) goto out;

			error = ext2_orphan_or_free(data, dst_ino, &dst_inode, 0);
			if(error != 0) goto out;
		}
	}

	error = ext2_dir_add(data, newdir->data.dev, dst_dir_inode, newname, src_ino, src_type);
	if(error != 0) goto out;

	if(src_is_dir && !same_dir) {
		error = ext2_dir_set_dotdot(data, &src_inode, newdir->data.dev);
		if(error != 0) goto out;
	}

	if(same_dir) {
		error = ext2_read_inode(data, dir->data.dev, &src_dir_inode);
		if(error != 0) goto out;
	}

	error = ext2_dir_remove(data, &src_dir_inode, name);
	if(error != 0) goto out;

	if(src_is_dir && !same_dir) {
		src_dir_inode.i_links_count = htols(ltohs(src_dir_inode.i_links_count) - 1);

		error = ext2_write_inode(data, dir->data.dev, &src_dir_inode);
		if(error != 0) goto out;

		dst_dir_inode->i_links_count = htols(ltohs(dst_dir_inode->i_links_count) + 1);

		error = ext2_write_inode(data, newdir->data.dev, dst_dir_inode);
		if(error != 0) goto out;
	}

	microtime(&now);
	src_inode.i_ctime = htoll((unsigned int)now.tv_sec);
	error		  = ext2_write_inode(data, src_ino, &src_inode);

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_readdir(struct vnode* vnode, off_t index, unsigned int* ino, char* name, size_t name_size) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	unsigned char*	  buffer;
	unsigned int	  current_index = 0;
	unsigned int	  blocks;
	unsigned int	  b;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) {
		mutex_unlock(&data->lock);
		return error;
	}

	buffer = data->dir_buffer;

	blocks = (ltohl(inode.i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks; b++) {
		unsigned int phys = ext2_get_block_address(data, &inode, b);
		unsigned int offset;

		if(data->dir_block != phys) {
			error = ext2_read_block(data, phys, buffer);
			if(error != 0) {
				mutex_unlock(&data->lock);
				return error;
			}
			data->dir_block = phys;
		}

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buffer + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0) {
				if(current_index == (unsigned int)index) {
					unsigned int name_len = de->name_len;

					if(name_len + 1 > name_size) {
						mutex_unlock(&data->lock);
						return ENAMETOOLONG;
					}

					memcpy(name, de->name, name_len);
					name[name_len] = 0;
					*ino	       = ltohl(de->inode);

					mutex_unlock(&data->lock);
					return 0;
				}
				current_index++;
			}
			offset += rec_len;
		}
	}

	mutex_unlock(&data->lock);

	return ENOENT;
}

static int ext2_lookup(struct vnode* vnode, const char* name, struct vnode** result) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	unsigned char*	  buffer;
	unsigned int	  blocks;
	unsigned int	  b;
	int		  error;

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) return error;

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	blocks = (ltohl(inode.i_size) + data->block_size - 1) / data->block_size;

	for(b = 0; b < blocks; b++) {
		unsigned int phys = ext2_get_block_address(data, &inode, b);
		unsigned int offset;

		error = ext2_read_block(data, phys, buffer);
		if(error != 0) {
			free(buffer);
			return error;
		}

		offset = 0;
		while(offset < data->block_size) {
			struct ext2_dirent* de	    = (struct ext2_dirent*)(buffer + offset);
			unsigned int	    rec_len = ltohs(de->rec_len);

			if(rec_len == 0) break;

			if(ltohl(de->inode) != 0 && de->name_len == strlen(name) &&
			   memcmp(de->name, name, de->name_len) == 0) {
				struct vnode*	  node;
				struct ext2_inode new_inode;
				unsigned int	  type;

				error = ext2_read_inode(data, ltohl(de->inode), &new_inode);
				if(error != 0) {
					free(buffer);
					return error;
				}

				switch(ltohs(new_inode.i_mode) & 0xF000) {
				case EXT2_S_IFDIR:
					type = VNODE_DIR;
					break;
				case EXT2_S_IFCHR:
					type = VNODE_CHR;
					break;
				case EXT2_S_IFBLK:
					type = VNODE_BLK;
					break;
				case EXT2_S_IFLNK:
					type = VNODE_LNK;
					break;
				case EXT2_S_IFIFO:
					type = VNODE_FIFO;
					break;
				case EXT2_S_IFREG:
				default:
					type = VNODE_REG;
				}

				node = ext2_vnode_new(data, type, vnode->mount, ltohl(de->inode));
				if(node == NULL) {
					free(buffer);
					return ENOMEM;
				}
				node->rdev = (dev_t)ltohl(new_inode.i_block[0]);

				*result = node;
				free(buffer);
				return 0;
			}
			offset += rec_len;
		}
	}

	free(buffer);

	return ENOENT;
}

static int ext2_size(struct vnode* vnode, off_t* size) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	int		  error;

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) return error;

	*size = ltohl(inode.i_size);

	return 0;
}

static int ext2_getattr(struct vnode* vnode, struct stat* stat) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	int		  error;

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) return error;

	memset(stat, 0, sizeof(*stat));

	stat->st_ino	= vnode->data.dev;
	stat->st_mode	= ltohs(inode.i_mode);
	stat->st_nlink	= ltohs(inode.i_links_count);
	stat->st_size	= ltohl(inode.i_size);
	stat->st_uid	= ltohs(inode.i_uid);
	stat->st_gid	= ltohs(inode.i_gid);
	stat->st_atime	= ltohl(inode.i_atime);
	stat->st_mtime	= ltohl(inode.i_mtime);
	stat->st_ctime	= ltohl(inode.i_ctime);
	stat->st_blocks = ltohl(inode.i_blocks);
	stat->st_rdev	= (dev_t)ltohl(inode.i_block[0]);
	stat->st_flags	= ltohl(inode.i_flags);

	return 0;
}

static int ext2_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	struct timeval	  now;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) {
		mutex_unlock(&data->lock);
		return error;
	}

	if(which & VNODE_SATTR_MODE)
		inode.i_mode = htols((ltohs(inode.i_mode) & 0170000) | (mode & 07777));
	if(which & VNODE_SATTR_UID) inode.i_uid = htols((unsigned short)uid);
	if(which & VNODE_SATTR_GID) inode.i_gid = htols((unsigned short)gid);
	if(which & VNODE_SATTR_ATIME) inode.i_atime = htoll((unsigned int)atime);
	if(which & VNODE_SATTR_MTIME) inode.i_mtime = htoll((unsigned int)mtime);
	if(which & VNODE_SATTR_FLAGS) inode.i_flags = htoll((unsigned int)flags);

	microtime(&now);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	error = ext2_write_inode(data, vnode->data.dev, &inode);

	mutex_unlock(&data->lock);

	return error;
}

static int ext2_readlink(struct vnode* vnode, char* buf, size_t size, size_t* len) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	unsigned int	  n;
	int		  error;

	error = ext2_read_inode(data, vnode->data.dev, &inode);
	if(error != 0) return error;

	if((ltohs(inode.i_mode) & 0xF000) != EXT2_S_IFLNK) return EINVAL;

	*len = ltohl(inode.i_size);
	n    = *len < size ? (unsigned int)*len : (unsigned int)size;

	if(ltohl(inode.i_blocks) == 0) {
		/* fast symlink */
		if(n > sizeof(inode.i_block)) n = sizeof(inode.i_block);
		memcpy(buf, inode.i_block, n);
		return 0;
	}

	{
		unsigned char* block = malloc(data->block_size);

		if(block == NULL) return ENOMEM;

		error = ext2_read_block(data, ltohl(inode.i_block[0]), block);
		if(error == 0) {
			if(n > data->block_size) n = data->block_size;
			memcpy(buf, block, n);
		}

		free(block);
		return error;
	}
}

static int ext2_symlink(struct vnode* dir, const char* name, const char* target) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	unsigned int	  ino;
	unsigned int	  existing;
	unsigned int	  block = 0;
	size_t		  tlen	= strlen(target);
	struct timeval	  now;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	if((ltohs(dir_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_find_entry(data, &dir_inode, name, &existing, NULL);
	if(error == 0) {
		error = EEXIST;
		goto out;
	}
	if(error != ENOENT) goto out;

	if(tlen > sizeof(inode.i_block) && tlen > data->block_size) {
		error = ENAMETOOLONG;
		goto out;
	}

	error = ext2_alloc_inode(data, 0, &ino);
	if(error != 0) goto out;

	memset(&inode, 0, sizeof(inode));
	inode.i_mode	    = htols(EXT2_S_IFLNK | 0777);
	inode.i_links_count = htols(1);
	inode.i_size	    = htoll((unsigned int)tlen);
	ext2_fill_owner(&inode);

	microtime(&now);
	inode.i_atime = htoll((unsigned int)now.tv_sec);
	inode.i_mtime = htoll((unsigned int)now.tv_sec);
	inode.i_ctime = htoll((unsigned int)now.tv_sec);

	if(tlen <= sizeof(inode.i_block)) {
		memcpy(inode.i_block, target, tlen);
	} else {
		unsigned char* buf;

		error = ext2_alloc_block(data, &block);
		if(error != 0) {
			ext2_free_inode(data, ino, 0);
			goto out;
		}

		buf = malloc(data->block_size);
		if(buf == NULL) {
			ext2_free_block(data, block);
			ext2_free_inode(data, ino, 0);
			error = ENOMEM;
			goto out;
		}

		memset(buf, 0, data->block_size);
		memcpy(buf, target, tlen);
		error = ext2_write_block(data, block, buf);
		free(buf);
		if(error != 0) {
			ext2_free_block(data, block);
			ext2_free_inode(data, ino, 0);
			goto out;
		}

		inode.i_block[0] = htoll(block);
		inode.i_blocks	 = htoll(data->block_size / 512);
	}

	error = ext2_write_inode(data, ino, &inode);
	if(error != 0) {
		if(block != 0) ext2_free_block(data, block);
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	error = ext2_dir_add(data, dir->data.dev, &dir_inode, name, ino, EXT2_FT_SYMLINK);
	if(error != 0) {
		ext2_delete_inode(data, ino, &inode);
		if(block != 0) ext2_free_block(data, block);
		ext2_free_inode(data, ino, 0);
		goto out;
	}

	error = 0;

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_link(struct vnode* dir, const char* name, struct vnode* target) {
	struct ext2_data* data = dir->mount->data;
	struct ext2_inode dir_inode;
	struct ext2_inode inode;
	unsigned int	  existing;
	unsigned int	  type;
	struct timeval	  now;
	int		  error;

	mutex_lock(&data->lock);

	error = ext2_read_inode(data, dir->data.dev, &dir_inode);
	if(error != 0) goto out;

	if((ltohs(dir_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		error = ENOTDIR;
		goto out;
	}

	error = ext2_read_inode(data, target->data.dev, &inode);
	if(error != 0) goto out;

	if(ltohs(inode.i_links_count) == 0) {
		error = ENOENT;
		goto out;
	}

	if((ltohs(inode.i_mode) & 0xF000) == EXT2_S_IFDIR) {
		error = EPERM;
		goto out;
	}

	error = ext2_find_entry(data, &dir_inode, name, &existing, NULL);
	if(error == 0) {
		error = EEXIST;
		goto out;
	}
	if(error != ENOENT) goto out;

	type = (ltohs(inode.i_mode) & 0xF000) == EXT2_S_IFLNK ? EXT2_FT_SYMLINK : EXT2_FT_REG_FILE;

	error = ext2_dir_add(data, dir->data.dev, &dir_inode, name, target->data.dev, type);
	if(error != 0) goto out;

	microtime(&now);
	inode.i_ctime	    = htoll((unsigned int)now.tv_sec);
	inode.i_links_count = htols(ltohs(inode.i_links_count) + 1);
	error		    = ext2_write_inode(data, target->data.dev, &inode);

out:
	mutex_unlock(&data->lock);
	return error;
}

static int ext2_mount(struct mount* mount, dev_t dev) {
	struct ext2_data* data;
	struct vnode*	  root;
	struct ext2_inode root_inode;
	unsigned char	  sb[1024];
	unsigned int	  bgd_size;
	unsigned int	  bgd_blocks;
	unsigned int	  bgd_start;
	unsigned int	  i;
	int		  error;
	int		  opened = 0;

	mount->root = NULL;
	mount->data = NULL;

	data = malloc(sizeof(*data));
	if(data == NULL) return ENOMEM;

	memset(data, 0, sizeof(*data));
	data->dev = dev;
	mutex_init(&data->lock);
	spinlock_init(&data->refs_lock);
	mount->data = data;

	if((data->sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) {
		error = ENODEV;
		goto fail;
	}

	if(data->sw->open != NULL && (error = data->sw->open(dev, O_RDWR, 0)) != 0) goto fail;

	opened = 1;

	memset(sb, 0, sizeof(sb));
	{
		struct buf b;

		memset(&b, 0, sizeof(b));
		b.dev	 = dev;
		b.blkno	 = 2;
		b.data	 = sb;
		b.bcount = sizeof(sb);
		b.flags	 = BUF_READ;

		data->sw->strategy(&b);

		if(b.flags & BUF_ERROR) {
			error = b.error != 0 ? b.error : EIO;
			goto fail;
		}
	}

	memcpy(&data->sb, sb, sizeof(data->sb));

	if(ltohs(data->sb.s_magic) != EXT2_SUPER_MAGIC) {
		error = ENODEV;
		goto fail;
	}

	data->block_size = 1024 << ltohl(data->sb.s_log_block_size);
	if(data->block_size % 512 != 0 || data->block_size > 65536) {
		error = ENODEV;
		goto fail;
	}

	data->dir_buffer = malloc(data->block_size);
	if(data->dir_buffer == NULL) {
		error = ENOMEM;
		goto fail;
	}

	data->ind      = malloc(data->block_size);
	data->dind     = malloc(data->block_size);
	data->dind_sub = malloc(data->block_size);
	if(data->ind == NULL || data->dind == NULL || data->dind_sub == NULL) {
		error = ENOMEM;
		goto fail;
	}

	data->inode_size = (ltohl(data->sb.s_rev_level) > 0) ? ltohs(data->sb.s_inode_size) : 128;
	if(data->inode_size < sizeof(struct ext2_inode) || data->inode_size > data->block_size) {
		error = ENODEV;
		goto fail;
	}

	if(ltohl(data->sb.s_blocks_per_group) == 0 || ltohl(data->sb.s_inodes_per_group) == 0) {
		error = ENODEV;
		goto fail;
	}

	data->groups_count = (ltohl(data->sb.s_blocks_count) + ltohl(data->sb.s_blocks_per_group) - 1) /
			     ltohl(data->sb.s_blocks_per_group);

	if(data->groups_count == 0 || data->groups_count > 4096) {
		error = ENODEV;
		goto fail;
	}

	bgd_size   = data->groups_count * sizeof(struct ext2_group_desc);
	bgd_blocks = (bgd_size + data->block_size - 1) / data->block_size;

	data->bgd = malloc(bgd_blocks * data->block_size);
	if(data->bgd == NULL) {
		error = ENOMEM;
		goto fail;
	}
	memset(data->bgd, 0, bgd_blocks * data->block_size);

	bgd_start	= (data->block_size == 1024) ? 2 : 1;
	data->bgd_start = bgd_start;
	for(i = 0; i < bgd_blocks; i++) {
		error = ext2_read_block(data, bgd_start + i, (unsigned char*)data->bgd + i * data->block_size);
		if(error != 0) goto fail;
	}

	root = ext2_vnode_new(data, VNODE_DIR, mount, 2);
	if(root == NULL) {
		error = ENOMEM;
		goto fail;
	}

	error = ext2_read_inode(data, 2, &root_inode);
	if(error != 0) {
		vnode_put(root);
		goto fail;
	}

	if((ltohs(root_inode.i_mode) & 0xF000) != EXT2_S_IFDIR) {
		vnode_put(root);
		error = ENODEV;
		goto fail;
	}

	mount->root = root;

	return 0;

fail:
	mount->data = NULL;
	if(opened && data->sw->close != NULL) data->sw->close(dev, O_RDWR, 0);
	free(data->ind);
	free(data->dind);
	free(data->dind_sub);
	free(data->bgd);
	free(data->dir_buffer);
	free(data);

	return error;
}

static int ext2_unmount(struct mount* mount) {
	struct ext2_data* data	= mount->data;
	int		  error = 0;

	if(data == NULL) return 0;

	if(data->sw != NULL && data->sw->close != NULL) error = data->sw->close(data->dev, O_RDWR, 0);

	while(data->refs != NULL) {
		struct ext2_inode_ref* ref = data->refs;

		data->refs = ref->next;
		free(ref);
	}
	while(data->refs_free != NULL) {
		struct ext2_inode_ref* ref = data->refs_free;

		data->refs_free = ref->next;
		free(ref);
	}

	free(data->ind);
	free(data->dind);
	free(data->dind_sub);
	free(data->bgd);
	free(data->dir_buffer);
	free(data);

	mount->data = NULL;

	return error;
}

static int ext2_statfs(struct mount* mount, struct statfs* buf) {
	struct ext2_data* data = mount->data;
	unsigned int	  bfree;
	unsigned int	  reserved;

	mutex_lock(&data->lock);

	bfree	 = ltohl(data->sb.s_free_blocks_count);
	reserved = ltohl(data->sb.s_r_blocks_count);

	buf->f_bsize  = data->block_size;
	buf->f_iosize = data->block_size;
	buf->f_blocks = ltohl(data->sb.s_blocks_count);
	buf->f_bfree  = bfree;
	buf->f_bavail = bfree > reserved ? bfree - reserved : 0;
	buf->f_files  = ltohl(data->sb.s_inodes_count);
	buf->f_ffree  = ltohl(data->sb.s_free_inodes_count);

	mutex_unlock(&data->lock);

	return 0;
}

struct vfs_ops ext2 = {
    ext2_mount,
    ext2_unmount,
    ext2_statfs};
