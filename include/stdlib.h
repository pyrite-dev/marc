#ifndef __STDLIB_H__
#define __STDLIB_H__

#include <sys/cdefs.h>

#include <stddef.h>
#include <stdint.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     0x7fffffff

extern int __mb_cur_max;
#define MB_CUR_MAX __mb_cur_max

typedef void* (*libc_malloc_t)(size_t size);
typedef void* (*libc_realloc_t)(void* ptr, size_t size);
typedef void (*libc_free_t)(void* ptr);

__BEGIN_EXTERN_C__

int	  atoi(const char* nptr);
long	  atol(const char* nptr);
int	  abs(int j);
long	  labs(long j);
long long llabs(long long j);

typedef struct {
	int quot;
	int rem;
} div_t;
typedef struct {
	long quot;
	long rem;
} ldiv_t;
typedef struct {
	long long quot;
	long long rem;
} lldiv_t;

div_t	div(int numer, int denom);
ldiv_t	ldiv(long numer, long denom);
lldiv_t lldiv(long long numer, long long denom);

long long atoll(const char* nptr);

double	    atof(const char* nptr);
double	    strtod(const char* nptr, char** endptr);
float	    strtof(const char* nptr, char** endptr);
long double strtold(const char* nptr, char** endptr);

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

char*	    getenv(const char* name);
const char* getprogname(void);
void	    setprogname(const char* progname);
size_t	    shquote(const char* arg, char* buf, size_t bufsize);
int	    putenv(char* string);
int	    setenv(const char* name, const char* value, int overwrite);
int	    unsetenv(const char* name);
char*	    getbsize(int* headerlenp, long* blocksizep);
char*	    realpath(const char* path, char* resolved);

unsigned int arc4random(void);
void	     arc4random_buf(void* buf, size_t n);
unsigned int arc4random_uniform(unsigned int upper_bound);

int  rand(void);
void srand(unsigned int seed);

long random(void);
void srandom(unsigned int seed);

void* bsearch(const void* key, const void* base0, size_t nmemb, size_t size, int (*compar)(const void*, const void*));

char* mktemp(char* tmpl);
int   mkstemp(char* path);
char* mkdtemp(char* tmpl);

int  system(const char* command);
void _Exit(int status);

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

#define HN_DECIMAL      0x01
#define HN_NOSPACE      0x02
#define HN_B            0x04
#define HN_DIVISOR_1000 0x08
#define HN_GETSCALE     0x10
#define HN_AUTOSCALE    0x20

int humanize_number(char* buf, size_t len, int64_t bytes,
    const char* suffix, int scale, int flags);

__END_EXTERN_C__

#endif
