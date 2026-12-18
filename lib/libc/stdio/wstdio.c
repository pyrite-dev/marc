#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include <wchar.h>

#include "_stdio.h"

static char* wide_to_mb_alloc(const wchar_t* ws) {
	size_t n = wcslen(ws);
	char*  buf;
	size_t len = 0;
	size_t i;
	if(n > ((size_t)-1 - 1) / (size_t)MB_CUR_MAX) return NULL;
	buf = malloc(n * (size_t)MB_CUR_MAX + 1);
	if(buf == NULL) return NULL;
	for(i = 0; i < n; i++) {
		size_t l = wcrtomb(buf + len, ws[i], NULL);
		if(l == (size_t)-1) {
			free(buf);
			return NULL;
		}
		len += l;
	}
	buf[len] = 0;
	return buf;
}

int fwide(FILE* stream, int mode) {
	if(stream == NULL) return 0;
	_stdio_init();
	if(stream->wide == 0 && mode != 0) stream->wide = mode > 0 ? 1 : -1;
	return stream->wide;
}

wint_t fgetwc(FILE* stream) {
	mbstate_t     st;
	unsigned char b;
	wchar_t	      wc = 0;

	if(stream == NULL) return WEOF;
	_stdio_init();
	st.count = 0;
	for(;;) {
		int c = fgetc(stream);
		if(c == EOF) return WEOF;
		b = (unsigned char)c;
		{
			size_t r = mbrtowc(&wc, (const char*)&b, 1, &st);
			if(r == (size_t)-2) continue;
			if(r == (size_t)-1) return WEOF;
			if(r == 0) return 0;
			return (wint_t)wc;
		}
	}
}

wint_t fputwc(wchar_t wc, FILE* stream) {
	char   buf[16];
	size_t l;
	size_t i;
	if(stream == NULL) return WEOF;
	_stdio_init();
	l = wcrtomb(buf, wc, NULL);
	if(l == (size_t)-1) return WEOF;
	for(i = 0; i < l; i++) {
		if(fputc((unsigned char)buf[i], stream) == EOF) return WEOF;
	}
	return (wint_t)wc;
}

wint_t getwc(FILE* stream) {
	return fgetwc(stream);
}
wint_t getwchar(void) {
	return fgetwc(stdin);
}
wint_t putwc(wchar_t wc, FILE* stream) {
	return fputwc(wc, stream);
}
wint_t putwchar(wchar_t wc) {
	return fputwc(wc, stdout);
}

wint_t ungetwc(wint_t wc, FILE* stream) {
	char   buf[16];
	size_t l;
	if(stream == NULL || wc == WEOF) return WEOF;
	l = wcrtomb(buf, (wchar_t)wc, NULL);
	if(l == (size_t)-1) return WEOF;
	if(l == 1) {
		if(ungetc((unsigned char)buf[0], stream) == EOF) return WEOF;
		return wc;
	}
	return WEOF;
}

wchar_t* fgetws(wchar_t* str, int n, FILE* stream) {
	int i = 0;
	if(str == NULL || n <= 0 || stream == NULL) return NULL;
	while(i < n - 1) {
		wint_t wc = fgetwc(stream);
		if(wc == WEOF) {
			if(i == 0) return NULL;
			break;
		}
		str[i++] = (wchar_t)wc;
		if(wc == L'\n') break;
	}
	str[i] = 0;
	return str;
}

int fputws(const wchar_t* str, FILE* stream) {
	if(str == NULL || stream == NULL) return -1;
	while(*str != 0) {
		if(fputwc(*str++, stream) == WEOF) return -1;
	}
	return 0;
}

int vswprintf(wchar_t* str, size_t size, const wchar_t* format, va_list ap) {
	char*  mbfmt;
	char*  mbout;
	int    r;
	size_t wlen;
	size_t cap;

	if(str == NULL || format == NULL || size == 0) return -1;
	mbfmt = wide_to_mb_alloc(format);
	if(mbfmt == NULL) return -1;
	if(size > (size_t)-1 / (size_t)MB_CUR_MAX) {
		free(mbfmt);
		return -1;
	}
	cap   = size * (size_t)MB_CUR_MAX + 1;
	mbout = malloc(cap);
	if(mbout == NULL) {
		free(mbfmt);
		return -1;
	}
	r = vsnprintf(mbout, cap, mbfmt, ap);
	free(mbfmt);
	if(r < 0) {
		free(mbout);
		return -1;
	}
	wlen = mbstowcs(str, mbout, size - 1);
	if(wlen == (size_t)-1) {
		free(mbout);
		return -1;
	}
	str[wlen] = 0;
	free(mbout);
	if((size_t)r >= cap - 1) return -1;
	return (int)wlen;
}

int vfwprintf(FILE* stream, const wchar_t* format, va_list ap) {
	char* mbfmt;
	int   r;
	if(stream == NULL || format == NULL) return -1;
	mbfmt = wide_to_mb_alloc(format);
	if(mbfmt == NULL) return -1;
	r = vfprintf(stream, mbfmt, ap);
	free(mbfmt);
	return r;
}

int swprintf(wchar_t* str, size_t size, const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vswprintf(str, size, format, ap);
	va_end(ap);
	return r;
}

int fwprintf(FILE* stream, const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vfwprintf(stream, format, ap);
	va_end(ap);
	return r;
}

int vwprintf(const wchar_t* format, va_list ap) {
	return vfwprintf(stdout, format, ap);
}

int wprintf(const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vfwprintf(stdout, format, ap);
	va_end(ap);
	return r;
}

int vfwscanf(FILE* stream, const wchar_t* format, va_list ap) {
	(void)stream;
	(void)format;
	(void)ap;
	return -1;
}
int vswscanf(const wchar_t* str, const wchar_t* format, va_list ap) {
	(void)str;
	(void)format;
	(void)ap;
	return -1;
}
int vwscanf(const wchar_t* format, va_list ap) {
	(void)format;
	(void)ap;
	return -1;
}
int fwscanf(FILE* stream, const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vfwscanf(stream, format, ap);
	va_end(ap);
	return r;
}
int swscanf(const wchar_t* str, const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vswscanf(str, format, ap);
	va_end(ap);
	return r;
}
int wscanf(const wchar_t* format, ...) {
	va_list ap;
	int	r;
	va_start(ap, format);
	r = vwscanf(format, ap);
	va_end(ap);
	return r;
}
