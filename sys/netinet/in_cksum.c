#include <sys/types.h>
#include <sys/mbuf.h>
#include <netinet/in.h>
#include "ip_var.h"

static unsigned int cksum_add(unsigned int sum, const unsigned char* p, int len, int* odd) {
	int i = 0;

	if(*odd && len > 0) {
		sum += p[0];
		i++;
		len--;
		*odd = 0;
	}
	while(len > 1) {
		sum += (unsigned int)((p[i] << 8) | p[i + 1]);
		i += 2;
		len -= 2;
	}
	if(len == 1) {
		sum += (unsigned int)(p[i] << 8);
		*odd = 1;
	}
	return sum;
}

static unsigned short cksum_fold(unsigned int sum) {
	while(sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
	return (unsigned short)(~sum & 0xffff);
}

static unsigned int cksum_chain(struct mbuf* m, int len, unsigned int sum) {
	int odd = 0;

	for(; m != NULL && len > 0; m = m->m_next) {
		int seg = m->m_len;

		if(seg > len) seg = len;
		sum = cksum_add(sum, (const unsigned char*)m->m_data, seg, &odd);
		len -= seg;
	}
	return sum;
}

unsigned short in_cksum(struct mbuf* m, int len) {
	return cksum_fold(cksum_chain(m, len, 0));
}

unsigned short in_cksum_pseudo(struct mbuf* m, int len, u_int32_t src, u_int32_t dst, int proto) {
	unsigned char pseudo[12];
	unsigned int  sum;
	int	      odd = 0;

	pseudo[0]  = (src >> 24) & 0xff;
	pseudo[1]  = (src >> 16) & 0xff;
	pseudo[2]  = (src >> 8) & 0xff;
	pseudo[3]  = src & 0xff;
	pseudo[4]  = (dst >> 24) & 0xff;
	pseudo[5]  = (dst >> 16) & 0xff;
	pseudo[6]  = (dst >> 8) & 0xff;
	pseudo[7]  = dst & 0xff;
	pseudo[8]  = 0;
	pseudo[9]  = (unsigned char)proto;
	pseudo[10] = (len >> 8) & 0xff;
	pseudo[11] = len & 0xff;

	sum = cksum_add(0, pseudo, 12, &odd);
	sum = cksum_chain(m, len, sum);
	return cksum_fold(sum);
}
