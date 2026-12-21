#include <sys/statvfs.h>
#include <sys/stat.h>
#include <errno.h>
#include <stddef.h>

int statvfs(const char* path, struct statvfs* buf) {
	struct stat st;

	if(buf == NULL) {
		errno = EINVAL;
		return -1;
	}
	if(stat(path, &st) != 0) return -1;

	buf->f_bsize   = 4096;
	buf->f_frsize  = 4096;
	buf->f_blocks  = 65536; /* 256 MiB */
	buf->f_bfree   = 49152; /* 192 MiB */
	buf->f_bavail  = 49152;
	buf->f_files   = 65536;
	buf->f_ffree   = 60000;
	buf->f_favail  = 60000;
	buf->f_fsid    = 0;
	buf->f_flag    = 0;
	buf->f_namemax = 255;

	return 0;
}

int fstatvfs(int fd, struct statvfs* buf) {
	if(buf == NULL) {
		errno = EINVAL;
		return -1;
	}
	return statvfs("/", buf);
}
