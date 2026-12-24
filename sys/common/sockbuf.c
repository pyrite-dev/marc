#include <sys/socketvar.h>
#include <sys/mbuf.h>

#include <stddef.h>
#include <string.h>

static u_int sb_data_len(struct mbuf* m) {
	u_int len = 0;

	for(; m != NULL; m = m->m_next) {
		if(m->m_type == MT_DATA) len += (u_int)m->m_len;
	}

	return len;
}

static u_int sb_chain_bytes(struct mbuf* m) {
	u_int bytes = 0;

	for(; m != NULL; m = m->m_next) {
		bytes += MSIZE;
		if(m->m_flags & M_EXT) bytes += m->m_ext.ext_size;
	}

	return bytes;
}

void sbreserve(struct sockbuf* sb, u_int cc) {
	sb->sb_hiwat = cc;
	sb->sb_lowat = 1;
	sb->sb_mbmax = cc * 2;
}

void sbappend(struct sockbuf* sb, struct mbuf* m) {
	struct mbuf* tail;
	u_int	     len;

	if(m == NULL) return;

	len = sb_data_len(m);

	if(sb->sb_mb == NULL) {
		sb->sb_mb     = m;
		sb->sb_mbtail = m;
	} else {
		tail = sb->sb_mbtail;
		while(tail->m_next != NULL) tail = tail->m_next;

		while(m != NULL && m->m_type == MT_DATA && m->m_len <= M_TRAILINGSPACE(tail)) {
			struct mbuf* next = m->m_next;

			memcpy(tail->m_data + tail->m_len, m->m_data, (size_t)m->m_len);
			tail->m_len += m->m_len;
			m->m_next = NULL;
			m_free(m);
			m = next;
		}

		tail->m_next = m;
	}

	if(sb->sb_mb->m_flags & M_PKTHDR) sb->sb_mb->m_pkthdr.len = (int)sb_data_len(sb->sb_mb);

	sb->sb_cc += len;
	sb->sb_mbcnt = sb_chain_bytes(sb->sb_mb);
	{
		struct mbuf* rec;

		for(rec = sb->sb_mb->m_nextpkt; rec != NULL; rec = rec->m_nextpkt) sb->sb_mbcnt += sb_chain_bytes(rec);
	}
}

void sbappendrecord(struct sockbuf* sb, struct mbuf* m) {
	if(m == NULL) return;

	m->m_nextpkt = NULL;

	if(sb->sb_mbtail != NULL) {
		sb->sb_mbtail->m_nextpkt = m;
	} else {
		sb->sb_mb = m;
	}
	sb->sb_mbtail = m;

	sb->sb_cc += sb_data_len(m);
	sb->sb_mbcnt += sb_chain_bytes(m);
}

void sbdrop(struct sockbuf* sb, int len) {
	struct mbuf* m;
	struct mbuf* rec;

	while(len > 0 && sb->sb_mb != NULL) {
		m = sb->sb_mb;

		if(m->m_type == MT_DATA && m->m_len > len) {
			m->m_data += len;
			m->m_len -= len;
			sb->sb_cc -= (u_int)len;
			len = 0;
			break;
		}

		if(m->m_type == MT_DATA) {
			len -= m->m_len;
			sb->sb_cc -= (u_int)m->m_len;
		}

		sb->sb_mb = m->m_next != NULL ? m->m_next : m->m_nextpkt;
		if(m->m_next != NULL) m->m_next->m_nextpkt = m->m_nextpkt;
		if(sb->sb_mbtail == m) sb->sb_mbtail = sb->sb_mb;
		m->m_next    = NULL;
		m->m_nextpkt = NULL;
		m_free(m);
	}

	if(sb->sb_mb == NULL) {
		sb->sb_mbtail = NULL;
		sb->sb_cc     = 0;
	} else if(sb->sb_mb->m_flags & M_PKTHDR) {
		sb->sb_mb->m_pkthdr.len = (int)sb_data_len(sb->sb_mb);
	}

	sb->sb_mbcnt = 0;
	for(rec = sb->sb_mb; rec != NULL; rec = rec->m_nextpkt) sb->sb_mbcnt += sb_chain_bytes(rec);
}

struct mbuf* sbdetachrecord(struct sockbuf* sb) {
	struct mbuf* m = sb->sb_mb;

	if(m == NULL) return NULL;

	sb->sb_mb = m->m_nextpkt;
	if(sb->sb_mb == NULL) sb->sb_mbtail = NULL;
	m->m_nextpkt = NULL;

	sb->sb_cc -= sb_data_len(m);
	sb->sb_mbcnt -= sb_chain_bytes(m);

	return m;
}

void sbprependrecord(struct sockbuf* sb, struct mbuf* m) {
	if(m == NULL) return;

	m->m_nextpkt = sb->sb_mb;
	sb->sb_mb    = m;
	if(sb->sb_mbtail == NULL) sb->sb_mbtail = m;

	sb->sb_cc += sb_data_len(m);
	sb->sb_mbcnt += sb_chain_bytes(m);
}

void sbdroprecord(struct sockbuf* sb) {
	m_freem(sbdetachrecord(sb));
}

struct mbuf* sbdetach(struct sockbuf* sb) {
	struct mbuf* m = sb->sb_mb;

	sb->sb_mb     = NULL;
	sb->sb_mbtail = NULL;
	sb->sb_cc     = 0;
	sb->sb_mbcnt  = 0;

	return m;
}

void sbflush(struct sockbuf* sb) {
	struct mbuf* m = sbdetach(sb);

	while(m != NULL) {
		struct mbuf* next = m->m_nextpkt;

		m->m_nextpkt = NULL;
		m_freem(m);
		m = next;
	}
}
