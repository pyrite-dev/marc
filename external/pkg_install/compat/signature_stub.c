#include <err.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lib.h"

int pkg_verify_signature(const char* archive_name, struct archive** archive,
    struct archive_entry** entry, char** pkgname) {
	(void)archive_name;
	(void)archive;
	(void)entry;
	if(pkgname != NULL) *pkgname = NULL;
	return -1;
}

int pkg_full_signature_check(const char* archive_name,
    struct archive** archive) {
	(void)archive_name;
	(void)archive;
	return -1;
}

void pkg_sign_gpg(const char* name, const char* output) {
	(void)name;
	(void)output;
	errx(EXIT_FAILURE, "GPG package signing is not supported on Marc");
}

int gpg_verify(const char* content, size_t len, const char* keyring,
    const char* sig, size_t sig_len) {
	(void)content;
	(void)len;
	(void)keyring;
	(void)sig;
	(void)sig_len;
	return -1;
}

int detached_gpg_sign(const char* content, size_t len, char** sig,
    size_t* sig_len, const char* keyring, const char* user) {
	(void)content;
	(void)len;
	(void)sig;
	(void)sig_len;
	(void)keyring;
	(void)user;
	return -1;
}
