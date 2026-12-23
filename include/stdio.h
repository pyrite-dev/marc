#ifndef __STDIO_H__
#define __STDIO_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/unistd.h>

#include <stddef.h>
#include <stdarg.h>

#define EOF (-1)

#define BUFSIZ	     1024
#define FILENAME_MAX 1024

#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2

typedef struct _iobuf FILE;
typedef long	      fpos_t;

struct _iobuf {
	int	      fd; /* -1 indicates that this slot is free */
	int	      flags;
	int	      ungot;
	int	      buf_pos;
	int	      buf_len;
	unsigned char buf[128];
	void*	      cookie;
	int (*readfn)(void*, char*, int);
	int (*writefn)(void*, const char*, int);
	long (*seekfn)(void*, long, int);
	int (*closefn)(void*);
	int wide;
};

#define _IO_READ    0x01
#define _IO_WRITE   0x02
#define _IO_EOF	    0x04
#define _IO_ERR	    0x08
#define _IO_COOKIE  0x10
#define _IO_DYNAMIC 0x20

#define L_tmpnam 1024
#define P_tmpdir "/tmp/"

#define FOPEN_MAX 20

__BEGIN_EXTERN_C__

extern FILE  _iob[];
extern FILE* stdin;
extern FILE* stdout;
extern FILE* stderr;

FILE* fopen(const char* pathname, const char* mode);
FILE* fdopen(int fd, const char* mode);
FILE* popen(const char* command, const char* type);
int   pclose(FILE* stream);
FILE* funopen(const void* cookie, int (*readfn)(void*, char*, int), int (*writefn)(void*, const char*, int), long (*seekfn)(void*, long, int), int (*closefn)(void*));
FILE* freopen(const char* path, const char* mode, FILE* stream);
int   fclose(FILE* stream);
int   fflush(FILE* stream);
int   fpurge(FILE* stream);
void  rewind(FILE* stream);
int   remove(const char* pathname);
int   rename(const char* oldpath, const char* newpath);
void  setbuf(FILE* stream, char* buf);
int   fileno(FILE* stream);

int   fseek(FILE* stream, long offset, int whence);
long  ftell(FILE* stream);
int   fseeko(FILE* stream, off_t offset, int whence);
off_t ftello(FILE* stream);
int   fgetpos(FILE* stream, fpos_t* pos);
int   fsetpos(FILE* stream, const fpos_t* pos);

char*	fgets(char* str, int size, FILE* stream);
char*	fgetln(FILE* stream, size_t* len);
ssize_t getline(char** lineptr, size_t* n, FILE* stream);
ssize_t getdelim(char** lineptr, size_t* n, int delim, FILE* stream);
int	fgetc(FILE* stream);
int	getc(FILE* stream);
int	getchar(void);
int	ungetc(int c, FILE* stream);

int fputc(int c, FILE* stream);
int putc(int c, FILE* stream);
int putchar(int c);

int fputs(const char* str, FILE* stream);
int puts(const char* str);

int  feof(FILE* stream);
int  ferror(FILE* stream);
void clearerr(FILE* stream);

size_t fread(void* ptr, size_t size, size_t nmemb, FILE* stream);
size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream);

int printf(const char* format, ...);
int fprintf(FILE* stream, const char* format, ...);
int dprintf(int fd, const char* format, ...);
int sprintf(char* str, const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...);

int vprintf(const char* format, va_list ap);
int vfprintf(FILE* stream, const char* format, va_list ap);
int vdprintf(int fd, const char* format, va_list ap);
int vsprintf(char* str, const char* format, va_list ap);
int vsnprintf(char* str, size_t size, const char* format, va_list ap);
int asprintf(char** strp, const char* format, ...);
int vasprintf(char** strp, const char* format, va_list ap);

int scanf(const char* format, ...);
int fscanf(FILE* stream, const char* format, ...);
int sscanf(const char* str, const char* format, ...);

int vscanf(const char* format, va_list ap);
int vfscanf(FILE* stream, const char* format, va_list ap);
int vsscanf(const char* str, const char* format, va_list ap);

int  setvbuf(FILE* stream, char* buf, int mode, size_t size);
void setbuf(FILE* stream, char* buf);
void setbuffer(FILE* stream, char* buf, size_t size);
void setlinebuf(FILE* stream);

void perror(const char* s);

FILE* tmpfile(void);
char* tmpnam(char* s);
char* tempnam(const char* dir, const char* pfx);

int getw(FILE* fp);
int putw(int w, FILE* fp);

__END_EXTERN_C__

#endif
