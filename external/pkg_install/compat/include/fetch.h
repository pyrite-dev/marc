#ifndef _PKG_COMPAT_FETCH_H_
#define _PKG_COMPAT_FETCH_H_

#include <sys/types.h>
#include <sys/time.h>
#include <stddef.h>

struct url {
	char*  path;
	off_t  offset;
	time_t last_modified;
};

struct url_stat {
	off_t  size;
	time_t mtime;
};

struct url_list {
	size_t	    length;
	struct url* urls;
};

typedef struct fetchIO fetchIO;

extern char* fetchLastErrString;
extern int   fetchLastErrCode;

#define FETCH_UNCHANGED 1

void fetchConnectionCacheInit(int, int);
struct url* fetchParseURL(const char*);
struct url* fetchCopyURL(const struct url*);
char* fetchStringifyURL(const struct url*);
void fetchFreeURL(struct url*);
fetchIO* fetchXGet(struct url*, struct url_stat*, const char*);
ssize_t fetchIO_read(fetchIO*, void*, size_t);
void fetchIO_close(fetchIO*);
void fetchInitURLList(struct url_list*);
int fetchList(struct url_list*, struct url*, const char*, const char*);
void fetchFreeURLList(struct url_list*);
char* fetchUnquoteFilename(struct url*);

#endif
