#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

int ttyname_r(int fd, char* buf, size_t size) {
	struct stat    st;
	struct stat    est;
	DIR*	       dir;
	struct dirent* ent;
	char	       path[64];
	int	       found;

	if(!isatty(fd)) return ENOTTY;
	if(fstat(fd, &st) != 0) return errno;

	dir = opendir("/dev");
	if(dir == NULL) return errno;

	found = 0;
	while((ent = readdir(dir)) != NULL) {
		if(strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0 || strcmp(ent->d_name, "tty") == 0) continue;

		snprintf(path, sizeof(path), "/dev/%s", ent->d_name);

		if(stat(path, &est) != 0) continue;
		if(!S_ISCHR(est.st_mode)) continue;
		if(est.st_rdev != st.st_rdev) continue;

		found = 1;
		break;
	}

	closedir(dir);

	if(!found) return ENODEV;
	if(strlen(path) + 1 > size) return ERANGE;

	strcpy(buf, path);

	return 0;
}

char* ttyname(int fd) {
	static char buf[64];
	int	    error;

	error = ttyname_r(fd, buf, sizeof(buf));
	if(error != 0) {
		errno = error;
		return NULL;
	}

	return buf;
}
