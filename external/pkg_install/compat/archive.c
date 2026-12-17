#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <zlib.h>

#include "archive.h"
#include "archive_entry.h"

struct archive_entry {
	char*	pathname;
	char*	uname;
	char*	gname;
	char*	symlink;
	char*	hardlink;
	int64_t size;
	mode_t	mode;
	uid_t	uid;
	gid_t	gid;
	dev_t	rdev;
	time_t	mtime;
	long	mtime_nsec;
};

struct archive_entry_linkresolver {
	int dummy;
};

enum {
	ARCH_KIND_READ = 1,
	ARCH_KIND_WRITE,
	ARCH_KIND_DISK
};

struct archive {
	int  kind;
	char error[256];

	/* read state */
	int	       allow_tar;
	int	       allow_ar;
	int	       allow_raw;
	unsigned char* data;
	size_t	       data_len;
	size_t	       data_pos;
	int	       read_started;
	int	       raw_created;
	struct archive_entry* entry;
	size_t	       entry_data_start;
	int64_t	       entry_data_len;
	int64_t	       entry_data_pos;
	int	       entry_has_data;
	void*	       client_data;
	archive_open_callback*	 open_cb;
	archive_read_callback*	 read_cb;
	archive_close_callback*	 close_cb;
	int	       callbacks_open;

	/* write state */
	FILE*		 out;
	int		 write_filter;
	int		 write_format;
	int		 write_open;
	int		 write_active;
	int64_t		 write_size;
	int64_t		 write_written;
	int		 z_init;
	z_stream	 zstrm;
	unsigned char	 zbuf[32768];

	/* disk write state */
	int		 disk_flags;
	struct archive_entry* disk_entry;
	char*		 disk_path;
	int		 disk_fd;
	int		 disk_type;
};

static char* dupstr(const char* s) {
	size_t len;
	char*  p;

	if(s == NULL) return NULL;
	len = strlen(s) + 1;
	p   = malloc(len);
	if(p != NULL) memcpy(p, s, len);
	return p;
}

static void set_error(struct archive* a, const char* fmt, ...) {
	va_list ap;

	if(a == NULL) return;
	va_start(ap, fmt);
	vsnprintf(a->error, sizeof(a->error), fmt, ap);
	va_end(ap);
}

static char* replace_string(char* old, const char* s) {
	char* n = s ? dupstr(s) : NULL;
	free(old);
	return n;
}

static void entry_clear(struct archive_entry* e) {
	if(e == NULL) return;
	free(e->pathname);
	free(e->uname);
	free(e->gname);
	free(e->symlink);
	free(e->hardlink);
	memset(e, 0, sizeof(*e));
}

struct archive_entry* archive_entry_new(void) {
	return calloc(1, sizeof(struct archive_entry));
}

void archive_entry_free(struct archive_entry* e) {
	if(e == NULL) return;
	entry_clear(e);
	free(e);
}

struct archive_entry* archive_entry_clone(struct archive_entry* src) {
	struct archive_entry* dst;

	if(src == NULL) return NULL;
	dst = archive_entry_new();
	if(dst == NULL) return NULL;
	dst->pathname  = dupstr(src->pathname);
	dst->uname     = dupstr(src->uname);
	dst->gname     = dupstr(src->gname);
	dst->symlink   = dupstr(src->symlink);
	dst->hardlink  = dupstr(src->hardlink);
	dst->size      = src->size;
	dst->mode      = src->mode;
	dst->uid       = src->uid;
	dst->gid       = src->gid;
	dst->rdev      = src->rdev;
	dst->mtime     = src->mtime;
	dst->mtime_nsec = src->mtime_nsec;
	return dst;
}

void archive_entry_copy_stat(struct archive_entry* e, const struct stat* st) {
	if(e == NULL || st == NULL) return;
	e->size = st->st_size;
	e->mode = st->st_mode;
	e->uid  = st->st_uid;
	e->gid  = st->st_gid;
	e->rdev = st->st_rdev;
	e->mtime = st->st_mtime;
	e->mtime_nsec = st->st_mtimespec.tv_nsec;
}

const char* archive_entry_pathname(struct archive_entry* e) {
	return e ? e->pathname : NULL;
}

void archive_entry_set_pathname(struct archive_entry* e, const char* s) {
	if(e) e->pathname = replace_string(e->pathname, s);
}

int64_t archive_entry_size(struct archive_entry* e) {
	return e ? e->size : 0;
}

void archive_entry_set_size(struct archive_entry* e, int64_t sz) {
	if(e) e->size = sz;
}

mode_t archive_entry_mode(struct archive_entry* e) {
	return e ? e->mode : 0;
}

void archive_entry_set_mode(struct archive_entry* e, mode_t m) {
	if(e) e->mode = m;
}

mode_t archive_entry_filetype(struct archive_entry* e) {
	if(e == NULL) return 0;
	return e->mode & S_IFMT;
}

void archive_entry_set_uname(struct archive_entry* e, const char* s) {
	if(e) e->uname = replace_string(e->uname, s);
}

void archive_entry_set_gname(struct archive_entry* e, const char* s) {
	if(e) e->gname = replace_string(e->gname, s);
}

void archive_entry_set_uid(struct archive_entry* e, uid_t uid) {
	if(e) e->uid = uid;
}

void archive_entry_set_gid(struct archive_entry* e, gid_t gid) {
	if(e) e->gid = gid;
}

void archive_entry_set_symlink(struct archive_entry* e, const char* s) {
	if(e) e->symlink = replace_string(e->symlink, s);
}

const char* archive_entry_symlink(struct archive_entry* e) {
	return e ? e->symlink : NULL;
}

const char* archive_entry_hardlink(struct archive_entry* e) {
	return e ? e->hardlink : NULL;
}

struct archive_entry_linkresolver* archive_entry_linkresolver_new(void) {
	return calloc(1, sizeof(struct archive_entry_linkresolver));
}

void archive_entry_linkresolver_set_strategy(struct archive_entry_linkresolver* r,
    int format) {
	(void)r;
	(void)format;
}

void archive_entry_linkify(struct archive_entry_linkresolver* r,
    struct archive_entry** entry, struct archive_entry** sparse) {
	(void)r;
	if(sparse != NULL) *sparse = NULL;
	/* Leave entry untouched: write every file independently. */
	(void)entry;
}

void archive_entry_linkresolver_free(struct archive_entry_linkresolver* r) {
	free(r);
}

/* ------------------------------------------------------------------ */
/* Reading                                                            */

static int grow_buffer(unsigned char** buf, size_t* cap, size_t need) {
	unsigned char* nb;
	size_t	       ncap;

	if(need <= *cap) return 0;
	ncap = *cap ? *cap : 4096;
	while(ncap < need) {
		if(ncap > ((size_t)-1) / 2) {
			ncap = need;
			break;
		}
		ncap *= 2;
	}
	nb = realloc(*buf, ncap);
	if(nb == NULL) return -1;
	*buf = nb;
	*cap = ncap;
	return 0;
}

static int read_fd_all(int fd, unsigned char** out, size_t* out_len) {
	unsigned char* buf = NULL;
	size_t	       len = 0, cap = 0;

	for(;;) {
		ssize_t n;
		if(grow_buffer(&buf, &cap, len + 65536) != 0) {
			free(buf);
			return -1;
		}
		n = read(fd, buf + len, cap - len);
		if(n < 0) {
			if(errno == EINTR) continue;
			free(buf);
			return -1;
		}
		if(n == 0) break;
		len += (size_t)n;
	}
	*out = buf;
	*out_len = len;
	return 0;
}

static int gunzip_buffer(const unsigned char* in, size_t in_len,
    unsigned char** out, size_t* out_len) {
	z_stream strm;
	unsigned char* buf = NULL;
	size_t	       len = 0, cap = 0;
	int	       rv = -1;

	memset(&strm, 0, sizeof(strm));
	if(inflateInit2(&strm, 16 + MAX_WBITS) != Z_OK) return -1;
	strm.next_in  = (Bytef*)in;
	strm.avail_in = (uInt)in_len;

	for(;;) {
		int r;
		if(grow_buffer(&buf, &cap, len + 65536) != 0) goto out;
		strm.next_out  = buf + len;
		strm.avail_out = (uInt)(cap - len);
		r = inflate(&strm, Z_NO_FLUSH);
		len = cap - strm.avail_out;
		if(r == Z_STREAM_END) {
			rv = 0;
			break;
		}
		if(r == Z_OK || r == Z_BUF_ERROR) {
			if(strm.avail_in == 0 && strm.avail_out != 0) {
				/* Truncated stream. */
				rv = -1;
				break;
			}
			continue;
		}
		rv = -1;
		break;
	}

out:
	inflateEnd(&strm);
	if(rv == 0) {
		*out = buf;
		*out_len = len;
	} else {
		free(buf);
	}
	return rv;
}

static int archive_read_prepare(struct archive* a) {
	if(a->data_len >= 2 && a->data[0] == 0x1f && a->data[1] == 0x8b) {
		unsigned char* out = NULL;
		size_t	       out_len = 0;
		if(gunzip_buffer(a->data, a->data_len, &out, &out_len) != 0) {
			set_error(a, "cannot decompress gzip archive");
			return -1;
		}
		free(a->data);
		a->data = out;
		a->data_len = out_len;
	} else if(a->data_len >= 3 && a->data[0] == 'B' && a->data[1] == 'Z' &&
	    a->data[2] == 'h') {
		set_error(a, "bzip2 compression is not supported");
		return -1;
	} else if(a->data_len >= 6 && a->data[0] == 0xfd && a->data[1] == 0x37 &&
	    a->data[2] == 0x7a && a->data[3] == 0x58 && a->data[4] == 0x5a &&
	    a->data[5] == 0x00) {
		set_error(a, "xz compression is not supported");
		return -1;
	}
	return 0;
}

struct archive* archive_read_new(void) {
	struct archive* a = calloc(1, sizeof(*a));
	if(a != NULL) {
		a->kind = ARCH_KIND_READ;
		a->entry = archive_entry_new();
		if(a->entry == NULL) {
			free(a);
			return NULL;
		}
	}
	return a;
}

int archive_read_support_filter_gzip(struct archive* a) {
	(void)a;
	return ARCHIVE_OK;
}

int archive_read_support_filter_bzip2(struct archive* a) {
	(void)a;
	return ARCHIVE_OK;
}

int archive_read_support_filter_xz(struct archive* a) {
	(void)a;
	return ARCHIVE_OK;
}

int archive_read_support_format_tar(struct archive* a) {
	if(a) a->allow_tar = 1;
	return ARCHIVE_OK;
}

int archive_read_support_format_ar(struct archive* a) {
	if(a) a->allow_ar = 1;
	return ARCHIVE_OK;
}

int archive_read_support_format_raw(struct archive* a) {
	if(a) a->allow_raw = 1;
	return ARCHIVE_OK;
}

int archive_read_set_options(struct archive* a, const char* opts) {
	(void)a;
	(void)opts;
	return ARCHIVE_OK;
}

static int read_finish_open(struct archive* a) {
	if(archive_read_prepare(a) != 0) return -1;
	return 0;
}

int archive_read_open_memory(struct archive* a, const void* buf, size_t len) {
	unsigned char* copy;

	if(a == NULL) return -1;
	copy = malloc(len ? len : 1);
	if(copy == NULL) {
		set_error(a, "out of memory");
		return -1;
	}
	if(len) memcpy(copy, buf, len);
	free(a->data);
	a->data = copy;
	a->data_len = len;
	a->data_pos = 0;
	return read_finish_open(a);
}

int archive_read_open_fd(struct archive* a, int fd, size_t block_size) {
	unsigned char* buf = NULL;
	size_t	       len = 0;

	(void)block_size;
	if(a == NULL) return -1;
	if(read_fd_all(fd, &buf, &len) != 0) {
		set_error(a, "cannot read archive");
		return -1;
	}
	free(a->data);
	a->data = buf;
	a->data_len = len;
	a->data_pos = 0;
	return read_finish_open(a);
}

int archive_read_open_filename(struct archive* a, const char* filename,
    size_t block_size) {
	int fd;
	int r;

	(void)block_size;
	if(a == NULL || filename == NULL) return -1;
	fd = open(filename, O_RDONLY);
	if(fd < 0) {
		set_error(a, "cannot open %s: %s", filename, strerror(errno));
		return -1;
	}
	r = archive_read_open_fd(a, fd, block_size);
	close(fd);
	return r;
}

int archive_read_open(struct archive* a, void* client_data,
    archive_open_callback* open_cb, archive_read_callback* read_cb,
    archive_close_callback* close_cb) {
	unsigned char* buf = NULL;
	size_t	       len = 0, cap = 0;

	if(a == NULL || read_cb == NULL) return -1;
	a->client_data = client_data;
	a->open_cb = open_cb;
	a->read_cb = read_cb;
	a->close_cb = close_cb;
	if(open_cb != NULL) {
		if(open_cb(a, client_data) != 0) {
			set_error(a, "archive open callback failed");
			return -1;
		}
	}
	a->callbacks_open = 1;
	for(;;) {
		const void* block = NULL;
		ssize_t	    n;
		n = read_cb(a, client_data, &block);
		if(n < 0) {
			set_error(a, "archive read callback failed");
			free(buf);
			return -1;
		}
		if(n == 0) break;
		if(grow_buffer(&buf, &cap, len + (size_t)n) != 0) {
			free(buf);
			set_error(a, "out of memory");
			return -1;
		}
		memcpy(buf + len, block, (size_t)n);
		len += (size_t)n;
	}
	free(a->data);
	a->data = buf;
	a->data_len = len;
	a->data_pos = 0;
	return read_finish_open(a);
}

static int parse_octal(const unsigned char* h, size_t off, size_t len,
    uint64_t* out) {
	size_t	 i = 0;
	uint64_t v = 0;

	while(i < len && (h[off + i] == ' ' || h[off + i] == '\0')) i++;
	if(i < len && (h[off + i] & 0x80)) {
		/* GNU base-256 extension. */
		v = h[off + i] & 0x7f;
		i++;
		for(; i < len; i++) v = (v << 8) | h[off + i];
		*out = v;
		return 0;
	}
	for(; i < len; i++) {
		unsigned char c = h[off + i];
		if(c < '0' || c > '7') break;
		v = (v << 3) | (uint64_t)(c - '0');
	}
	*out = v;
	return 0;
}

static char* parse_field(const unsigned char* h, size_t off, size_t len) {
	size_t n = 0;
	char*  s;

	while(n < len && h[off + n] != '\0') n++;
	s = malloc(n + 1);
	if(s == NULL) return NULL;
	memcpy(s, h + off, n);
	s[n] = '\0';
	return s;
}

static int tar_checksum_ok(const unsigned char* h) {
	uint64_t want = 0;
	unsigned long sum_u = 0;
	long sum_s = 0;
	size_t i;

	parse_octal(h, 148, 8, &want);
	for(i = 0; i < 512; i++) {
		unsigned char c = (i >= 148 && i < 156) ? ' ' : h[i];
		sum_u += c;
		sum_s += (signed char)c;
	}
	return (uint64_t)sum_u == want || (sum_s >= 0 && (uint64_t)sum_s == want);
}

static int tar_block_zero(const unsigned char* h) {
	size_t i;
	for(i = 0; i < 512; i++)
		if(h[i] != 0) return 0;
	return 1;
}

static void pax_set_value(char** dst, const char* data, size_t len) {
	char* s = malloc(len + 1);
	if(s == NULL) return;
	memcpy(s, data, len);
	s[len] = '\0';
	free(*dst);
	*dst = s;
}

static void parse_pax_records(const unsigned char* data, size_t len,
    char** path, char** linkpath, int* have_size, uint64_t* size_val) {
	size_t pos = 0;

	while(pos < len) {
		size_t rec_start = pos;
		size_t rec_len = 0;
		size_t p;
		size_t eq;
		size_t end;

		while(pos < len && data[pos] >= '0' && data[pos] <= '9') {
			rec_len = rec_len * 10 + (size_t)(data[pos] - '0');
			pos++;
		}
		if(pos >= len || data[pos] != ' ' || rec_len == 0) break;
		pos++;
		if(rec_start + rec_len > len) rec_len = len - rec_start;
		end = rec_start + rec_len;
		if(end <= pos) break;
		if(data[end - 1] == '\n') end--;
		eq = pos;
		while(eq < end && data[eq] != '=') eq++;
		if(eq < end) {
			size_t klen = eq - pos;
			const char* val = (const char*)data + eq + 1;
			size_t vlen = end - (eq + 1);
			if(klen == 4 && memcmp(data + pos, "path", 4) == 0) {
				pax_set_value(path, val, vlen);
			} else if(klen == 8 && memcmp(data + pos, "linkpath", 8) == 0) {
				pax_set_value(linkpath, val, vlen);
			} else if(klen == 4 && memcmp(data + pos, "size", 4) == 0) {
				uint64_t v = 0;
				size_t j;
				for(j = 0; j < vlen && val[j] >= '0' && val[j] <= '9'; j++)
					v = v * 10 + (uint64_t)(val[j] - '0');
				*size_val = v;
				*have_size = 1;
			}
		}
		p = rec_start + rec_len;
		if(p <= pos) p = pos + 1;
		pos = p;
	}
}

static int tar_read_next(struct archive* a, struct archive_entry** out) {
	char*	  pax_path = NULL;
	char*	  pax_link = NULL;
	int	  have_pax_size = 0;
	uint64_t  pax_size = 0;
	int	  rv = ARCHIVE_EOF;

	for(;;) {
		const unsigned char* h;
		uint64_t mode, uid, gid, size, mtime;
		char* name;
		char* prefix;
		char* linkname;
		char* uname;
		char* gname;
		char typeflag;
		size_t data_start;
		size_t data_end;
		size_t next;
		struct archive_entry* e;

		if(a->data_pos + 512 > a->data_len) {
			rv = ARCHIVE_EOF;
			break;
		}
		h = a->data + a->data_pos;
		if(tar_block_zero(h)) {
			rv = ARCHIVE_EOF;
			break;
		}
		if(!tar_checksum_ok(h)) {
			set_error(a, "invalid tar header");
			rv = ARCHIVE_FATAL;
			break;
		}
		parse_octal(h, 100, 8, &mode);
		parse_octal(h, 108, 8, &uid);
		parse_octal(h, 116, 8, &gid);
		parse_octal(h, 124, 12, &size);
		parse_octal(h, 136, 12, &mtime);
		typeflag = (char)h[156];
		name = parse_field(h, 0, 100);
		prefix = parse_field(h, 345, 155);
		linkname = parse_field(h, 157, 100);
		uname = parse_field(h, 265, 32);
		gname = parse_field(h, 297, 32);

		data_start = a->data_pos + 512;
		if(size > (uint64_t)(a->data_len - data_start)) {
			free(name);
			free(prefix);
			free(linkname);
			free(uname);
			free(gname);
			set_error(a, "truncated tar entry");
			rv = ARCHIVE_FATAL;
			break;
		}
		data_end = data_start + (size_t)size;
		next = data_start + (size_t)(((size + 511) / 512) * 512);
		if(next > a->data_len) next = a->data_len;
		a->data_pos = next;

		if(typeflag == 'x' || typeflag == 'g') {
			parse_pax_records(a->data + data_start, (size_t)size,
			    &pax_path, &pax_link, &have_pax_size, &pax_size);
			free(name);
			free(prefix);
			free(linkname);
			free(uname);
			free(gname);
			continue;
		}
		if(typeflag == 'L' || typeflag == 'K') {
			size_t l = (size_t)size;
			char*  s;
			while(l > 0 && a->data[data_start + l - 1] == '\0') l--;
			if(typeflag == 'L') {
				s = malloc(l + 1);
				if(s != NULL) {
					memcpy(s, a->data + data_start, l);
					s[l] = '\0';
					free(pax_path);
					pax_path = s;
				}
			} else {
				s = malloc(l + 1);
				if(s != NULL) {
					memcpy(s, a->data + data_start, l);
					s[l] = '\0';
					free(pax_link);
					pax_link = s;
				}
			}
			free(name);
			free(prefix);
			free(linkname);
			free(uname);
			free(gname);
			continue;
		}

		e = a->entry;
		entry_clear(e);

		if(pax_path != NULL) {
			e->pathname = pax_path;
			pax_path = NULL;
		} else if(prefix != NULL && prefix[0] != '\0') {
			size_t plen = strlen(prefix);
			size_t nlen = strlen(name ? name : "");
			e->pathname = malloc(plen + nlen + 2);
			if(e->pathname != NULL) {
				memcpy(e->pathname, prefix, plen);
				e->pathname[plen] = '/';
				memcpy(e->pathname + plen + 1, name ? name : "", nlen + 1);
			}
		} else {
			e->pathname = dupstr(name ? name : "");
		}

		if(pax_link != NULL) {
			if(typeflag == '1')
				e->hardlink = pax_link;
			else
				e->symlink = pax_link;
			pax_link = NULL;
		} else if(linkname != NULL && linkname[0] != '\0') {
			if(typeflag == '1')
				e->hardlink = dupstr(linkname);
			else if(typeflag == '2')
				e->symlink = dupstr(linkname);
		}

		e->uname = uname;
		uname = NULL;
		e->gname = gname;
		gname = NULL;
		e->uid = (uid_t)uid;
		e->gid = (gid_t)gid;
		e->mtime = (time_t)mtime;
		e->mode = (mode_t)(mode & 07777);
		switch(typeflag) {
		case '0':
		case '\0':
			e->mode |= S_IFREG;
			break;
		case '1':
			e->mode |= S_IFREG;
			break;
		case '2':
			e->mode |= S_IFLNK;
			break;
		case '3':
			e->mode |= S_IFCHR;
			break;
		case '4':
			e->mode |= S_IFBLK;
			break;
		case '5':
			e->mode |= S_IFDIR;
			break;
		case '6':
			e->mode |= S_IFIFO;
			break;
		default:
			e->mode |= S_IFREG;
			break;
		}
		if(have_pax_size) e->size = (int64_t)pax_size;
		else e->size = (int64_t)size;
		a->entry_data_start = data_start;
		a->entry_data_len = (int64_t)size;
		a->entry_data_pos = 0;
		a->entry_has_data = 1;
		*out = e;
		rv = ARCHIVE_OK;

		free(name);
		free(prefix);
		free(linkname);
		break;
	}

	free(pax_path);
	free(pax_link);
	return rv;
}

int archive_read_next_header(struct archive* a, struct archive_entry** out) {
	if(a == NULL || out == NULL) return ARCHIVE_FATAL;
	if(!a->read_started) {
		a->read_started = 1;
		if(a->allow_raw && !a->allow_tar) {
			struct archive_entry* e = a->entry;
			entry_clear(e);
			e->pathname = dupstr("data");
			e->mode = S_IFREG | 0644;
			e->size = (int64_t)a->data_len;
			a->entry_data_start = 0;
			a->entry_data_len = (int64_t)a->data_len;
			a->entry_data_pos = 0;
			a->entry_has_data = 1;
			a->raw_created = 1;
			*out = e;
			return ARCHIVE_OK;
		}
	}
	if(a->allow_raw && !a->allow_tar) {
		if(a->raw_created) return ARCHIVE_EOF;
	}
	if(a->allow_ar && a->data_len >= 8 &&
	    memcmp(a->data, "!<arch>\n", 8) == 0) {
		set_error(a, "ar archives are not supported");
		return ARCHIVE_FATAL;
	}
	if(a->allow_tar) return tar_read_next(a, out);
	set_error(a, "no supported archive format");
	return ARCHIVE_FATAL;
}

ssize_t archive_read_data(struct archive* a, void* buff, size_t len) {
	size_t avail;
	size_t n;

	if(a == NULL || !a->entry_has_data) return 0;
	if(a->entry_data_pos >= a->entry_data_len) return 0;
	avail = (size_t)(a->entry_data_len - a->entry_data_pos);
	n = len < avail ? len : avail;
	if(n != 0)
		memcpy(buff, a->data + a->entry_data_start + (size_t)a->entry_data_pos, n);
	a->entry_data_pos += (int64_t)n;
	return (ssize_t)n;
}

int archive_read_data_block(struct archive* a, const void** buff, size_t* size,
    off_t* offset) {
	size_t avail;

	if(a == NULL || !a->entry_has_data) return ARCHIVE_EOF;
	if(a->entry_data_pos >= a->entry_data_len) return ARCHIVE_EOF;
	avail = (size_t)(a->entry_data_len - a->entry_data_pos);
	*buff = a->data + a->entry_data_start + (size_t)a->entry_data_pos;
	*size = avail;
	*offset = (off_t)a->entry_data_pos;
	a->entry_data_pos += (int64_t)avail;
	return ARCHIVE_OK;
}

int archive_read_data_skip(struct archive* a) {
	if(a != NULL && a->entry_has_data)
		a->entry_data_pos = a->entry_data_len;
	return ARCHIVE_OK;
}

int archive_read_close(struct archive* a) {
	if(a == NULL) return 0;
	if(a->callbacks_open && a->close_cb != NULL) {
		a->close_cb(a, a->client_data);
		a->callbacks_open = 0;
	}
	free(a->data);
	a->data = NULL;
	a->data_len = 0;
	a->data_pos = 0;
	return 0;
}

int archive_read_free(struct archive* a) {
	if(a == NULL) return 0;
	archive_read_close(a);
	archive_entry_free(a->entry);
	free(a);
	return 0;
}

const char* archive_error_string(struct archive* a) {
	if(a == NULL) return "";
	return a->error;
}

/* ------------------------------------------------------------------ */
/* Writing tar archives                                               */

static int out_write(struct archive* a, const void* buf, size_t len) {
	if(a->out == NULL) return -1;
	if(a->write_filter == 1) {
		a->zstrm.next_in = (Bytef*)buf;
		a->zstrm.avail_in = (uInt)len;
		while(a->zstrm.avail_in > 0) {
			int have;
			int r;
			a->zstrm.next_out = a->zbuf;
			a->zstrm.avail_out = sizeof(a->zbuf);
			r = deflate(&a->zstrm, Z_NO_FLUSH);
			if(r != Z_OK && r != Z_BUF_ERROR) {
				set_error(a, "gzip compression error");
				return -1;
			}
			have = (int)(sizeof(a->zbuf) - a->zstrm.avail_out);
			if(have > 0 && fwrite(a->zbuf, 1, (size_t)have, a->out) != (size_t)have) {
				set_error(a, "write error: %s", strerror(errno));
				return -1;
			}
		}
		return 0;
	}
	if(len > 0 && fwrite(buf, 1, len, a->out) != len) {
		set_error(a, "write error: %s", strerror(errno));
		return -1;
	}
	return 0;
}

struct archive* archive_write_new(void) {
	struct archive* a = calloc(1, sizeof(*a));
	if(a != NULL) {
		a->kind = ARCH_KIND_WRITE;
		a->write_format = 1;
	}
	return a;
}

int archive_write_set_format_pax_restricted(struct archive* a) {
	if(a) a->write_format = 1;
	return ARCHIVE_OK;
}

int archive_write_set_format_ar_bsd(struct archive* a) {
	if(a) a->write_format = 2;
	return ARCHIVE_OK;
}

int archive_write_set_options(struct archive* a, const char* opts) {
	(void)a;
	(void)opts;
	return ARCHIVE_OK;
}

int archive_write_add_filter_gzip(struct archive* a) {
	if(a) a->write_filter = 1;
	return ARCHIVE_OK;
}

int archive_write_add_filter_bzip2(struct archive* a) {
	if(a) {
		a->write_filter = 2;
		set_error(a, "bzip2 compression is not supported");
	}
	return ARCHIVE_FATAL;
}

int archive_write_add_filter_xz(struct archive* a) {
	if(a) {
		a->write_filter = 3;
		set_error(a, "xz compression is not supported");
	}
	return ARCHIVE_FATAL;
}

int archive_format(struct archive* a) {
	if(a == NULL) return 0;
	return a->write_format == 2 ? ARCHIVE_FORMAT_AR_BSD :
	    ARCHIVE_FORMAT_TAR_PAX_RESTRICTED;
}

int archive_write_open_filename(struct archive* a, const char* filename) {
	if(a == NULL || filename == NULL) return ARCHIVE_FATAL;
	if(a->write_filter == 2 || a->write_filter == 3) {
		set_error(a, "unsupported compression filter");
		return ARCHIVE_FATAL;
	}
	a->out = fopen(filename, "wb");
	if(a->out == NULL) {
		set_error(a, "cannot open %s: %s", filename, strerror(errno));
		return ARCHIVE_FATAL;
	}
	if(a->write_filter == 1) {
		int r;
		memset(&a->zstrm, 0, sizeof(a->zstrm));
		r = deflateInit2(&a->zstrm, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
		    16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
		if(r != Z_OK) {
			set_error(a, "cannot initialize gzip compressor");
			fclose(a->out);
			a->out = NULL;
			return ARCHIVE_FATAL;
		}
		a->z_init = 1;
	}
	a->write_open = 1;
	return ARCHIVE_OK;
}

static void put_octal(char* field, size_t len, unsigned long long value) {
	size_t i;
	if(len == 0) return;
	field[len - 1] = '\0';
	for(i = len - 1; i > 0; i--) {
		field[i - 1] = (char)('0' + (value & 7));
		value >>= 3;
	}
}

static int write_tar_block(struct archive* a, const char* name, mode_t mode,
    uid_t uid, gid_t gid, int64_t size, time_t mtime, char typeflag,
    const char* linkname, const char* uname, const char* gname) {
	unsigned char h[512];
	unsigned long sum = 0;
	size_t	      i;
	size_t	      n;

	memset(h, 0, sizeof(h));
	if(name != NULL) {
		n = strlen(name);
		if(n > 100) n = 100;
		memcpy(h, name, n);
	}
	put_octal((char*)h + 100, 8, (unsigned long long)(mode & 07777));
	put_octal((char*)h + 108, 8, (unsigned long long)uid);
	put_octal((char*)h + 116, 8, (unsigned long long)gid);
	put_octal((char*)h + 124, 12, (unsigned long long)(size < 0 ? 0 : size));
	put_octal((char*)h + 136, 12, (unsigned long long)mtime);
	memset(h + 148, ' ', 8);
	h[156] = (unsigned char)typeflag;
	if(linkname != NULL) {
		n = strlen(linkname);
		if(n > 100) n = 100;
		memcpy(h + 157, linkname, n);
	}
	memcpy(h + 257, "ustar", 5);
	h[262] = '\0';
	memcpy(h + 263, "00", 2);
	if(uname != NULL) {
		n = strlen(uname);
		if(n > 31) n = 31;
		memcpy(h + 265, uname, n);
	}
	if(gname != NULL) {
		n = strlen(gname);
		if(n > 31) n = 31;
		memcpy(h + 297, gname, n);
	}
	for(i = 0; i < 512; i++) sum += h[i];
	{
		char csum[8];
		snprintf(csum, sizeof(csum), "%06lo", sum);
		memcpy(h + 148, csum, 6);
		h[154] = '\0';
		h[155] = ' ';
	}
	return out_write(a, h, 512);
}

static int pax_add(char** buf, size_t* len, size_t* cap, const char* key,
    const char* val) {
	size_t klen = strlen(key);
	size_t vlen = strlen(val);
	size_t base = klen + vlen + 3;
	size_t total = base + 1;
	char   num[32];
	size_t digits;
	char*  nb;
	size_t n;

	for(;;) {
		digits = (size_t)snprintf(num, sizeof(num), "%lu",
		    (unsigned long)total);
		if(base + digits == total) break;
		total = base + digits;
	}
	n = total;
	if(*len + n + 1 > *cap) {
		size_t ncap = *cap ? *cap : 256;
		while(ncap < *len + n + 1) ncap *= 2;
		nb = realloc(*buf, ncap);
		if(nb == NULL) return -1;
		*buf = nb;
		*cap = ncap;
	}
	snprintf(*buf + *len, *cap - *len, "%lu %s=%s\n",
	    (unsigned long)total, key, val);
	*len += n;
	return 0;
}

static int finish_write_entry(struct archive* a) {
	unsigned char zero[512];

	if(a == NULL || !a->write_active) return 0;
	memset(zero, 0, sizeof(zero));
	while(a->write_written < a->write_size) {
		int64_t left = a->write_size - a->write_written;
		size_t	n = left > (int64_t)sizeof(zero) ? sizeof(zero) : (size_t)left;
		if(out_write(a, zero, n) != 0) return -1;
		a->write_written += (int64_t)n;
	}
	{
		size_t pad = (size_t)(a->write_size % 512);
		if(pad != 0) {
			pad = 512 - pad;
			if(out_write(a, zero, pad) != 0) return -1;
		}
	}
	a->write_active = 0;
	a->write_size = 0;
	a->write_written = 0;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Disk extraction                                                    */

static int mkdir_parents(const char* path) {
	char*  tmp;
	char*  p;
	int    rv = 0;

	tmp = dupstr(path);
	if(tmp == NULL) return -1;
	p = tmp;
	if(*p == '/') p++;
	for(; *p != '\0'; p++) {
		if(*p == '/') {
			*p = '\0';
			if(tmp[0] != '\0') {
				if(mkdir(tmp, 0755) != 0 && errno != EEXIST) {
					rv = -1;
					*p = '/';
					break;
				}
			}
			*p = '/';
		}
	}
	free(tmp);
	return rv;
}

static int finish_disk_entry(struct archive* a) {
	struct archive_entry* e = a->disk_entry;

	if(e == NULL) return 0;
	if(a->disk_fd >= 0) {
		close(a->disk_fd);
		a->disk_fd = -1;
	}
	if(a->disk_path != NULL) {
		mode_t type = e->mode & S_IFMT;
		if(type != S_IFLNK) {
			if(a->disk_flags & ARCHIVE_EXTRACT_PERM)
				chmod(a->disk_path, e->mode & 07777);
			else
				chmod(a->disk_path, e->mode & 07777);
			if(a->disk_flags & ARCHIVE_EXTRACT_OWNER) {
				(void)chown(a->disk_path, e->uid, e->gid);
			}
			if(a->disk_flags & ARCHIVE_EXTRACT_TIME) {
				struct timeval tv[2];
				tv[0].tv_sec = e->mtime;
				tv[0].tv_usec = e->mtime_nsec / 1000;
				tv[1] = tv[0];
				(void)utimes(a->disk_path, tv);
			}
		}
	}
	free(a->disk_path);
	a->disk_path = NULL;
	archive_entry_free(a->disk_entry);
	a->disk_entry = NULL;
	a->disk_type = 0;
	return 0;
}

struct archive* archive_write_disk_new(void) {
	struct archive* a = calloc(1, sizeof(*a));
	if(a != NULL) {
		a->kind = ARCH_KIND_DISK;
		a->disk_fd = -1;
	}
	return a;
}

int archive_write_disk_set_options(struct archive* a, int flags) {
	if(a) a->disk_flags = flags;
	return ARCHIVE_OK;
}

int archive_write_disk_set_standard_lookup(struct archive* a) {
	(void)a;
	return ARCHIVE_OK;
}

static int disk_write_header(struct archive* a, struct archive_entry* e) {
	const char* path;
	mode_t	    type;

	finish_disk_entry(a);
	if(e == NULL || e->pathname == NULL) {
		set_error(a, "invalid archive entry");
		return ARCHIVE_FATAL;
	}
	path = e->pathname;
	a->disk_entry = archive_entry_clone(e);
	a->disk_path = dupstr(path);
	if(a->disk_entry == NULL || a->disk_path == NULL) {
		set_error(a, "out of memory");
		return ARCHIVE_FATAL;
	}
	type = e->mode & S_IFMT;
	if(type == 0) type = S_IFREG;
	if(type != S_IFDIR) {
		if(mkdir_parents(path) != 0) {
			set_error(a, "cannot create parent directory for %s", path);
			return ARCHIVE_FATAL;
		}
	}
	if(e->hardlink != NULL) {
		unlink(path);
		if(link(e->hardlink, path) != 0) {
			set_error(a, "cannot create hardlink %s: %s", path,
			    strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 4;
		return ARCHIVE_OK;
	}
	switch(type) {
	case S_IFREG:
		unlink(path);
		a->disk_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
		if(a->disk_fd < 0) {
			set_error(a, "cannot create %s: %s", path, strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 1;
		break;
	case S_IFDIR:
		if(mkdir_parents(path) != 0) {
			set_error(a, "cannot create parent directory for %s", path);
			return ARCHIVE_FATAL;
		}
		if(mkdir(path, 0755) != 0 && errno != EEXIST) {
			set_error(a, "cannot create directory %s: %s", path,
			    strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 2;
		break;
	case S_IFLNK:
		unlink(path);
		if(e->symlink == NULL || symlink(e->symlink, path) != 0) {
			set_error(a, "cannot create symlink %s: %s", path,
			    strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 3;
		break;
	case S_IFIFO:
		unlink(path);
		if(mkfifo(path, e->mode & 07777) != 0) {
			set_error(a, "cannot create fifo %s: %s", path,
			    strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 5;
		break;
	case S_IFCHR:
	case S_IFBLK:
		unlink(path);
		if(mknod(path, e->mode, e->rdev) != 0) {
			set_error(a, "cannot create device %s: %s", path,
			    strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 6;
		break;
	default:
		unlink(path);
		a->disk_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
		if(a->disk_fd < 0) {
			set_error(a, "cannot create %s: %s", path, strerror(errno));
			return ARCHIVE_FATAL;
		}
		a->disk_type = 1;
		break;
	}
	return ARCHIVE_OK;
}

int archive_write_data_block(struct archive* a, const void* buff, size_t size,
    off_t offset) {
	const unsigned char* p = buff;
	size_t		     done = 0;

	if(a == NULL) return ARCHIVE_FATAL;
	if(a->disk_fd < 0) return ARCHIVE_OK;
	if(lseek(a->disk_fd, offset, SEEK_SET) < 0) {
		set_error(a, "lseek failed: %s", strerror(errno));
		return ARCHIVE_FATAL;
	}
	while(done < size) {
		ssize_t n = write(a->disk_fd, p + done, size - done);
		if(n < 0) {
			if(errno == EINTR) continue;
			set_error(a, "write failed: %s", strerror(errno));
			return ARCHIVE_FATAL;
		}
		done += (size_t)n;
	}
	return ARCHIVE_OK;
}

/* ------------------------------------------------------------------ */
/* Common write entry                                                 */

int archive_write_header(struct archive* a, struct archive_entry* e) {
	const char* path;
	const char* link;
	char		typeflag;
	int64_t		size;
	char*		pax = NULL;
	size_t		pax_len = 0, pax_cap = 0;
	mode_t		mode;

	if(a == NULL || e == NULL) return ARCHIVE_FATAL;
	if(a->kind == ARCH_KIND_DISK) return disk_write_header(a, e);
	if(a->write_format == 2) {
		set_error(a, "ar archive writing is not supported");
		return ARCHIVE_FATAL;
	}
	if(finish_write_entry(a) != 0) return ARCHIVE_FATAL;
	if(e->pathname == NULL) {
		set_error(a, "entry has no pathname");
		return ARCHIVE_FATAL;
	}
	path = e->pathname;
	mode = e->mode;
	if(e->hardlink != NULL) {
		link = e->hardlink;
		typeflag = '1';
	} else if(e->symlink != NULL || (mode & S_IFMT) == S_IFLNK) {
		link = e->symlink;
		typeflag = '2';
	} else if((mode & S_IFMT) == S_IFDIR) {
		link = NULL;
		typeflag = '5';
	} else if((mode & S_IFMT) == S_IFIFO) {
		link = NULL;
		typeflag = '6';
	} else if((mode & S_IFMT) == S_IFCHR) {
		link = NULL;
		typeflag = '3';
	} else if((mode & S_IFMT) == S_IFBLK) {
		link = NULL;
		typeflag = '4';
	} else {
		link = NULL;
		typeflag = '0';
	}
	size = (typeflag == '0') ? e->size : 0;
	if(size < 0) size = 0;

	if(strlen(path) > 100 || (link != NULL && strlen(link) > 100)) {
		if(strlen(path) > 100 && pax_add(&pax, &pax_len, &pax_cap,
		    "path", path) != 0) {
			set_error(a, "out of memory");
			return ARCHIVE_FATAL;
		}
		if(link != NULL && strlen(link) > 100 &&
		    pax_add(&pax, &pax_len, &pax_cap, "linkpath", link) != 0) {
			free(pax);
			set_error(a, "out of memory");
			return ARCHIVE_FATAL;
		}
		if(pax_len > 0) {
			unsigned char pad[512];
			size_t	      padlen;
			if(write_tar_block(a, "PaxHeaders.X", 0644, 0, 0,
			    (int64_t)pax_len, e->mtime, 'x', NULL, NULL, NULL) != 0 ||
			    out_write(a, pax, pax_len) != 0) {
				free(pax);
				return ARCHIVE_FATAL;
			}
			padlen = (512 - (pax_len % 512)) % 512;
			if(padlen != 0) {
				memset(pad, 0, sizeof(pad));
				if(out_write(a, pad, padlen) != 0) {
					free(pax);
					return ARCHIVE_FATAL;
				}
			}
		}
		free(pax);
	}

	if(write_tar_block(a, path, mode, e->uid, e->gid, size, e->mtime,
	    typeflag, link, e->uname, e->gname) != 0)
		return ARCHIVE_FATAL;
	a->write_active = 1;
	a->write_size = size;
	a->write_written = 0;
	return ARCHIVE_OK;
}

ssize_t archive_write_data(struct archive* a, const void* buff, size_t len) {
	size_t n;

	if(a == NULL) return -1;
	if(a->kind == ARCH_KIND_DISK) {
		return archive_write_data_block(a, buff, len, 0) == ARCHIVE_OK ?
		    (ssize_t)len : -1;
	}
	if(!a->write_active || a->write_size == 0) return 0;
	if(a->write_written >= a->write_size) return 0;
	n = len;
	if((int64_t)n > a->write_size - a->write_written)
		n = (size_t)(a->write_size - a->write_written);
	if(out_write(a, buff, n) != 0) return -1;
	a->write_written += (int64_t)n;
	return (ssize_t)n;
}

int archive_write_finish_entry(struct archive* a) {
	if(a == NULL) return ARCHIVE_FATAL;
	if(a->kind == ARCH_KIND_DISK) return finish_disk_entry(a);
	if(finish_write_entry(a) != 0) return ARCHIVE_FATAL;
	return ARCHIVE_OK;
}

int archive_write_free(struct archive* a) {
	if(a == NULL) return 0;
	if(a->kind == ARCH_KIND_DISK) {
		finish_disk_entry(a);
		free(a);
		return 0;
	}
	if(a->kind == ARCH_KIND_WRITE) {
		unsigned char zero[1024];
		finish_write_entry(a);
		memset(zero, 0, sizeof(zero));
		if(a->out != NULL) {
			out_write(a, zero, sizeof(zero));
			if(a->z_init) {
				int r;
				for(;;) {
					int have;
					a->zstrm.next_in = NULL;
					a->zstrm.avail_in = 0;
					a->zstrm.next_out = a->zbuf;
					a->zstrm.avail_out = sizeof(a->zbuf);
					r = deflate(&a->zstrm, Z_FINISH);
					have = (int)(sizeof(a->zbuf) - a->zstrm.avail_out);
					if(have > 0)
						fwrite(a->zbuf, 1, (size_t)have, a->out);
					if(r == Z_STREAM_END) break;
					if(r != Z_OK && r != Z_BUF_ERROR) break;
				}
				deflateEnd(&a->zstrm);
				a->z_init = 0;
			}
			fclose(a->out);
			a->out = NULL;
		}
		free(a);
		return 0;
	}
	archive_entry_free(a->entry);
	free(a);
	return 0;
}
