#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <fetch.h>

struct fetchIO {
	int fd;
};

char* fetchLastErrString = "no error";
int   fetchLastErrCode	  = 0;

static char* dupstr(const char* s) {
	size_t len;
	char*  p;

	if(s == NULL) s = "";
	len = strlen(s) + 1;
	p   = malloc(len);
	if(p != NULL) memcpy(p, s, len);
	return p;
}

static void set_error(const char* msg) {
	fetchLastErrString = (char*)msg;
}

void fetchConnectionCacheInit(int maxconn, int maxhost) {
	(void)maxconn;
	(void)maxhost;
}

struct url* fetchParseURL(const char* str) {
	struct url* u;
	const char* p;
	size_t	    len;

	if(str == NULL) return NULL;
	while(*str == ' ' || *str == '\t') str++;
	p = str;
	if(strncmp(p, "file://", 7) == 0)
		p += 7;
	else if(strstr(p, "://") != NULL) {
		set_error("remote URL fetching is not supported");
		return NULL;
	}
	if(*p == '\0') return NULL;
	len = strlen(p);
	u   = calloc(1, sizeof(*u));
	if(u == NULL) return NULL;
	u->path = malloc(len + 1);
	if(u->path == NULL) {
		free(u);
		return NULL;
	}
	memcpy(u->path, p, len + 1);
	return u;
}

struct url* fetchCopyURL(const struct url* src) {
	struct url* u;

	if(src == NULL) return NULL;
	u = calloc(1, sizeof(*u));
	if(u == NULL) return NULL;
	u->path	     = dupstr(src->path);
	u->offset    = src->offset;
	u->last_modified = src->last_modified;
	if(u->path == NULL) {
		free(u);
		return NULL;
	}
	return u;
}

char* fetchStringifyURL(const struct url* url) {
	if(url == NULL || url->path == NULL) return NULL;
	return dupstr(url->path);
}

void fetchFreeURL(struct url* url) {
	if(url == NULL) return;
	free(url->path);
	free(url);
}

void fetchInitURLList(struct url_list* ue) {
	if(ue == NULL) return;
	ue->length = 0;
	ue->urls   = NULL;
}

void fetchFreeURLList(struct url_list* ue) {
	size_t i;

	if(ue == NULL) return;
	for(i = 0; i < ue->length; i++) free(ue->urls[i].path);
	free(ue->urls);
	ue->urls   = NULL;
	ue->length = 0;
}

int fetchList(struct url_list* ue, struct url* url, const char* pattern,
    const char* flags) {
	DIR*	       dir;
	struct dirent* de;
	char*	       base;
	size_t	       blen;

	(void)flags;
	if(ue == NULL || url == NULL || url->path == NULL) return -1;
	dir = opendir(url->path);
	if(dir == NULL) {
		set_error("cannot open directory");
		return -1;
	}
	base = url->path;
	blen = strlen(base);
	while((de = readdir(dir)) != NULL) {
		struct url* n;
		char*	    np;
		size_t	    nlen;

		if(strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
			continue;
		if(pattern != NULL && fnmatch(pattern, de->d_name, 0) != 0) continue;
		nlen = blen + (blen && base[blen - 1] == '/' ? 0 : 1) +
		    strlen(de->d_name) + 1;
		np = malloc(nlen);
		if(np == NULL) continue;
		if(blen && base[blen - 1] == '/')
			snprintf(np, nlen, "%s%s", base, de->d_name);
		else
			snprintf(np, nlen, "%s/%s", base, de->d_name);
		ue->urls = realloc(ue->urls, (ue->length + 1) * sizeof(*ue->urls));
		if(ue->urls == NULL) {
			free(np);
			closedir(dir);
			return -1;
		}
		n = &ue->urls[ue->length];
		memset(n, 0, sizeof(*n));
		n->path = np;
		ue->length++;
	}
	closedir(dir);
	return 0;
}

char* fetchUnquoteFilename(struct url* url) {
	const char* p;
	const char* base;

	if(url == NULL || url->path == NULL) return NULL;
	base = url->path;
	for(p = url->path; *p != '\0'; p++) {
		if(*p == '/') base = p + 1;
	}
	return dupstr(base);
}

fetchIO* fetchXGet(struct url* url, struct url_stat* st, const char* flags) {
	struct fetchIO* f;
	struct stat	sb;
	int		fd;

	(void)flags;
	if(url == NULL || url->path == NULL) {
		set_error("invalid URL");
		return NULL;
	}
	fd = open(url->path, O_RDONLY);
	if(fd < 0) {
		set_error("cannot open file");
		return NULL;
	}
	if(fstat(fd, &sb) != 0) {
		close(fd);
		set_error("cannot stat file");
		return NULL;
	}
	if(st != NULL) {
		st->size  = sb.st_size;
		st->mtime = sb.st_mtime;
	}
	f = malloc(sizeof(*f));
	if(f == NULL) {
		close(fd);
		return NULL;
	}
	f->fd = fd;
	return f;
}

ssize_t fetchIO_read(fetchIO* f, void* buf, size_t len) {
	ssize_t n;

	if(f == NULL) return -1;
	n = read(f->fd, buf, len);
	if(n < 0) set_error("read error");
	return n;
}

void fetchIO_close(fetchIO* f) {
	if(f == NULL) return;
	close(f->fd);
	free(f);
}
