#include <netdb.h>
#include <netinet/in.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAXALIASES 8

static struct servent serv;
static char	      s_name[64];
static char	      s_proto[16];
static char*	      s_aliases[MAXALIASES + 1];
static char	      alias_buf[256];

static int serv_line(char* line, const char* want_name, int want_port, const char* want_proto) {
	char* p = line;
	char* tok[16];
	int   ntok = 0;
	char* slash;
	long  port;
	int   i, match;

	while(*p != '\0' && ntok < 16) {
		while(*p != '\0' && isspace((unsigned char)*p)) p++;
		if(*p == '\0' || *p == '#') break;
		tok[ntok++] = p;
		while(*p != '\0' && !isspace((unsigned char)*p)) p++;
		if(*p != '\0') *p++ = '\0';
	}
	if(ntok < 2) return 0;
	slash = strchr(tok[1], '/');
	if(slash == NULL) return 0;
	*slash = '\0';
	port   = strtol(tok[1], NULL, 10);
	if(port <= 0 || port > 65535) return 0;
	if(want_proto != NULL && strcasecmp(slash + 1, want_proto) != 0) return 0;

	match = 0;
	if(want_name != NULL) {
		for(i = 0; i < ntok; i++) {
			if(i == 1) continue;
			if(strcasecmp(tok[i], want_name) == 0) match = 1;
		}
	} else if((int)port == want_port) {
		match = 1;
	}
	if(!match) return 0;

	strncpy(s_name, tok[0], sizeof(s_name) - 1);
	s_name[sizeof(s_name) - 1] = '\0';
	strncpy(s_proto, slash + 1, sizeof(s_proto) - 1);
	s_proto[sizeof(s_proto) - 1] = '\0';
	{
		char* ap = alias_buf;
		int   na = 0;

		for(i = 2; i < ntok && na < MAXALIASES; i++) {
			size_t l = strlen(tok[i]) + 1;

			if(ap + l > alias_buf + sizeof(alias_buf)) break;
			memcpy(ap, tok[i], l);
			s_aliases[na++] = ap;
			ap += l;
		}
		s_aliases[na] = NULL;
	}
	serv.s_name    = s_name;
	serv.s_aliases = s_aliases;
	serv.s_port    = htons((unsigned short)port);
	serv.s_proto   = s_proto;
	return 1;
}

static struct servent* serv_lookup(const char* name, int port, const char* proto) {
	FILE* fp;
	char  line[512];

	fp = fopen("/etc/services", "r");
	if(fp == NULL) return NULL;
	while(fgets(line, sizeof(line), fp) != NULL) {
		if(serv_line(line, name, port, proto)) {
			fclose(fp);
			return &serv;
		}
	}
	fclose(fp);
	return NULL;
}

struct servent* getservbyname(const char* name, const char* proto) {
	if(name == NULL) return NULL;
	return serv_lookup(name, 0, proto);
}

struct servent* getservbyport(int port, const char* proto) {
	return serv_lookup(NULL, ntohs((unsigned short)port), proto);
}
