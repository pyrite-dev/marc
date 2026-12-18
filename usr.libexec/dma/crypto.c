#include <syslog.h>

#include "dma.h"

void hmac_md5(unsigned char* text, int text_len, unsigned char* key,
	      int key_len, unsigned char* digest) {
	(void)text;
	(void)text_len;
	(void)key;
	(void)key_len;
	(void)digest;
}

/* Returning 1 makes smtp_auth fall back to LOGIN/PLAIN. */
int smtp_auth_md5(int fd, char* login, char* password) {
	(void)fd;
	(void)login;
	(void)password;
	syslog(LOG_WARNING, "CRAM-MD5 not supported, trying other auth");
	return (1);
}

int smtp_init_crypto(int fd, int features, struct smtp_features* feat,
		     const char* server_hostname) {
	(void)fd;
	(void)features;
	(void)feat;
	(void)server_hostname;
	syslog(LOG_ERR, "TLS not supported in this build");
	snprintf(errmsg, sizeof(errmsg), "TLS not supported");
	return (1);
}
