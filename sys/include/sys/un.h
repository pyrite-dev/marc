#ifndef __SYS_UN_H__
#define __SYS_UN_H__

#include <sys/socket.h>

struct sockaddr_un {
	unsigned char sun_len;
	sa_family_t   sun_family;
	char	      sun_path[108];
};

#endif
