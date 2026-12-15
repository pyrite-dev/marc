#ifndef __NETDB_H__
#define __NETDB_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>

struct hostent {
	char*  h_name;
	char** h_aliases;
	int    h_addrtype;
	int    h_length;
	char** h_addr_list;
};
#define h_addr h_addr_list[0]

struct servent {
	char*  s_name;
	char** s_aliases;
	int    s_port; /* network byte order */
	char*  s_proto;
};

#define HOST_NOT_FOUND 1
#define TRY_AGAIN      2
#define NO_RECOVERY    3
#define NO_DATA	       4

__BEGIN_EXTERN_C__

extern int h_errno;

struct hostent* gethostbyname(const char* name);
struct hostent* gethostbyaddr(const void* addr, socklen_t len, int type);
struct servent* getservbyname(const char* name, const char* proto);
struct servent* getservbyport(int port, const char* proto);
const char*     hstrerror(int err);

__END_EXTERN_C__

#endif
