#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>

#define TC_MAX_EXPAND 16

static char* cap_entry;

int cgetset(const char* ent) {
	char* copy = NULL;

	if(ent != NULL) {
		copy = malloc(strlen(ent) + 1);
		if(copy == NULL) return -1;

		strcpy(copy, ent);
	}

	if(cap_entry != NULL) free(cap_entry);

	cap_entry = copy;

	return 0;
}

static int cap_match(const char* record, const char* name) {
	const char* p = record;
	size_t	    n = strlen(name);

	for(;;) {
		const char* sep = p;

		while(*sep != '|' && *sep != ':' && *sep != '\0') sep++;

		if((size_t)(sep - p) == n && strncmp(p, name, n) == 0) return 1;

		if(*sep != '|') return 0;

		p = sep + 1;
	}
}

char* cgetcap(char* record, const char* cap, char type) {
	char*  bp;
	size_t n;

	if(record == NULL) return NULL;

	n  = strlen(cap);
	bp = record;

	for(;;) {
		bp = strchr(bp, ':');
		if(bp == NULL) return NULL;

		bp++;

		if(strncmp(bp, cap, n) != 0) continue;

		if(bp[n] == '@') return NULL;

		if(bp[n] == type) return bp + n + 1;

		if(bp[n] == '\0' && type == ':') return bp + n;
	}
}

int cgetnum(char* record, const char* cap, long* num) {
	char* p;
	long  v	     = 0;
	int   neg    = 0;
	int   base   = 10;
	int   digits = 0;

	p = cgetcap(record, cap, '#');
	if(p == NULL) return -1;

	if(*p == '-') {
		neg = 1;
		p++;
	}

	if(p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
		base = 16;
		p += 2;
	} else if(p[0] == '0' && p[1] >= '0' && p[1] <= '7') {
		base = 8;
		p++;
	}

	for(;; p++) {
		int d;

		if(*p >= '0' && *p <= '9')
			d = *p - '0';
		else if(base == 16 && *p >= 'a' && *p <= 'f')
			d = *p - 'a' + 10;
		else if(base == 16 && *p >= 'A' && *p <= 'F')
			d = *p - 'A' + 10;
		else
			break;

		if(d >= base) break;

		v = v * base + d;
		digits++;
	}

	if(digits == 0) return -1;

	*num = neg ? -v : v;

	return 0;
}

int cgetstr(char* record, const char* cap, char** str) {
	char* p;
	char* out;
	char* q;

	p = cgetcap(record, cap, '=');

	if(p == NULL) {
		/* present, but not as a string: -2; absent: -1 */
		if(cgetcap(record, cap, '#') != NULL || cgetcap(record, cap, ':') != NULL) return -2;

		return -1;
	}

	out = malloc(strlen(p) + 1);
	if(out == NULL) return -1;

	q = out;

	while(*p != '\0' && *p != ':') {
		if(*p == '\\') {
			p++;

			if(*p == '\0') break;

			switch(*p) {
			case 'n':
				*q++ = '\n';
				break;
			case 'r':
				*q++ = '\r';
				break;
			case 't':
				*q++ = '\t';
				break;
			case 'b':
				*q++ = '\b';
				break;
			case 'f':
				*q++ = '\f';
				break;
			case 's':
				*q++ = ' ';
				break;
			case 'E':
				*q++ = '\033';
				break;
			case '\\':
				*q++ = '\\';
				break;
			case '^':
				*q++ = '^';
				break;
			case ':':
				*q++ = ':';
				break;
			case '0':
			case '1':
			case '2':
			case '3':
			case '4':
			case '5':
			case '6':
			case '7':
			{
				int v = *p - '0';
				int k;

				for(k = 0; k < 2 && p[1] >= '0' && p[1] <= '7'; k++) {
					v = v * 8 + (p[1] - '0');
					p++;
				}

				*q++ = (char)v;
				break;
			}
			default:
				*q++ = *p;
				break;
			}

			p++;
		} else if(*p == '^' && p[1] != '\0' && p[1] != ':') {
			p++;

			*q++ = *p == '?' ? '\177' : (char)(*p & 0x1f);

			p++;
		} else {
			*q++ = *p++;
		}
	}

	*q = '\0';

	*str = out;

	return (int)(q - out);
}

struct dbtext {
	char*  data;
	size_t len;
	size_t pos;
};

static int dbtext_load(FILE* fp, struct dbtext* t) {
	struct stat st;

	t->data = NULL;
	t->len	= 0;
	t->pos	= 0;

	if(fstat(fileno(fp), &st) == 0 && st.st_size > 0) {
		size_t size = (size_t)st.st_size;

		t->data = malloc(size + 1);
		if(t->data == NULL) return -1;

		while(t->len < size) {
			size_t want = size - t->len;
			size_t got;

			if(want > 65536) want = 65536;

			got = fread(t->data + t->len, 1, want, fp);
			if(got == 0) break;

			t->len += got;
		}
	} else {
		size_t cap = 0;

		for(;;) {
			size_t want;
			size_t got;

			if(t->len == cap) {
				size_t ncap = cap == 0 ? 65536 : cap * 2;
				char*  nd   = malloc(ncap + 1);

				if(nd == NULL) {
					free(t->data);
					t->data = NULL;
					return -1;
				}

				if(t->data != NULL) {
					memcpy(nd, t->data, t->len);
					free(t->data);
				}

				t->data = nd;
				cap	= ncap;
			}

			want = cap - t->len;
			if(want > 65536) want = 65536;

			got = fread(t->data + t->len, 1, want, fp);
			if(got == 0) break;

			t->len += got;
		}
	}

	t->data[t->len] = '\0';

	return 0;
}

static char* dbtext_line(struct dbtext* t) {
	size_t start;
	size_t n;
	char*  line;

	if(t->pos >= t->len) return NULL;

	start = t->pos;

	while(t->pos < t->len && t->data[t->pos] != '\n') t->pos++;
	if(t->pos < t->len) t->pos++; /* the newline itself */

	n = t->pos - start;

	line = malloc(n + 1);
	if(line == NULL) return NULL;

	memcpy(line, t->data + start, n);
	line[n] = '\0';

	return line;
}

static char* getrec(struct dbtext* t) {
	char*  line;
	char*  rec    = NULL;
	size_t reclen = 0;
	size_t reccap = 0;

	for(;;) {
		line = dbtext_line(t);
		if(line == NULL) return NULL;

		if(line[0] != '#' && line[0] != '\n' && line[0] != ' ' && line[0] != '\t') break;

		free(line);
	}

	for(;;) {
		size_t n    = strlen(line);
		int    cont = n >= 2 && line[n - 2] == '\\';
		size_t add  = cont ? n - 2 : (n > 0 && line[n - 1] == '\n' ? n - 1 : n);

		if(reclen + add + 1 > reccap) {
			size_t ncap = (reclen + add + 1) * 2;
			char*  nrec = malloc(ncap);

			if(nrec == NULL) {
				free(line);
				free(rec);
				return NULL;
			}

			if(rec != NULL) {
				memcpy(nrec, rec, reclen);
				free(rec);
			}

			rec    = nrec;
			reccap = ncap;
		}

		memcpy(rec + reclen, line, add);
		reclen += add;
		rec[reclen] = '\0';

		free(line);

		if(!cont) break;

		line = dbtext_line(t);
		if(line == NULL) break;
	}

	return rec;
}

static int getraw(char** buf, char** db_array, const char* name) {
	char** db;

	*buf = NULL;

	if(cap_entry != NULL && cap_match(cap_entry, name)) {
		*buf = malloc(strlen(cap_entry) + 1);
		if(*buf == NULL) return -2;

		strcpy(*buf, cap_entry);

		return 0;
	}

	for(db = db_array; *db != NULL; db++) {
		FILE*	      fp;
		struct dbtext text;
		char*	      rec;

		fp = fopen(*db, "r");
		if(fp == NULL) continue;

		if(dbtext_load(fp, &text) != 0) {
			free(text.data);
			fclose(fp);
			return -2;
		}

		fclose(fp);

		while((rec = getrec(&text)) != NULL) {
			if(cap_match(rec, name)) {
				free(text.data);

				*buf = rec;

				return 0;
			}

			free(rec);
		}

		free(text.data);
	}

	return -1;
}

static int expand_tc(char** precord, char** db_array) {
	int expansions = 0;

	for(;;) {
		char*  record = *precord;
		char*  value;
		char*  vend;
		char*  tcname;
		char*  inc = NULL;
		char*  icaps;
		char*  merged;
		char*  fstart;
		size_t baselen;
		size_t inclen;
		int    r;

		value = cgetcap(record, "tc", '=');
		if(value == NULL) return 0;

		if(++expansions > TC_MAX_EXPAND) return -3;

		vend = value;
		while(*vend != ':' && *vend != '\0') vend++;

		tcname = malloc((size_t)(vend - value) + 1);
		if(tcname == NULL) return -2;

		memcpy(tcname, value, (size_t)(vend - value));
		tcname[vend - value] = '\0';

		r = getraw(&inc, db_array, tcname);

		free(tcname);

		if(r != 0) return r;

		fstart	= value - 4;
		baselen = strlen(record) - (size_t)(vend - fstart);

		icaps  = strchr(inc, ':');
		inclen = icaps == NULL ? 0 : strlen(icaps);

		merged = malloc(baselen + inclen + 1);
		if(merged == NULL) {
			free(inc);
			return -2;
		}

		memcpy(merged, record, (size_t)(fstart - record));
		memcpy(merged + (fstart - record), vend, strlen(vend) + 1);
		if(inclen > 0) memcpy(merged + baselen, icaps, inclen + 1);

		free(inc);
		free(record);

		*precord = merged;
	}
}

int cgetent(char** buf, char** db_array, const char* name) {
	int r;

	r = getraw(buf, db_array, name);
	if(r != 0) return r;

	r = expand_tc(buf, db_array);
	if(r != 0) {
		free(*buf);
		*buf = NULL;

		return r;
	}

	return 0;
}
