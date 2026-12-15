#ifndef __NETINET_IP_VAR_H__
#define __NETINET_IP_VAR_H__

#include <netinet/in.h>
#include <netinet/in_systm.h>

struct ipstat {
	u_long ips_total;
	u_long ips_badsum;
	u_long ips_tooshort;
	u_long ips_toosmall;
	u_long ips_badhlen;
	u_long ips_badlen;
	u_long ips_fragments;
	u_long ips_fragdropped;
	u_long ips_fragtimeout;
	u_long ips_forward;
	u_long ips_cantforward;
	u_long ips_redirectsent;
	u_long ips_noproto;
	u_long ips_delivered;
};

#endif
