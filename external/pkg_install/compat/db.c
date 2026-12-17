#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <db.h>

struct db_entry {
	char*		   key;
	char*		   val;
	struct db_entry* next;
};

struct db_impl {
	DB		 db;
	char*		 path;
	int		 writable;
	struct db_entry* head;
	struct db_entry* tail;
	struct db_entry* iter_next;
};

static char* dupstr(const char* s) {
	size_t len;
	char*  p;

	if(s == NULL) s = "";
	len = strlen(s) + 1;
	p   = malloc(len);
	if(p != NULL) memcpy(p, s, len);
	return p;
}

static void free_entries(struct db_impl* d) {
	struct db_entry* e = d->head;
	struct db_entry* n;

	while(e != NULL) {
		n = e->next;
		free(e->key);
		free(e->val);
		free(e);
		e = n;
	}
	d->head = d->tail = d->iter_next = NULL;
}

static int load_db(struct db_impl* d) {
	struct stat sb;
	char*		buf;
	ssize_t		got;
	size_t		off = 0;
	int		fd;

	fd = open(d->path, O_RDONLY);
	if(fd < 0) return (errno == ENOENT) ? 0 : -1;
	if(fstat(fd, &sb) != 0 || sb.st_size < 0) {
		close(fd);
		return -1;
	}
	if(sb.st_size == 0) {
		close(fd);
		return 0;
	}
	buf = malloc((size_t)sb.st_size);
	if(buf == NULL) {
		close(fd);
		return -1;
	}
	got = 0;
	while(got < (ssize_t)sb.st_size) {
		ssize_t n = read(fd, buf + got, (size_t)(sb.st_size - got));
		if(n < 0) {
			if(errno == EINTR) continue;
			free(buf);
			close(fd);
			return -1;
		}
		if(n == 0) break;
		got += n;
	}
	close(fd);

	while(off < (size_t)got) {
		char*	 key;
		char*	 val;
		size_t	 klen = 0;
		size_t	 vlen = 0;
		size_t	 pos;
		struct db_entry* e;

		key = buf + off;
		pos = off;
		while(pos < (size_t)got && buf[pos] != '\0') pos++;
		if(pos >= (size_t)got) break;
		klen = pos - off + 1;
		pos++;
		if(pos >= (size_t)got) break;
		val = buf + pos;
		while(pos < (size_t)got && buf[pos] != '\0') pos++;
		if(pos >= (size_t)got) break;
		vlen = pos - (size_t)(val - buf) + 1;
		off  = pos + 1;

		e = malloc(sizeof(*e));
		if(e == NULL) continue;
		e->key = malloc(klen);
		e->val = malloc(vlen);
		if(e->key == NULL || e->val == NULL) {
			free(e->key);
			free(e->val);
			free(e);
			continue;
		}
		memcpy(e->key, key, klen);
		memcpy(e->val, val, vlen);
		e->next = NULL;
		if(d->tail == NULL)
			d->head = e;
		else
			d->tail->next = e;
		d->tail = e;
	}
	free(buf);
	return 0;
}

static int save_db(struct db_impl* d) {
	struct db_entry* e;
	int		 fd;

	if(!d->writable) return 0;
	fd = open(d->path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if(fd < 0) return -1;
	for(e = d->head; e != NULL; e = e->next) {
		size_t klen = strlen(e->key) + 1;
		size_t vlen = strlen(e->val) + 1;
		size_t off  = 0;
		while(off < klen) {
			ssize_t n = write(fd, e->key + off, klen - off);
			if(n < 0) {
				if(errno == EINTR) continue;
				close(fd);
				return -1;
			}
			off += (size_t)n;
		}
		off = 0;
		while(off < vlen) {
			ssize_t n = write(fd, e->val + off, vlen - off);
			if(n < 0) {
				if(errno == EINTR) continue;
				close(fd);
				return -1;
			}
			off += (size_t)n;
		}
	}
	close(fd);
	return 0;
}

static int db_close(DB* db) {
	struct db_impl* d = (struct db_impl*)db;
	int		rv;

	rv = save_db(d);
	free_entries(d);
	free(d->path);
	free(d);
	return rv;
}

static int db_put(DB* db, DBT* key, DBT* val, unsigned int flags) {
	struct db_impl*  d = (struct db_impl*)db;
	struct db_entry* e;

	for(e = d->head; e != NULL; e = e->next) {
		if(strcmp(e->key, (const char*)key->data) == 0) {
			char* nv;
			if(flags & R_NOOVERWRITE) return 1;
			nv = dupstr((const char*)val->data);
			if(nv == NULL) return -1;
			free(e->val);
			e->val = nv;
			return 0;
		}
	}
	e = malloc(sizeof(*e));
	if(e == NULL) return -1;
	e->key = dupstr((const char*)key->data);
	e->val = dupstr((const char*)val->data);
	e->next = NULL;
	if(e->key == NULL || e->val == NULL) {
		free(e->key);
		free(e->val);
		free(e);
		return -1;
	}
	if(d->tail == NULL)
		d->head = e;
	else
		d->tail->next = e;
	d->tail = e;
	return 0;
}

static int db_get(DB* db, DBT* key, DBT* val, unsigned int flags) {
	struct db_impl*	 d = (struct db_impl*)db;
	struct db_entry* e;

	(void)flags;
	for(e = d->head; e != NULL; e = e->next) {
		if(strcmp(e->key, (const char*)key->data) == 0) {
			val->data = dupstr(e->val);
			val->size = strlen(e->val) + 1;
			return val->data == NULL ? -1 : 0;
		}
	}
	val->data = NULL;
	val->size = 0;
	return 1;
}

static int db_seq(DB* db, DBT* key, DBT* val, unsigned int flags) {
	struct db_impl*	 d = (struct db_impl*)db;
	struct db_entry* e;

	if(flags == R_FIRST)
		e = d->head;
	else if(flags == R_NEXT)
		e = d->iter_next;
	else
		return 1;
	if(e == NULL) {
		d->iter_next = NULL;
		return 1;
	}
	d->iter_next = e->next;
	key->data = e->key;
	key->size = strlen(e->key) + 1;
	val->data = e->val;
	val->size = strlen(e->val) + 1;
	return 0;
}

static int db_del(DB* db, DBT* key, unsigned int flags) {
	struct db_impl*	 d = (struct db_impl*)db;
	struct db_entry* e;
	struct db_entry* prev = NULL;

	(void)flags;
	for(e = d->head; e != NULL; prev = e, e = e->next) {
		if(strcmp(e->key, (const char*)key->data) == 0) {
			if(prev == NULL)
				d->head = e->next;
			else
				prev->next = e->next;
			if(d->tail == e) d->tail = prev;
			free(e->key);
			free(e->val);
			free(e);
			return 0;
		}
	}
	return 1;
}

DB* dbopen(const char* file, int flags, int mode, int type, const void* info) {
	struct db_impl* d;

	(void)type;
	(void)info;
	(void)mode;
	if(file == NULL) return NULL;
	d = calloc(1, sizeof(*d));
	if(d == NULL) return NULL;
	d->db.close = db_close;
	d->db.put   = db_put;
	d->db.get   = db_get;
	d->db.seq   = db_seq;
	d->db.del   = db_del;
	d->path	    = dupstr(file);
	if(d->path == NULL) {
		free(d);
		return NULL;
	}
	d->writable = (flags & O_ACCMODE) != O_RDONLY;
	if(load_db(d) != 0) {
		if(!(flags & O_CREAT)) {
			free(d->path);
			free(d);
			return NULL;
		}
	}
	return &d->db;
}
