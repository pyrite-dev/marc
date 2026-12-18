#include <stdlib.h>

size_t shquote(const char* arg, char* buf, size_t bufsize) {
	size_t rv  = 0;
	size_t pos = 0;

#define SHQ_PUT(ch) \
	do { \
		if(buf != NULL && bufsize != 0) { \
			if(pos + 1 < bufsize) buf[pos++] = (ch); \
			else \
				buf[bufsize - 1] = '\0'; \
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
		else
			buf[bufsize - 1] = '\0';
	}
#undef SHQ_PUT
	return rv;
}
