#ifndef __NETDB_H__
#define __NETDB_H__

#include <sys/cdefs.h>
#include <sys/types.h>

struct hostent {
	char*  h_name;
	char** h_aliases;
	int    h_addrtype;
	int    h_length;
	char** h_addr_list;
};

#define h_addr h_addr_list[0]

struct netent {
	char*  n_name;
	char** n_aliases;
	int    n_addrtype;
	u_long n_net;
};

struct protoent {
	char*  p_name;
	char** p_aliases;
	int    p_proto;
};

struct servent {
	char*  s_name;
	char** s_aliases;
	int    s_port;
	char*  s_proto;
};

#define HOST_NOT_FOUND 1
#define TRY_AGAIN      2
#define NO_RECOVERY    3
#define NO_DATA	      4
#define NO_ADDRESS     NO_DATA

extern int h_errno;

__BEGIN_EXTERN_C__

struct hostent* gethostbyname(const char* name);
struct hostent* gethostbyaddr(const void* addr, int len, int type);
struct netent*	gethostnetbyaddr(u_long net, int type);
struct netent*	getnetbyname(const char* name);
struct netent*	getnetbyaddr(u_long net, int type);
struct protoent* getprotobyname(const char* name);
struct protoent* getprotobynumber(int proto);
struct servent* getservbyname(const char* name, const char* proto);
struct servent* getservbyport(int port, const char* proto);

void sethostent(int stayopen);
void endhostent(void);
void setnetent(int stayopen);
void endnetent(void);
void setprotoent(int stayopen);
void endprotoent(void);
void setservent(int stayopen);
void endservent(void);

void  herror(const char* s);
char* hstrerror(int err);

__END_EXTERN_C__

#endif
