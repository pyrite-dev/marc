#include <wchar.h>
#include <rune.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static mbstate_t default_state;

static int mb_max(void) {
	int m = MB_CUR_MAX;
	if(m < 1) m = 1;
	if(m > 8) m = 8;
	return m;
}

int mbsinit(const mbstate_t* ps) {
	return ps == NULL || ps->count == 0;
}

size_t mbrtowc(wchar_t* pwc, const char* s, size_t n, mbstate_t* ps) {
	mbstate_t*  st = ps ? ps : &default_state;
	const char* end;
	rune_t	    r;
	size_t	    used = 0;
	wchar_t	    dummy;

	if(s == NULL) {
		st->count = 0;
		return 0;
	}
	if(pwc == NULL) pwc = &dummy;
	if(n == 0) return (size_t)-2;

	for(;;) {
		if(st->count == 0) {
			if(n == 0) return (size_t)-2;
			st->bytes[st->count++] = (unsigned char)*s++;
			n--;
			used++;
		}

		r = sgetrune((const char*)st->bytes, st->count, &end);
		if(r != _INVALID_RUNE) {
			st->count = 0;
			*pwc	  = (wchar_t)r;
			if(r == 0) return 0;
			return used;
		}

		if(end != (const char*)st->bytes) {
			st->count = 0;
			errno	  = EILSEQ;
			return (size_t)-1;
		}

		if(st->count >= (size_t)mb_max()) {
			st->count = 0;
			errno	  = EILSEQ;
			return (size_t)-1;
		}

		if(n == 0) return (size_t)-2;

		st->bytes[st->count++] = (unsigned char)*s++;
		n--;
		used++;
	}
}

size_t wcrtomb(char* s, wchar_t wc, mbstate_t* ps) {
	char* e;
	int   len;

	if(ps) ps->count = 0;
	if(s == NULL) return 1;
	if((unsigned int)wc > 0x10ffffU) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	if(MB_CUR_MAX == 1 && (unsigned int)wc > 0xffU) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	if(wc == 0) {
		*s = 0;
		return 1;
	}
	len = sputrune((rune_t)wc, s, (size_t)mb_max(), &e);
	if(e == NULL || len <= 0) {
		errno = EILSEQ;
		return (size_t)-1;
	}
	return (size_t)(e - s);
}

size_t mbrlen(const char* s, size_t n, mbstate_t* ps) {
	return mbrtowc(NULL, s, n, ps);
}

wint_t btowc(int c) {
	if(c == EOF) return WEOF;
	if(c >= 0 && c < 128) return (wint_t)c;
	if(MB_CUR_MAX == 1 && c >= 0 && c < 256) return (wint_t)(unsigned char)c;
	return WEOF;
}

int wctob(wint_t c) {
	if(c < 128U) return (int)c;
	if(MB_CUR_MAX == 1 && c < 256U) return (int)c;
	return EOF;
}

static size_t source_avail(const char* s, size_t n) {
	size_t i;
	size_t lim = n < (size_t)mb_max() ? n : (size_t)mb_max();
	for(i = 0; i < lim; i++) {
		if(s[i] == 0) return i + 1;
	}
	return lim;
}

size_t mbsrtowcs(wchar_t* dst, const char** src, size_t len, mbstate_t* ps) {
	const char* s;
	size_t	    count = 0;
	mbstate_t   st;

	if(src == NULL || *src == NULL) return 0;
	s = *src;
	if(ps) st = *ps;
	else {
		st.count = 0;
	}

	if(dst == NULL) {
		for(;;) {
			wchar_t wc;
			size_t	avail = source_avail(s, (size_t)mb_max());
			size_t	r     = mbrtowc(&wc, s, avail, &st);
			if(r == (size_t)-1) return (size_t)-1;
			if(r == (size_t)-2) {
				errno = EILSEQ;
				return (size_t)-1;
			}
			if(r == 0) return count;
			s += r;
			count++;
		}
	}

	while(len > 0) {
		wchar_t wc;
		size_t	avail = source_avail(s, (size_t)mb_max());
		size_t	r     = mbrtowc(&wc, s, avail, &st);
		if(r == (size_t)-1) {
			if(ps) *ps = st;
			return (size_t)-1;
		}
		if(r == (size_t)-2) {
			errno = EILSEQ;
			if(ps) *ps = st;
			return (size_t)-1;
		}
		if(r == 0) {
			*dst++ = 0;
			if(ps) st.count = 0, *ps = st;
			*src = NULL;
			return count;
		}
		*dst++ = wc;
		s += r;
		count++;
		len--;
	}
	if(ps) *ps = st;
	*src = s;
	return count;
}

size_t wcsrtombs(char* dst, const wchar_t** src, size_t len, mbstate_t* ps) {
	const wchar_t* ws;
	size_t	       count = 0;
	char	       buf[8];

	if(src == NULL || *src == NULL) return 0;
	ws = *src;
	if(ps) ps->count = 0;

	if(dst == NULL) {
		while(*ws != 0) {
			size_t l = wcrtomb(buf, *ws, NULL);
			if(l == (size_t)-1) return (size_t)-1;
			count += l;
			ws++;
		}
		return count;
	}

	while(*ws != 0) {
		size_t l = wcrtomb(buf, *ws, NULL);
		if(l == (size_t)-1) return (size_t)-1;
		if(l > len) {
			*src = ws;
			return count;
		}
		memcpy(dst, buf, l);
		dst += l;
		len -= l;
		count += l;
		ws++;
	}
	if(len > 0) {
		*dst = 0;
	}
	*src = NULL;
	return count;
}
