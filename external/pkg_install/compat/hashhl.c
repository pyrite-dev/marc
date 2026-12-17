#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <md5.h>
#include <sha1.h>
#include <sha2.h>

static char* hex_digest(const unsigned char* digest, size_t len, char* buf) {
	static const char hex[] = "0123456789abcdef";
	size_t		  i;

	if(buf == NULL) buf = malloc(len * 2 + 1);
	if(buf == NULL) return NULL;
	for(i = 0; i < len; i++) {
		buf[i * 2]     = hex[(digest[i] >> 4) & 0xf];
		buf[i * 2 + 1] = hex[digest[i] & 0xf];
	}
	buf[len * 2] = '\0';
	return buf;
}

char* MD5End(MD5_CTX* ctx, char* buf) {
	unsigned char digest[MD5_DIGEST_LENGTH];

	MD5Final(digest, ctx);
	return hex_digest(digest, sizeof(digest), buf);
}

char* MD5File(const char* filename, char* buf) {
	unsigned char buffer[BUFSIZ];
	MD5_CTX	      ctx;
	int	      fd;
	ssize_t	      n;
	int	      saved;

	MD5Init(&ctx);
	fd = open(filename, O_RDONLY);
	if(fd < 0) return NULL;
	while((n = read(fd, buffer, sizeof(buffer))) > 0) MD5Update(&ctx, buffer, (unsigned int)n);
	saved = errno;
	close(fd);
	errno = saved;
	if(n < 0) return NULL;
	return MD5End(&ctx, buf);
}

char* MD5Data(const unsigned char* data, unsigned int len, char* buf) {
	MD5_CTX ctx;

	MD5Init(&ctx);
	MD5Update(&ctx, data, len);
	return MD5End(&ctx, buf);
}

char* SHA1End(SHA1_CTX* ctx, char* buf) {
	unsigned char digest[SHA1_DIGEST_LENGTH];

	SHA1Final(digest, ctx);
	return hex_digest(digest, sizeof(digest), buf);
}

char* SHA1File(const char* filename, char* buf) {
	unsigned char buffer[BUFSIZ];
	SHA1_CTX      ctx;
	int	      fd;
	ssize_t	      n;
	int	      saved;

	SHA1Init(&ctx);
	fd = open(filename, O_RDONLY);
	if(fd < 0) return NULL;
	while((n = read(fd, buffer, sizeof(buffer))) > 0) SHA1Update(&ctx, buffer, (unsigned int)n);
	saved = errno;
	close(fd);
	errno = saved;
	if(n < 0) return NULL;
	return SHA1End(&ctx, buf);
}

char* SHA1Data(const unsigned char* data, size_t len, char* buf) {
	SHA1_CTX ctx;

	SHA1Init(&ctx);
	SHA1Update(&ctx, data, (unsigned int)len);
	return SHA1End(&ctx, buf);
}

char* SHA256_File(const char* filename, char* buf) {
	unsigned char buffer[BUFSIZ];
	SHA256_CTX    ctx;
	unsigned char digest[SHA256_DIGEST_LENGTH];
	int	      fd;
	ssize_t	      n;
	int	      saved;

	SHA256_Init(&ctx);
	fd = open(filename, O_RDONLY);
	if(fd < 0) return NULL;
	while((n = read(fd, buffer, sizeof(buffer))) > 0) SHA256_Update(&ctx, buffer, (size_t)n);
	saved = errno;
	close(fd);
	errno = saved;
	if(n < 0) return NULL;
	SHA256_Final(digest, &ctx);
	return hex_digest(digest, sizeof(digest), buf);
}
