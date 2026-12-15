#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>

#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "dns.h"

#define DNS_PORT	53
#define DNS_MAX_SERVERS 3
#define DNS_MAX_SEARCH	4
#define DNS_MAX_QUERY	512
#define DNS_MAX_PACKET	1024
#define DNS_TIMEOUT_MS	5000
#define DNS_RETRIES	2

#define DNS_TYPE_A     1
#define DNS_TYPE_CNAME 5
#define DNS_TYPE_PTR   12
#define DNS_CLASS_IN   1

struct dns_config {
	int	       ns_count;
	struct in_addr ns[DNS_MAX_SERVERS];
	int	       search_count;
	char	       search[DNS_MAX_SEARCH][DNS_NAME_MAX];
};

struct dns_result {
	int	       rcode;
	int	       addr_count;
	struct in_addr addrs[DNS_MAX_ADDRS];
	int	       has_cname;
	char	       cname[DNS_NAME_MAX];
	int	       has_ptr;
	char	       ptr[DNS_NAME_MAX];
};

static struct dns_config dns_cfg;
static struct dns_result dns_res;
static unsigned char	 dns_query[DNS_MAX_QUERY];
static unsigned char	 dns_packet[DNS_MAX_PACKET];

static unsigned short dns_get16(const unsigned char* p) {
	return (unsigned short)(((unsigned short)p[0] << 8) | (unsigned short)p[1]);
}

static void dns_put16(unsigned char* p, unsigned short v) {
	p[0] = (unsigned char)(v >> 8);
	p[1] = (unsigned char)(v & 0xff);
}

static void dns_add_search(struct dns_config* cfg, const char* name) {
	size_t len;

	if(cfg->search_count >= DNS_MAX_SEARCH) return;

	len = strlen(name);
	while(len > 0 && name[len - 1] == '.') len--;

	if(len == 0 || len >= DNS_NAME_MAX) return;

	memcpy(cfg->search[cfg->search_count], name, len);
	cfg->search[cfg->search_count][len] = '\0';
	cfg->search_count++;
}

static void dns_load_config(struct dns_config* cfg) {
	FILE* fp;
	char  line[256];

	memset(cfg, 0, sizeof(*cfg));

	fp = fopen("/etc/resolv.conf", "r");
	if(fp != NULL) {
		while(fgets(line, sizeof(line), fp) != NULL) {
			char* comment;
			char* hash;
			char* semi;
			char* tok;

			hash = strchr(line, '#');
			semi = strchr(line, ';');

			comment = NULL;
			if(hash != NULL) comment = (char*)hash;
			if(semi != NULL && (comment == NULL || semi < comment)) comment = semi;
			if(comment != NULL) *comment = '\0';

			tok = strtok(line, " \t\r\n");
			if(tok == NULL) continue;

			if(strcasecmp(tok, "nameserver") == 0) {
				struct in_addr addr;

				tok = strtok(NULL, " \t\r\n");
				if(tok != NULL && inet_aton(tok, &addr) && cfg->ns_count < DNS_MAX_SERVERS)
					cfg->ns[cfg->ns_count++] = addr;
			} else if(strcasecmp(tok, "domain") == 0) {
				tok = strtok(NULL, " \t\r\n");
				if(tok != NULL) {
					cfg->search_count = 0;
					dns_add_search(cfg, tok);
				}
			} else if(strcasecmp(tok, "search") == 0) {
				cfg->search_count = 0;
				while((tok = strtok(NULL, " \t\r\n")) != NULL) dns_add_search(cfg, tok);
			}
		}

		fclose(fp);
	}

	if(cfg->ns_count == 0) {
		/* QEMU user networking DNS server. */
		inet_aton("10.0.2.3", &cfg->ns[0]);
		cfg->ns_count = 1;
	}
}

static int dns_encode_name(const char* name, unsigned char* out, size_t outlen, size_t* used) {
	size_t len;
	size_t in     = 0;
	size_t outpos = 0;

	len = strlen(name);
	if(len == 0) return -1;

	if(name[len - 1] == '.') len--;

	if(len == 0) {
		if(outlen < 1) return -1;
		out[0] = 0;
		*used  = 1;
		return 0;
	}

	while(in < len) {
		size_t start = in;
		size_t label_len;

		while(in < len && name[in] != '.') in++;

		label_len = in - start;
		if(label_len == 0 || label_len > 63) return -1;

		if(outpos + 1 + label_len + 1 > 255) return -1;
		if(outpos + 1 + label_len + 1 > outlen) return -1;

		out[outpos++] = (unsigned char)label_len;
		memcpy(out + outpos, name + start, label_len);
		outpos += label_len;

		if(in < len) {
			in++;
			if(in == len) return -1;
		}
	}

	if(outpos + 1 > outlen) return -1;
	out[outpos++] = 0;

	*used = outpos;

	return 0;
}

static unsigned short dns_next_id(void) {
	static unsigned int seq;

	seq = seq * 1103515245U + 12345U;

	return (unsigned short)(seq ^ ((unsigned int)getpid() << 8) ^ (unsigned int)time(NULL));
}

static int dns_build_query(const char* name, unsigned short type, unsigned short id,
			   unsigned char* buf, size_t buflen, size_t* qlen) {
	size_t namelen;
	size_t off;

	if(buflen < 12) return -1;

	memset(buf, 0, 12);
	dns_put16(buf + 0, id);
	dns_put16(buf + 2, 0x0100);
	dns_put16(buf + 4, 1);

	if(dns_encode_name(name, buf + 12, buflen - 12, &namelen) != 0) return -1;

	off = 12 + namelen;
	if(off + 4 > buflen) return -1;

	dns_put16(buf + off, type);
	dns_put16(buf + off + 2, DNS_CLASS_IN);
	off += 4;

	*qlen = off;

	return 0;
}

static int dns_skip_name(const unsigned char* msg, size_t len, size_t off, size_t* next) {
	int loops = 0;

	while(off < len) {
		unsigned char c = msg[off];

		if(c == 0) {
			*next = off + 1;
			return 0;
		}

		if((c & 0xC0) == 0xC0) {
			if(off + 1 >= len) return -1;
			*next = off + 2;
			return 0;
		}

		if(c & 0xC0) return -1;
		if(off + 1 + (size_t)c > len) return -1;

		off += 1 + (size_t)c;

		if(++loops > 128) return -1;
	}

	return -1;
}

static int dns_read_name(const unsigned char* msg, size_t len, size_t off, char* out, size_t outlen,
			 size_t* next) {
	size_t outpos	  = 0;
	size_t return_off = 0;
	int    jumped	  = 0;
	int    jumps	  = 0;

	if(outlen == 0) return -1;

	out[0] = '\0';

	for(;;) {
		unsigned char c;

		if(off >= len) return -1;
		c = msg[off];

		if(c == 0) {
			if(!jumped) return_off = off + 1;
			out[outpos] = '\0';
			if(next != NULL) *next = return_off;
			return 0;
		}

		if((c & 0xC0) == 0xC0) {
			size_t ptr;

			if(off + 1 >= len) return -1;
			ptr = ((size_t)(c & 0x3F) << 8) | (size_t)msg[off + 1];
			if(ptr >= len) return -1;

			if(!jumped) {
				return_off = off + 2;
				jumped	   = 1;
			}

			off = ptr;

			if(++jumps > 32) return -1;
			continue;
		}

		if(c & 0xC0) return -1;

		{
			size_t label_len = (size_t)c;

			if(off + 1 + label_len > len) return -1;

			if(outpos > 0) {
				if(outpos + 1 >= outlen) return -1;
				out[outpos++] = '.';
			}

			if(outpos + label_len >= outlen) return -1;

			memcpy(out + outpos, msg + off + 1, label_len);
			outpos += label_len;
			off += 1 + label_len;

			if(++jumps > 128) return -1;
		}
	}
}

static int dns_parse_response(const unsigned char* msg, size_t len, unsigned short id, int want_type,
			      struct dns_result* res) {
	unsigned short flags;
	unsigned short qdcount;
	unsigned short ancount;
	size_t	       off = 12;
	int	       i;

	memset(res, 0, sizeof(*res));

	if(len < 12) return -1;
	if(dns_get16(msg) != id) return -1;

	flags = dns_get16(msg + 2);

	if((flags & 0x8000) == 0) return -1;
	if(((flags >> 11) & 0x0F) != 0) return -1;

	res->rcode = flags & 0x000F;

	qdcount = dns_get16(msg + 4);
	ancount = dns_get16(msg + 6);

	for(i = 0; i < (int)qdcount; i++) {
		size_t next;

		if(dns_skip_name(msg, len, off, &next) != 0) return -1;
		off = next;
		if(off + 4 > len) return -1;
		off += 4;
	}

	for(i = 0; i < (int)ancount; i++) {
		size_t	       next;
		unsigned short type;
		unsigned short cls;
		unsigned short rdlen;

		if(dns_skip_name(msg, len, off, &next) != 0) return -1;
		off = next;

		if(off + 10 > len) return -1;

		type  = dns_get16(msg + off);
		cls   = dns_get16(msg + off + 2);
		rdlen = dns_get16(msg + off + 8);
		off += 10;

		if(off + rdlen > len) return -1;

		if(cls == DNS_CLASS_IN) {
			if(type == DNS_TYPE_A && want_type == DNS_TYPE_A && rdlen == 4) {
				if(res->addr_count < DNS_MAX_ADDRS) {
					memcpy(&res->addrs[res->addr_count], msg + off, 4);
					res->addr_count++;
				}
			} else if(type == DNS_TYPE_PTR && want_type == DNS_TYPE_PTR && rdlen > 0) {
				if(!res->has_ptr) {
					size_t n2;

					if(dns_read_name(msg, len, off, res->ptr, sizeof(res->ptr), &n2) == 0)
						res->has_ptr = 1;
				}
			} else if(type == DNS_TYPE_CNAME && rdlen > 0) {
				if(!res->has_cname) {
					size_t n2;

					if(dns_read_name(msg, len, off, res->cname, sizeof(res->cname), &n2) == 0)
						res->has_cname = 1;
				}
			}
		}

		off += rdlen;
	}

	if(flags & 0x0200) return -2;

	return 0;
}

static int dns_query_server(const struct in_addr* server, const unsigned char* query, size_t qlen,
			    unsigned short id, int want_type, struct dns_result* res) {
	struct sockaddr_in dst;
	int		   fd;
	int		   attempt;

	fd = socket(AF_INET, SOCK_DGRAM, 0);
	if(fd < 0) return TRY_AGAIN;
	if(fd >= FD_SETSIZE) {
		close(fd);
		return NO_RECOVERY;
	}

	memset(&dst, 0, sizeof(dst));
	dst.sin_len    = sizeof(dst);
	dst.sin_family = AF_INET;
	dst.sin_port   = htons(DNS_PORT);
	dst.sin_addr   = *server;

	for(attempt = 0; attempt < DNS_RETRIES; attempt++) {
		struct timeval start;

		if(sendto(fd, query, qlen, 0, (struct sockaddr*)&dst, sizeof(dst)) != (ssize_t)qlen) continue;

		gettimeofday(&start, NULL);

		for(;;) {
			struct timeval now;
			struct timeval tv;
			fd_set	       rfds;
			long	       elapsed;
			long	       remain;
			int	       n;

			gettimeofday(&now, NULL);

			elapsed = (long)(now.tv_sec - start.tv_sec) * 1000L +
				  (long)(now.tv_usec - start.tv_usec) / 1000L;

			if(elapsed >= DNS_TIMEOUT_MS) break;

			remain = DNS_TIMEOUT_MS - elapsed;
			if(remain <= 0) break;

			tv.tv_sec  = remain / 1000;
			tv.tv_usec = (remain % 1000) * 1000;

			FD_ZERO(&rfds);
			FD_SET(fd, &rfds);

			n = select(fd + 1, &rfds, NULL, NULL, &tv);
			if(n == 0) break;
			if(n < 0) {
				if(errno == EINTR) continue;
				break;
			}

			if(FD_ISSET(fd, &rfds)) {
				struct sockaddr_in from;
				socklen_t	   fromlen = sizeof(from);
				ssize_t		   rlen;

				rlen = recvfrom(fd, dns_packet, sizeof(dns_packet), 0,
						(struct sockaddr*)&from, &fromlen);
				if(rlen < 0) {
					if(errno == EINTR) continue;
					break;
				}

				if(from.sin_family != AF_INET || from.sin_port != htons(DNS_PORT) ||
				   from.sin_addr.s_addr != server->s_addr)
					continue;

				if(rlen >= 2 && dns_get16(dns_packet) == id) {
					int pr = dns_parse_response(dns_packet, (size_t)rlen, id, want_type, res);

					if(pr == 0) {
						close(fd);
						return 0;
					}
					break;
				}
			}
		}
	}

	close(fd);

	return TRY_AGAIN;
}

static int dns_query_name(const char* name, int want_type, struct dns_result* res) {
	unsigned short id;
	size_t	       qlen;
	int	       i;
	int	       last = TRY_AGAIN;

	id = dns_next_id();

	if(dns_build_query(name, (unsigned short)want_type, id, dns_query, sizeof(dns_query), &qlen) != 0)
		return NO_RECOVERY;

	for(i = 0; i < dns_cfg.ns_count; i++) {
		int err;

		err = dns_query_server(&dns_cfg.ns[i], dns_query, qlen, id, want_type, res);
		if(err != 0) {
			last = err;
			continue;
		}

		if(res->rcode == 0) return 0;
		if(res->rcode == 3) return HOST_NOT_FOUND;
		if(res->rcode == 2) {
			last = TRY_AGAIN;
			continue;
		}

		last = NO_RECOVERY;
	}

	return last;
}

static int dns_resolve_absolute(const char* name, struct in_addr* addrs, int max_addrs, int* addr_count,
				char* canon, size_t canon_len, int depth) {
	int err;
	int i;
	int count;

	if(depth > 4) return NO_RECOVERY;

	err = dns_query_name(name, DNS_TYPE_A, &dns_res);
	if(err != 0) return err;

	if(dns_res.addr_count > 0) {
		count = dns_res.addr_count;
		if(count > max_addrs) count = max_addrs;

		for(i = 0; i < count; i++) addrs[i] = dns_res.addrs[i];

		*addr_count = count;

		if(canon != NULL && canon_len > 0) {
			const char* src = dns_res.has_cname ? dns_res.cname : name;

			strncpy(canon, src, canon_len - 1);
			canon[canon_len - 1] = '\0';
		}

		return 0;
	}

	if(dns_res.has_cname) {
		char cname[DNS_NAME_MAX];

		strncpy(cname, dns_res.cname, sizeof(cname) - 1);
		cname[sizeof(cname) - 1] = '\0';

		return dns_resolve_absolute(cname, addrs, max_addrs, addr_count, canon, canon_len, depth + 1);
	}

	return NO_DATA;
}

int dns_resolve_name(const char* name, struct in_addr* addrs, int max_addrs, int* addr_count, char* canon,
		     size_t canon_len) {
	char   base[DNS_NAME_MAX];
	char   candidate[DNS_NAME_MAX];
	size_t len;
	int    absolute = 0;
	int    has_dot;
	int    i;
	int    err;
	int    last;

	if(name == NULL || *name == '\0' || addrs == NULL || addr_count == NULL || max_addrs <= 0)
		return NO_RECOVERY;

	len = strlen(name);
	if(len >= sizeof(base)) return NO_RECOVERY;

	memcpy(base, name, len + 1);

	if(len > 0 && base[len - 1] == '.') {
		base[len - 1] = '\0';
		if(base[0] == '\0') return NO_RECOVERY;
		absolute = 1;
	}

	if(absolute) return dns_resolve_absolute(base, addrs, max_addrs, addr_count, canon, canon_len, 0);

	has_dot = strchr(base, '.') != NULL;

	dns_load_config(&dns_cfg);

	if(has_dot) {
		err = dns_resolve_absolute(base, addrs, max_addrs, addr_count, canon, canon_len, 0);
		if(err == 0) return 0;
		if(err != HOST_NOT_FOUND && err != NO_DATA) return err;
		last = err;
	} else {
		last = HOST_NOT_FOUND;
	}

	for(i = 0; i < dns_cfg.search_count; i++) {
		if(snprintf(candidate, sizeof(candidate), "%s.%s", base, dns_cfg.search[i]) >=
		   (int)sizeof(candidate))
			continue;

		err = dns_resolve_absolute(candidate, addrs, max_addrs, addr_count, canon, canon_len, 0);
		if(err == 0) return 0;
		if(err != HOST_NOT_FOUND && err != NO_DATA && err != TRY_AGAIN) return err;
		last = err;
	}

	if(has_dot) return last;

	err = dns_resolve_absolute(base, addrs, max_addrs, addr_count, canon, canon_len, 0);
	if(err == 0) return 0;

	return err;
}

int dns_resolve_addr(const struct in_addr* addr, char* name, size_t name_len) {
	unsigned char* p;
	char	       rev[DNS_NAME_MAX];
	int	       err;

	if(addr == NULL || name == NULL || name_len == 0) return NO_RECOVERY;

	p = (unsigned char*)&addr->s_addr;

	if(snprintf(rev, sizeof(rev), "%u.%u.%u.%u.in-addr.arpa", p[3], p[2], p[1], p[0]) >=
	   (int)sizeof(rev))
		return NO_RECOVERY;

	dns_load_config(&dns_cfg);

	err = dns_query_name(rev, DNS_TYPE_PTR, &dns_res);
	if(err != 0) return err;
	if(!dns_res.has_ptr) return NO_DATA;

	strncpy(name, dns_res.ptr, name_len - 1);
	name[name_len - 1] = '\0';

	return 0;
}
