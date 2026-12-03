#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/syscall.h>

/* K&R 8.7, Page 149 - 153. except it uses _halloc instead of sbrk */

void* _halloc(long size);

typedef union header Header;
typedef union align  Align;

union align {
	size_t a;
	long   b;
	double c;
};

union header {
	struct {
		Header*	     ptr; /* next block */
		unsigned int size;
	} s;
	Align align;
};

static Header  base;
static Header* freep = NULL;

#define MINCORE 4096

static void ufree(void* ptr);

static Header* morecore(unsigned nu) {
	char*	cp;
	Header* up;
	long	bytes;

	if(nu < MINCORE / sizeof(Header)) nu = MINCORE / sizeof(Header);

	bytes = (long)(nu * sizeof(Header));

	cp = _halloc(bytes);
	if(cp == NULL) return NULL;

	up = (Header*)cp;

	up->s.size = (unsigned)((bytes + HALLOC_UNIT - 1) / HALLOC_UNIT) * (HALLOC_UNIT / sizeof(Header));
	ufree((void*)(up + 1));

	return freep;
}

static void* umalloc(size_t size) {
	Header*	     p;
	Header*	     prevp;
	unsigned int nunits;

	nunits = (unsigned int)((size + sizeof(Header) - 1) / sizeof(Header)) + 1;

	if((prevp = freep) == NULL) {
		base.s.ptr  = &base;
		base.s.size = 0;
		freep = prevp = &base;
	}

	for(p = prevp->s.ptr;; prevp = p, p = p->s.ptr) {
		if(p->s.size >= nunits) {
			if(p->s.size == nunits) {
				prevp->s.ptr = p->s.ptr;
			} else {
				p->s.size -= nunits;
				p += p->s.size;
				p->s.size = nunits;
			}

			freep = prevp;

			return (void*)(p + 1);
		}

		if(p == freep) {
			if((p = morecore(nunits)) == NULL) return NULL;
		}
	}
}

static void ufree(void* ptr) {
	Header* bp;
	Header* p;

	if(ptr == NULL) return;

	bp = (Header*)ptr - 1;

	for(p = freep; !(bp > p && bp < p->s.ptr); p = p->s.ptr) {
		if(p >= p->s.ptr && (bp > p || bp < p->s.ptr)) break;
	}

	if(bp + bp->s.size == p->s.ptr) {
		bp->s.size += p->s.ptr->s.size;
		bp->s.ptr = p->s.ptr->s.ptr;
	} else {
		bp->s.ptr = p->s.ptr;
	}

	if(p + p->s.size == bp) {
		p->s.size += bp->s.size;
		p->s.ptr = bp->s.ptr;
	} else {
		p->s.ptr = bp;
	}

	freep = p;
}

static void* urealloc(void* ptr, size_t size) {
	Header*	     hp;
	unsigned int nunits;
	size_t	     oldbytes;
	void*	     newp;

	if(ptr == NULL) return umalloc(size);

	if(size == 0) {
		ufree(ptr);
		return NULL;
	}

	hp     = (Header*)ptr - 1;
	nunits = (unsigned int)((size + sizeof(Header) - 1) / sizeof(Header)) + 1;

	if(nunits <= hp->s.size) return ptr;

	newp = umalloc(size);
	if(newp == NULL) return NULL;

	oldbytes = (hp->s.size - 1) * sizeof(Header);
	memcpy(newp, ptr, oldbytes < size ? oldbytes : size);
	ufree(ptr);

	return newp;
}

void _heap_init(void) {
	libc_malloc  = umalloc;
	libc_free    = ufree;
	libc_realloc = urealloc;
}
