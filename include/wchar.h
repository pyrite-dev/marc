#ifndef __WCHAR_H__
#define __WCHAR_H__

#include <sys/cdefs.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>

#ifndef __WINT_T_DEFINED
#define __WINT_T_DEFINED
typedef unsigned int wint_t;
#endif

#ifndef WEOF
#define WEOF ((wint_t)-1)
#endif

#ifndef WCHAR_MIN
#define WCHAR_MIN (-2147483647 - 1)
#define WCHAR_MAX 2147483647
#endif

typedef struct {
	unsigned char count;
	unsigned char bytes[8];
} mbstate_t;

__BEGIN_EXTERN_C__

wchar_t* wcscpy(wchar_t* dst, const wchar_t* src);
wchar_t* wcsncpy(wchar_t* dst, const wchar_t* src, size_t n);
wchar_t* wcscat(wchar_t* dst, const wchar_t* src);
wchar_t* wcsncat(wchar_t* dst, const wchar_t* src, size_t n);
int      wcscmp(const wchar_t* s1, const wchar_t* s2);
int      wcsncmp(const wchar_t* s1, const wchar_t* s2, size_t n);
int      wcscoll(const wchar_t* s1, const wchar_t* s2);
size_t   wcsxfrm(wchar_t* dst, const wchar_t* src, size_t n);
wchar_t* wcschr(const wchar_t* s, wchar_t c);
wchar_t* wcsrchr(const wchar_t* s, wchar_t c);
wchar_t* wcsstr(const wchar_t* haystack, const wchar_t* needle);
size_t   wcsspn(const wchar_t* s, const wchar_t* accept);
size_t   wcscspn(const wchar_t* s, const wchar_t* reject);
wchar_t* wcspbrk(const wchar_t* s, const wchar_t* accept);
wchar_t* wcstok(wchar_t* str, const wchar_t* delim, wchar_t** saveptr);
size_t   wcslen(const wchar_t* s);
size_t   wcsnlen(const wchar_t* s, size_t maxlen);
wchar_t* wcsdup(const wchar_t* s);
int      wcscasecmp(const wchar_t* s1, const wchar_t* s2);
int      wcsncasecmp(const wchar_t* s1, const wchar_t* s2, size_t n);

wchar_t* wmemchr(const wchar_t* s, wchar_t c, size_t n);
int      wmemcmp(const wchar_t* s1, const wchar_t* s2, size_t n);
wchar_t* wmemcpy(wchar_t* dst, const wchar_t* src, size_t n);
wchar_t* wmemmove(wchar_t* dst, const wchar_t* src, size_t n);
wchar_t* wmemset(wchar_t* s, wchar_t c, size_t n);

wint_t   btowc(int c);
int      wctob(wint_t c);
int      mbsinit(const mbstate_t* ps);
size_t   mbrtowc(wchar_t* pwc, const char* s, size_t n, mbstate_t* ps);
size_t   wcrtomb(char* s, wchar_t wc, mbstate_t* ps);
size_t   mbrlen(const char* s, size_t n, mbstate_t* ps);
size_t   mbsrtowcs(wchar_t* dst, const char** src, size_t len, mbstate_t* ps);
size_t   wcsrtombs(char* dst, const wchar_t** src, size_t len, mbstate_t* ps);
size_t   mbstowcs(wchar_t* dst, const char* src, size_t n);
size_t   wcstombs(char* dst, const wchar_t* src, size_t n);

float       wcstof(const wchar_t* nptr, wchar_t** endptr);
double      wcstod(const wchar_t* nptr, wchar_t** endptr);
long double wcstold(const wchar_t* nptr, wchar_t** endptr);
long              wcstol(const wchar_t* nptr, wchar_t** endptr, int base);
unsigned long     wcstoul(const wchar_t* nptr, wchar_t** endptr, int base);
long long         wcstoll(const wchar_t* nptr, wchar_t** endptr, int base);
unsigned long long wcstoull(const wchar_t* nptr, wchar_t** endptr, int base);

int      fwide(FILE* stream, int mode);
wint_t   fgetwc(FILE* stream);
wint_t   getwc(FILE* stream);
wint_t   getwchar(void);
wint_t   fputwc(wchar_t wc, FILE* stream);
wint_t   putwc(wchar_t wc, FILE* stream);
wint_t   putwchar(wchar_t wc);
wchar_t* fgetws(wchar_t* str, int n, FILE* stream);
int      fputws(const wchar_t* str, FILE* stream);
wint_t   ungetwc(wint_t wc, FILE* stream);

int      wprintf(const wchar_t* format, ...);
int      fwprintf(FILE* stream, const wchar_t* format, ...);
int      swprintf(wchar_t* str, size_t size, const wchar_t* format, ...);
int      vwprintf(const wchar_t* format, va_list ap);
int      vfwprintf(FILE* stream, const wchar_t* format, va_list ap);
int      vswprintf(wchar_t* str, size_t size, const wchar_t* format, va_list ap);
int      wscanf(const wchar_t* format, ...);
int      fwscanf(FILE* stream, const wchar_t* format, ...);
int      swscanf(const wchar_t* str, const wchar_t* format, ...);
int      vwscanf(const wchar_t* format, va_list ap);
int      vfwscanf(FILE* stream, const wchar_t* format, va_list ap);
int      vswscanf(const wchar_t* str, const wchar_t* format, va_list ap);

struct tm;
size_t   wcsftime(wchar_t* str, size_t max, const wchar_t* format, const struct tm* tm);

__END_EXTERN_C__

#endif
