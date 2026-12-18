#ifndef __STRING_H__
#define __STRING_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <stddef.h>

__BEGIN_EXTERN_C__

void* memchr(const void* s, int c, size_t n);
int   memcmp(const void* s1, const void* s2, size_t n);
void* memcpy(void* s1, const void* s2, size_t n);
void* memmove(void* s1, const void* s2, size_t n);
void* memset(void* s, int c, size_t n);
void* memccpy(void* dst, const void* src, int c, size_t n);

char*  strcat(char* s1, const char* s2);
size_t strcspn(const char* s1, const char* s2);
char*  strncat(char* s1, const char* s2, size_t n);
char*  strchr(const char* s1, int c);
int    strcmp(const char* s1, const char* s2);
int    strncmp(const char* s1, const char* s2, size_t n);
int    strcasecmp(const char* s1, const char* s2);
int    strncasecmp(const char* s1, const char* s2, size_t n);
int    strcoll(const char* s1, const char* s2);
size_t strxfrm(char* dst, const char* src, size_t n);
char*  stpcpy(char* dst, const char* src);
char*  stpncpy(char* dst, const char* src, size_t n);
char*  strcpy(char* s1, const char* s2);
char*  strncpy(char* s1, const char* s2, size_t n);
char*  strdup(const char* s);
char*  strndup(const char* s, size_t n);
size_t strnlen(const char* s, size_t maxlen);
size_t strlen(const char* s);
char*  strsep(char** stringp, const char* delim);
size_t strspn(const char* s1, const char* s2);
char*  strstr(const char* haystack, const char* needle);
char*  strtok(char* s, const char* delim);
char*  strpbrk(const char* s1, const char* s2);
char*  strrchr(const char* s1, int c);
/* FIXME: why aren't these two actually implemented within marc libc in the first place they don't even work they're just definitions to non-existent functions that have to be implemented in compats for both pcc and pkg_install */
size_t strlcpy(char* dst, const char* src, size_t siz);
size_t strlcat(char* dst, const char* src, size_t siz);

char* index(const char* s, int c);
char* rindex(const char* s, int c);

char* strerror(int errnum);

void strmode(mode_t mode, char* buf);

char* strsignal(int sig);

int  bcmp(const void* s1, const void* s2, size_t n);
void bcopy(const void* src, void* dest, size_t n);
void bzero(void* s, size_t n);

__END_EXTERN_C__

#endif
