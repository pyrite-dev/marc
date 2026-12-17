#include <sys/types.h>
#include <string.h>
#include <stdlib.h>
#include <pwd.h>
#include <grp.h>

extern char* __progname;

size_t strlcpy(char* dst, const char* src, size_t siz) {
	char*	 d = dst;
	const char* s = src;
	size_t	 n = siz;

	if(n != 0 && --n != 0) {
		do {
			if((*d++ = *s++) == 0) break;
		} while(--n != 0);
	}

	if(n == 0) {
		if(siz != 0) *d = '\0';
		while(*s++)
			;
	}

	return (size_t)(s - src - 1);
}

size_t strlcat(char* dst, const char* src, size_t siz) {
	char*	 d = dst;
	const char* s = src;
	size_t	 n = siz;
	size_t	 dlen;

	while(n-- != 0 && *d != '\0') d++;
	dlen = (size_t)(d - dst);
	n    = siz - dlen;

	if(n == 0) return dlen + strlen(s);

	while(*s != '\0') {
		if(n != 1) {
			*d++ = *s;
			n--;
		}
		s++;
	}
	*d = '\0';

	return dlen + (size_t)(s - src);
}

const char* getprogname(void) {
	return __progname ? __progname : "";
}

void setprogname(const char* progname) {
	const char* p;

	if(progname == NULL) return;
	p = strrchr(progname, '/');
	__progname = (char*)(p ? p + 1 : progname);
}

size_t shquote(const char* arg, char* buf, size_t bufsize) {
	size_t rv = 0;
	size_t pos = 0;

#define SHQ_PUT(ch) do { \
	if(buf != NULL && bufsize != 0) { \
		if(pos + 1 < bufsize) buf[pos++] = (ch); \
		else buf[bufsize - 1] = '\0'; \
	} \
	rv++; \
} while(0)

	SHQ_PUT('\'');
	while(*arg != '\0') {
		if(*arg == '\'') {
			SHQ_PUT('\'');
			SHQ_PUT('\\');
			SHQ_PUT('\'');
			SHQ_PUT('\'');
		} else {
			SHQ_PUT(*arg);
		}
		arg++;
	}
	SHQ_PUT('\'');
	if(buf != NULL && bufsize != 0) {
		if(pos < bufsize) buf[pos] = '\0';
		else buf[bufsize - 1] = '\0';
	}
#undef SHQ_PUT
	return rv;
}

int uid_from_user(const char* name, uid_t* uid) {
	struct passwd* pw = getpwnam(name);
	if(pw == NULL) return -1;
	*uid = pw->pw_uid;
	return 0;
}

int gid_from_group(const char* name, gid_t* gid) {
	struct group* gr = getgrnam(name);
	if(gr == NULL) return -1;
	*gid = gr->gr_gid;
	return 0;
}
