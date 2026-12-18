#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static int at_enter(int dirfd, const char* path, int* saved) {
	int fd;

	*saved = -1;

	if(path == NULL) {
		errno = EINVAL;
		return -1;
	}

	if(dirfd == AT_FDCWD || path[0] == '/') return 0;

	if(dirfd < 0) {
		errno = EBADF;
		return -1;
	}

	fd = open(".", O_RDONLY);
	if(fd < 0) return -1;

	if(fchdir(dirfd) != 0) {
		int e = errno;
		close(fd);
		errno = e;
		return -1;
	}

	*saved = fd;
	return 1;
}

static void at_leave(int saved) {
	int e = errno;

	if(saved >= 0) {
		fchdir(saved);
		close(saved);
	}

	errno = e;
}

int openat(int dirfd, const char* pathname, int flags, ...) {
	mode_t mode = 0;
	int    saved;
	int    fd;

	if(flags & O_CREAT) {
		va_list ap;

		va_start(ap, flags);
		mode = va_arg(ap, mode_t);
		va_end(ap);
	}

	if(at_enter(dirfd, pathname, &saved) < 0) return -1;

	fd = open(pathname, flags, mode);
	at_leave(saved);

	return fd;
}

int fstatat(int dirfd, const char* path, struct stat* buf, int flags) {
	int saved;
	int r;

	if(flags & ~(AT_SYMLINK_NOFOLLOW | AT_EMPTY_PATH)) {
		errno = EINVAL;
		return -1;
	}

	if((flags & AT_EMPTY_PATH) && path != NULL && path[0] == '\0') return fstat(dirfd, buf);

	if(at_enter(dirfd, path, &saved) < 0) return -1;

	if(flags & AT_SYMLINK_NOFOLLOW)
		r = lstat(path, buf);
	else
		r = stat(path, buf);

	at_leave(saved);

	return r;
}

int mkdirat(int dirfd, const char* path, mode_t mode) {
	int saved;
	int r;

	if(at_enter(dirfd, path, &saved) < 0) return -1;
	r = mkdir(path, mode);
	at_leave(saved);

	return r;
}

int unlinkat(int dirfd, const char* path, int flags) {
	int saved;
	int r;

	if(flags & ~AT_REMOVEDIR) {
		errno = EINVAL;
		return -1;
	}

	if(at_enter(dirfd, path, &saved) < 0) return -1;

	if(flags & AT_REMOVEDIR)
		r = rmdir(path);
	else
		r = unlink(path);

	at_leave(saved);

	return r;
}

static int make_abs(int dirfd, const char* path, char* buf) {
	char   cwd[PATH_MAX];
	size_t l;

	if(path == NULL) {
		errno = EINVAL;
		return -1;
	}

	if(path[0] == '/') {
		strncpy(buf, path, PATH_MAX - 1);
		buf[PATH_MAX - 1] = '\0';
		return 0;
	}

	if(dirfd == AT_FDCWD) {
		if(getcwd(cwd, sizeof(cwd)) == NULL) return -1;
	} else {
		int saved;
		int r, e;

		if(dirfd < 0) {
			errno = EBADF;
			return -1;
		}

		saved = open(".", O_RDONLY);
		if(saved < 0) return -1;

		if(fchdir(dirfd) != 0) {
			int e = errno;
			close(saved);
			errno = e;
			return -1;
		}

		r = getcwd(cwd, sizeof(cwd)) != NULL ? 0 : -1;
		e = errno;

		fchdir(saved);
		close(saved);
		if(r != 0) {
			errno = e;
			return -1;
		}
	}

	l = strlen(cwd);
	if(l + 1 + strlen(path) + 1 > PATH_MAX) {
		errno = ENAMETOOLONG;
		return -1;
	}

	strcpy(buf, cwd);
	if(l == 0 || buf[l - 1] != '/') buf[l++] = '/';
	strcpy(buf + l, path);

	return 0;
}

int renameat(int olddirfd, const char* oldpath, int newdirfd, const char* newpath) {
	char oldabs[PATH_MAX];
	int  saved;
	int  r, e;

	if(oldpath == NULL || newpath == NULL) {
		errno = EINVAL;
		return -1;
	}

	if(olddirfd == AT_FDCWD && newdirfd == AT_FDCWD) return rename(oldpath, newpath);

	if(make_abs(olddirfd, oldpath, oldabs) != 0) return -1;

	if(newdirfd == AT_FDCWD || newpath[0] == '/') return rename(oldabs, newpath);

	saved = open(".", O_RDONLY);
	if(saved < 0) return -1;

	if(fchdir(newdirfd) != 0) {
		int e = errno;
		close(saved);
		errno = e;
		return -1;
	}

	r = rename(oldabs, newpath);
	e = errno;

	fchdir(saved);
	close(saved);
	if(r != 0) errno = e;

	return r;
}

int linkat(int olddirfd, const char* oldpath, int newdirfd, const char* newpath, int flags) {
	char oldabs[PATH_MAX];
	int  saved;
	int  r, e;

	if(flags & ~AT_SYMLINK_FOLLOW) {
		errno = EINVAL;
		return -1;
	}

	if(oldpath == NULL || newpath == NULL) {
		errno = EINVAL;
		return -1;
	}

	if(olddirfd == AT_FDCWD && newdirfd == AT_FDCWD) return link(oldpath, newpath);

	if(make_abs(olddirfd, oldpath, oldabs) != 0) return -1;

	if(newdirfd == AT_FDCWD || newpath[0] == '/') return link(oldabs, newpath);

	saved = open(".", O_RDONLY);
	if(saved < 0) return -1;

	if(fchdir(newdirfd) != 0) {
		int e = errno;
		close(saved);
		errno = e;
		return -1;
	}

	r = link(oldabs, newpath);
	e = errno;

	fchdir(saved);
	close(saved);
	if(r != 0) errno = e;

	return r;
}

int symlinkat(const char* target, int newdirfd, const char* linkpath) {
	int saved;
	int r;

	if(at_enter(newdirfd, linkpath, &saved) < 0) return -1;
	r = symlink(target, linkpath);
	at_leave(saved);

	return r;
}

ssize_t readlinkat(int dirfd, const char* path, char* buf, size_t bufsiz) {
	int	saved;
	ssize_t r;

	if(at_enter(dirfd, path, &saved) < 0) return -1;
	r = readlink(path, buf, bufsiz);
	at_leave(saved);

	return r;
}

int faccessat(int dirfd, const char* path, int mode, int flags) {
	int saved;
	int r;

	if(flags != 0) {
		errno = EINVAL;
		return -1;
	}

	if(at_enter(dirfd, path, &saved) < 0) return -1;
	r = access(path, mode);
	at_leave(saved);

	return r;
}

int fchmodat(int dirfd, const char* path, mode_t mode, int flags) {
	int saved;
	int r;

	if(flags != 0) {
		errno = ENOSYS;
		return -1;
	}

	if(at_enter(dirfd, path, &saved) < 0) return -1;
	r = chmod(path, mode);
	at_leave(saved);

	return r;
}

int fchownat(int dirfd, const char* path, uid_t uid, gid_t gid, int flags) {
	int saved;
	int r;

	if(flags & AT_SYMLINK_NOFOLLOW) {
		errno = ENOSYS;
		return -1;
	}

	if(flags & ~AT_SYMLINK_FOLLOW) {
		errno = EINVAL;
		return -1;
	}

	if(at_enter(dirfd, path, &saved) < 0) return -1;
	r = chown(path, uid, gid);
	at_leave(saved);

	return r;
}

int utimensat(int dirfd, const char* path, const struct timespec times[2], int flags) {
	struct timeval	      tv[2];
	const struct timeval* tvp = NULL;
	int		      saved;
	int		      r;

	if(flags != 0) {
		errno = ENOSYS;
		return -1;
	}

	if(path == NULL) {
		errno = EINVAL;
		return -1;
	}

	if(at_enter(dirfd, path, &saved) < 0) return -1;

	if(times != NULL) {
		time_t	    now = time(NULL);
		struct stat st;
		int	    have_st = 0;
		int	    i;

		for(i = 0; i < 2; i++) {
			if(times[i].tv_nsec == UTIME_OMIT) {
				if(!have_st) {
					if(stat(path, &st) != 0) {
						at_leave(saved);
						return -1;
					}
					have_st = 1;
				}

				tv[i].tv_sec = i == 0 ? st.st_atime : st.st_mtime;
			} else if(times[i].tv_nsec == UTIME_NOW) {
				tv[i].tv_sec = now;
			} else {
				tv[i].tv_sec = times[i].tv_sec;
			}

			tv[i].tv_usec = 0;
		}

		tvp = tv;
	}

	r = utimes(path, tvp);
	at_leave(saved);

	return r;
}
