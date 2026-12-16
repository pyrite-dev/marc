#ifndef __STDLIB_H__
#define __STDLIB_H__

#include <sys/cdefs.h>

#include <stddef.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1

extern int __mb_cur_max;
#define MB_CUR_MAX __mb_cur_max

typedef void* (*libc_malloc_t)(size_t size);
typedef void* (*libc_realloc_t)(void* ptr, size_t size);
typedef void (*libc_free_t)(void* ptr);

__BEGIN_EXTERN_C__

int  atoi(const char* nptr);
long atol(const char* nptr);
int  abs(int j);

double atof(const char* nptr);
double strtod(const char* nptr, char** endptr);

long		   strtol(const char* nptr, char** endptr, int base);
long long	   strtoll(const char* nptr, char** endptr, int base);
unsigned long	   strtoul(const char* nptr, char** endptr, int base);
unsigned long long strtoull(const char* nptr, char** endptr, int base);

extern libc_malloc_t  libc_malloc;
extern libc_realloc_t libc_realloc;
extern libc_free_t    libc_free;

void exit(int status);
int  atexit(void (*fn)(void));
void abort(void);

void* malloc(size_t size);
void* calloc(size_t nmemb, size_t size);
void* realloc(void* ptr, size_t size);
void  free(void* ptr);

void qsort(void* base, size_t nmemb, size_t size, int (*compar)(const void*, const void*));

char* getenv(const char* name);
int   setenv(const char* name, const char* value, int overwrite);
int   unsetenv(const char* name);
char* getbsize(int* headerlenp, long* blocksizep);
char* realpath(const char* path, char* resolved);

int  rand(void);
void srand(unsigned int seed);

long random(void);
void srandom(unsigned int seed);

void* bsearch(const void* key, const void* base0, size_t nmemb, size_t size, int (*compar)(const void*, const void*));

char* mktemp(char* template);
int   mkstemp(char* path);

int system(const char* command);

int   posix_openpt(int flags);
char* ptsname(int fd);
int   ptsname_r(int fd, char* buf, size_t size);
int   grantpt(int fd);
int   unlockpt(int fd);

int   cgetset(const char* ent);
int   cgetent(char** buf, char** db_array, const char* name);
char* cgetcap(char* record, const char* cap, char type);
int   cgetnum(char* record, const char* cap, long* num);
int   cgetstr(char* record, const char* cap, char** str);

int    mblen(const char* s, size_t n);
size_t mbstowcs(wchar_t* pwcs, const char* s, size_t n);
int    mbtowc(wchar_t* pwc, const char* s, size_t n);
int    wctomb(char* s, wchar_t wc);
size_t wcstombs(char* s, const wchar_t* pwcs, size_t n);

__END_EXTERN_C__

#endif
