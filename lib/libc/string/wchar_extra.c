#include <wchar.h>
#include <wctype.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

int wcscoll(const wchar_t* s1, const wchar_t* s2) {
	return wcscmp(s1, s2);
}

size_t wcsxfrm(wchar_t* dst, const wchar_t* src, size_t n) {
	size_t len = wcslen(src);
	if(n != 0) {
		size_t copy = len < n - 1 ? len : n - 1;
		wmemcpy(dst, src, copy);
		dst[copy] = 0;
	}
	return len;
}

static char* wcs_to_mb(const wchar_t* ws, size_t* outlen) {
	size_t n = wcslen(ws);
	size_t cap;
	size_t len = 0;
	size_t i;
	char*  buf;

	if(n > ((size_t)-1 - 1) / (size_t)MB_CUR_MAX) {
		errno = ENOMEM;
		return NULL;
	}
	cap = n * (size_t)MB_CUR_MAX + 1;
	buf = malloc(cap);
	if(buf == NULL) {
		errno = ENOMEM;
		return NULL;
	}
	for(i = 0; i < n; i++) {
		size_t l = wcrtomb(buf + len, ws[i], NULL);
		if(l == (size_t)-1) {
			free(buf);
			return NULL;
		}
		len += l;
	}
	buf[len] = 0;
	if(outlen) *outlen = len;
	return buf;
}

static wchar_t* map_wide_end(const wchar_t* ws, size_t bytes) {
	const wchar_t* p     = ws;
	size_t	       total = 0;
	char	       tmp[16];
	while(*p != 0) {
		size_t l = wcrtomb(tmp, *p, NULL);
		if(l == (size_t)-1 || total + l > bytes) break;
		total += l;
		p++;
	}
	return (wchar_t*)p;
}

float wcstof(const wchar_t* nptr, wchar_t** endptr) {
	char*  mb;
	char*  end;
	size_t len;
	float  v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtof(mb, &end);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

double wcstod(const wchar_t* nptr, wchar_t** endptr) {
	char*  mb;
	char*  end;
	size_t len;
	double v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtod(mb, &end);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

long double wcstold(const wchar_t* nptr, wchar_t** endptr) {
	char*	    mb;
	char*	    end;
	size_t	    len;
	long double v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtold(mb, &end);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

long wcstol(const wchar_t* nptr, wchar_t** endptr, int base) {
	char*  mb;
	char*  end;
	size_t len;
	long   v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtol(mb, &end, base);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

unsigned long wcstoul(const wchar_t* nptr, wchar_t** endptr, int base) {
	char*	      mb;
	char*	      end;
	size_t	      len;
	unsigned long v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtoul(mb, &end, base);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

long long wcstoll(const wchar_t* nptr, wchar_t** endptr, int base) {
	char*	  mb;
	char*	  end;
	size_t	  len;
	long long v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtoll(mb, &end, base);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

unsigned long long wcstoull(const wchar_t* nptr, wchar_t** endptr, int base) {
	char*		   mb;
	char*		   end;
	size_t		   len;
	unsigned long long v;
	mb = wcs_to_mb(nptr, &len);
	if(mb == NULL) {
		if(endptr) *endptr = (wchar_t*)nptr;
		return 0;
	}
	v = strtoull(mb, &end, base);
	if(endptr) *endptr = map_wide_end(nptr, (size_t)(end - mb));
	free(mb);
	return v;
}

size_t wcsftime(wchar_t* s, size_t max, const wchar_t* format, const struct tm* tm) {
	char*  fmt;
	char*  out;
	size_t flen;
	size_t blen;
	size_t r;
	size_t wlen;

	if(s == NULL || format == NULL || tm == NULL || max == 0) return 0;
	fmt = wcs_to_mb(format, &flen);
	if(fmt == NULL) return 0;
	if(max > (size_t)-1 / (size_t)MB_CUR_MAX) {
		free(fmt);
		return 0;
	}
	blen = max * (size_t)MB_CUR_MAX + 1;
	out  = malloc(blen);
	if(out == NULL) {
		free(fmt);
		return 0;
	}
	r = strftime(out, blen, fmt, tm);
	free(fmt);
	if(r == 0) {
		free(out);
		return 0;
	}
	wlen = mbstowcs(s, out, max);
	free(out);
	if(wlen == (size_t)-1) return 0;
	if(wlen < max) s[wlen] = 0;
	return wlen;
}
