#include <sys/mbuf.h>
#include <sys/panic.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct mbuf* m_get(int how, int type) {
	struct mbuf* m;

	(void)how;

	m = malloc(MSIZE);
	if(m == NULL) return NULL;

	m->m_next    = NULL;
	m->m_nextpkt = NULL;
	m->m_len     = 0;
	m->m_data    = m->m_dat;
	m->m_type    = type;
	m->m_flags   = 0;

	return m;
}

struct mbuf* m_gethdr(int how, int type) {
	struct mbuf* m;

	m = m_get(how, type);
	if(m == NULL) return NULL;

	m->m_flags	  = M_PKTHDR;
	m->m_data	  = m->m_pktdat;
	m->m_pkthdr.len	  = 0;
	m->m_pkthdr.rcvif = NULL;

	return m;
}

int m_clget(struct mbuf* m, int how) {
	char* buf;

	(void)how;

	if(m->m_flags & M_EXT) return 1;

	buf = malloc(MCLBYTES);
	if(buf == NULL) return 0;

	m->m_ext.ext_buf  = buf;
	m->m_ext.ext_size = MCLBYTES;
	m->m_ext.ext_free = NULL;
	m->m_ext.ext_arg  = NULL;
	m->m_data	  = buf;
	m->m_flags |= M_EXT;

	return 1;
}

struct mbuf* m_free(struct mbuf* m) {
	struct mbuf* next = m->m_next;

	if(m->m_flags & M_EXT) {
		if(m->m_ext.ext_free != NULL) {
			m->m_ext.ext_free(m->m_ext.ext_buf, m->m_ext.ext_size);
		} else {
			free(m->m_ext.ext_buf);
		}
	}

	free(m);

	return next;
}

void m_freem(struct mbuf* m) {
	while(m != NULL) m = m_free(m);
}

int m_length(struct mbuf* m) {
	int len = 0;

	for(; m != NULL; m = m->m_next) len += m->m_len;

	return len;
}

void m_adj(struct mbuf* m, int req_len) {
	struct mbuf* head = m;
	int	     len  = req_len;
	int	     count;

	if(m == NULL) return;

	if((head->m_flags & M_PKTHDR) && head->m_pkthdr.len > 0) {
		head->m_pkthdr.len -= len >= 0 ? len : -len;
		if(head->m_pkthdr.len < 0) head->m_pkthdr.len = 0;
	}

	if(len >= 0) {
		while(m != NULL && len > 0) {
			if(m->m_len <= len) {
				len -= m->m_len;
				m->m_len = 0;
				m	 = m->m_next;
			} else {
				m->m_len -= len;
				m->m_data += len;
				break;
			}
		}
	} else {
		/* trim from the tail; count total first */
		count = 0;
		{
			struct mbuf* n;

			for(n = m; n != NULL; n = n->m_next) count += n->m_len;
		}

		if(count + len <= 0) {
			for(; m != NULL; m = m->m_next) m->m_len = 0;
			return;
		}

		count += len; /* bytes to keep */
		for(; m != NULL; m = m->m_next) {
			if(m->m_len > count) {
				m->m_len = count;
				count	 = 0;
			} else {
				count -= m->m_len;
			}
		}
	}
}

struct mbuf* m_pullup(struct mbuf* m, int len) {
	struct mbuf* n;
	int	     count;
	int	     space;

	if(m == NULL) return NULL;
	if(m->m_len >= len) return m;
	if(m_length(m) < len) {
		m_freem(m);
		return NULL;
	}

	n = m_gethdr(M_DONTWAIT, m->m_type);
	if(n == NULL) {
		m_freem(m);
		return NULL;
	}

	if(m->m_flags & M_PKTHDR) n->m_pkthdr = m->m_pkthdr;

	space = MHLEN;
	if(len > space) {
		if(!m_clget(n, M_DONTWAIT)) {
			m_free(n);
			m_freem(m);
			return NULL;
		}
		space = MCLBYTES;
	}

	if(len > space) {
		m_freem(n);
		m_freem(m);
		return NULL;
	}

	count = 0;
	while(count < len) {
		int chunk = m->m_len;

		if(chunk > len - count) chunk = len - count;
		memcpy(n->m_data + count, m->m_data, (size_t)chunk);
		count += chunk;
		m->m_data += chunk;
		m->m_len -= chunk;
		if(m->m_len == 0) m = m_free(m);
	}

	n->m_len  = len;
	n->m_next = m;

	return n;
}

void m_copydata(struct mbuf* m, int off, int len, char* cp) {
	int count;

	while(off > 0) {
		if(m == NULL) panic("m_copydata: offset");
		if(off < m->m_len) break;
		off -= m->m_len;
		m = m->m_next;
	}

	while(len > 0) {
		if(m == NULL) panic("m_copydata: length");
		count = m->m_len - off;
		if(count > len) count = len;
		memcpy(cp, m->m_data + off, (size_t)count);
		cp += count;
		len -= count;
		off = 0;
		m   = m->m_next;
	}
}

void m_cat(struct mbuf* m, struct mbuf* n) {
	while(m->m_next != NULL) m = m->m_next;

	/* BSD does this */
	while(n != NULL && n->m_len <= M_TRAILINGSPACE(m) && !(n->m_flags & M_PKTHDR)) {
		struct mbuf* next = n->m_next;

		memcpy(m->m_data + m->m_len, n->m_data, (size_t)n->m_len);
		m->m_len += n->m_len;
		n->m_next = NULL;
		m_free(n);
		n = next;
	}

	m->m_next = n;
}
