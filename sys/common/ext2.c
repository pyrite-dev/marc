#include <sys/ext2.h>
#include <sys/bdev.h>
#include <sys/buf.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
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

struct ext2_data {
	dev_t			dev;
	struct bdevsw*		sw;
	struct ext2_superblock	sb;
	struct ext2_group_desc* bgd;
	unsigned int		block_size;
	unsigned int		groups_count;
	unsigned int		inode_size;
};

static int ext2_lookup(struct vnode* dir, const char* name, struct vnode** result);
static int ext2_readdir(struct vnode* dir, off_t index, unsigned int* ino, char* name, size_t name_size);
static int ext2_read(struct vnode* vnode, struct uio* uio);
static int ext2_size(struct vnode* vnode, off_t* size);
static int ext2_getattr(struct vnode* vnode, struct stat* stat);
static int ext2_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which);

static const struct vnode_ops ext2_ops = {
    ext2_lookup,
    ext2_readdir,
    ext2_read,
    NULL,
    ext2_size,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    ext2_getattr,
    ext2_setattr};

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

static int ext2_write_block(struct ext2_data* data, unsigned int block, void* buffer) {
	struct buf b;

	if(block == 0) return EIO;

	memset(&b, 0, sizeof(b));
	b.dev	 = data->dev;
	b.blkno	 = block * (data->block_size / 512);
	b.data	 = buffer;
	b.bcount = data->block_size;
	b.flags	 = BUF_WRITE;

	data->sw->strategy(&b);

	if(b.flags & BUF_ERROR) return b.error != 0 ? b.error : EIO;

	return 0;
}

static int ext2_read_inode(struct ext2_data* data, unsigned int inode_num, struct ext2_inode* inode) {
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

	memcpy(inode, buffer + offset, sizeof(struct ext2_inode));
	free(buffer);
	return 0;
}

static unsigned int ext2_get_block_address(struct ext2_data* data, struct ext2_inode* inode, unsigned int logical_block) {
	unsigned int p_per_b = data->block_size / 4;

	if(logical_block < 12) {
		return ltohl(inode->i_block[logical_block]);
	}
	logical_block -= 12;

	if(logical_block < p_per_b) {
		unsigned int* indirect = malloc(data->block_size);
		unsigned int  phys;

		if(indirect == NULL) return 0;
		ext2_read_block(data, ltohl(inode->i_block[12]), indirect);
		phys = ltohl(indirect[logical_block]);
		free(indirect);
		return phys;
	}
	logical_block -= p_per_b;

	if(logical_block < p_per_b * p_per_b) {
		unsigned int* indirect = malloc(data->block_size);
		unsigned int  phys     = 0;
		unsigned int* indirect2;

		if(indirect == NULL) return 0;
		ext2_read_block(data, ltohl(inode->i_block[13]), indirect);
		indirect2 = malloc(data->block_size);
		if(indirect2 != NULL) {
			ext2_read_block(data, ltohl(indirect[logical_block / p_per_b]), indirect2);
			phys = ltohl(indirect2[logical_block % p_per_b]);
			free(indirect2);
		}
		free(indirect);
		return phys;
	}

	/* Triply indirect skipped for simplicity, as in triakrnl. */
	return 0;
}

static int ext2_read(struct vnode* vnode, struct uio* uio) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	off_t		  offset = uio->uio_offset;
	size_t		  size;
	unsigned int	  block_start;
	unsigned int	  block_end;
	unsigned int	  offset_in_block;
	unsigned char*	  temp;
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

	temp = malloc(data->block_size);
	if(temp == NULL) return ENOMEM;

	for(b = block_start; b <= block_end; b++) {
		unsigned int phys	 = ext2_get_block_address(data, &inode, b);
		unsigned int copy_offset = (b == block_start) ? offset_in_block : 0;
		unsigned int copy_size	 = data->block_size - copy_offset;

		if(phys == 0)
			memset(temp, 0, data->block_size);
		else {
			error = ext2_read_block(data, phys, temp);
			if(error != 0) {
				free(temp);
				return error;
			}
		}

		if(total_read + copy_size > size) copy_size = size - total_read;

		error = uiomove(temp + copy_offset, copy_size, uio);
		if(error != 0) {
			free(temp);
			return error;
		}

		total_read += copy_size;
		if(total_read >= size) break;
	}

	free(temp);

	return 0;
}

static int ext2_readdir(struct vnode* vnode, off_t index, unsigned int* ino, char* name, size_t name_size) {
	struct ext2_data* data = vnode->mount->data;
	struct ext2_inode inode;
	unsigned char*	  buffer;
	unsigned int	  current_index = 0;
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

			if(ltohl(de->inode) != 0) {
				if(current_index == (unsigned int)index) {
					unsigned int name_len = de->name_len;

					if(name_len + 1 > name_size) {
						free(buffer);
						return ENAMETOOLONG;
					}

					memcpy(name, de->name, name_len);
					name[name_len] = 0;
					*ino	       = ltohl(de->inode);

					free(buffer);
					return 0;
				}
				current_index++;
			}
			offset += rec_len;
		}
	}

	free(buffer);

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
				case EXT2_S_IFREG:
				default:
					type = VNODE_REG;
				}

				node = vnode_alloc(type, &ext2_ops, vnode->mount);
				if(node == NULL) {
					free(buffer);
					return ENOMEM;
				}

				node->data.dev = ltohl(de->inode);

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
	stat->st_flags	= ltohl(inode.i_flags);

	return 0;
}

static int ext2_setattr(struct vnode* vnode, mode_t mode, uid_t uid, gid_t gid, time_t atime, time_t mtime, u_long flags, int which) {
	struct ext2_data*  data	     = vnode->mount->data;
	unsigned int	   inode_num = vnode->data.dev;
	unsigned int	   group     = (inode_num - 1) / ltohl(data->sb.s_inodes_per_group);
	unsigned int	   index     = (inode_num - 1) % ltohl(data->sb.s_inodes_per_group);
	unsigned int	   block     = ltohl(data->bgd[group].bg_inode_table) + (index * data->inode_size) / data->block_size;
	unsigned int	   offset    = (index * data->inode_size) % data->block_size;
	unsigned char*	   buffer;
	struct ext2_inode* inode;
	struct timeval	   now;
	int		   error;

	buffer = malloc(data->block_size);
	if(buffer == NULL) return ENOMEM;

	error = ext2_read_block(data, block, buffer);
	if(error != 0) {
		free(buffer);
		return error;
	}

	inode = (struct ext2_inode*)(buffer + offset);

	if(which & VNODE_SATTR_MODE)
		inode->i_mode = htols((ltohs(inode->i_mode) & 0170000) | (mode & 07777));
	if(which & VNODE_SATTR_UID) inode->i_uid = htols((unsigned short)uid);
	if(which & VNODE_SATTR_GID) inode->i_gid = htols((unsigned short)gid);
	if(which & VNODE_SATTR_ATIME) inode->i_atime = htoll((unsigned int)atime);
	if(which & VNODE_SATTR_MTIME) inode->i_mtime = htoll((unsigned int)mtime);
	if(which & VNODE_SATTR_FLAGS) inode->i_flags = htoll((unsigned int)flags);

	/* ctime follows any metadata change (uptime on Marc, no RTC). */
	microtime(&now);
	inode->i_ctime = htoll((unsigned int)now.tv_sec);

	error = ext2_write_block(data, block, buffer);

	free(buffer);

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

	if((data->sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) {
		error = ENODEV;
		goto fail;
	}

	if(data->sw->open != NULL && (error = data->sw->open(dev, O_RDONLY, 0)) != 0) goto fail;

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

	bgd_start = (data->block_size == 1024) ? 2 : 1;
	for(i = 0; i < bgd_blocks; i++) {
		error = ext2_read_block(data, bgd_start + i, (unsigned char*)data->bgd + i * data->block_size);
		if(error != 0) goto fail;
	}

	root = vnode_alloc(VNODE_DIR, &ext2_ops, mount);
	if(root == NULL) {
		error = ENOMEM;
		goto fail;
	}
	root->data.dev = 2;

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
	mount->data = data;

	return 0;

fail:
	if(opened && data->sw->close != NULL) data->sw->close(dev, O_RDONLY, 0);
	free(data->bgd);
	free(data);

	return error;
}

static int ext2_unmount(struct mount* mount) {
	struct ext2_data* data	= mount->data;
	int		  error = 0;

	if(data == NULL) return 0;

	if(data->sw != NULL && data->sw->close != NULL) error = data->sw->close(data->dev, O_RDONLY, 0);

	free(data->bgd);
	free(data);

	mount->data = NULL;

	return error;
}

struct vfs_ops ext2 = {
    ext2_mount,
    ext2_unmount};
