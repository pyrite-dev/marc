#ifndef DMA_COMPAT_H
#define DMA_COMPAT_H

#include <sys/types.h>
#include <setjmp.h>

/* sys/queue.h subset (BSD semantics) */
#define SLIST_ENTRY(type) \
	struct { \
		struct type* sle_next; \
	}
#define SLIST_HEAD(name, type) \
	struct name { \
		struct type* slh_first; \
	}
#define SLIST_HEAD_INITIALIZER(head) {NULL}
#define SLIST_FIRST(head)	     ((head)->slh_first)
#define SLIST_NEXT(elm, field)	     ((elm)->field.sle_next)
#define SLIST_INSERT_HEAD(head, elm, field) \
	do { \
		(elm)->field.sle_next = (head)->slh_first; \
		(head)->slh_first     = (elm); \
	} while(0)
#define SLIST_FOREACH(var, head, field) \
	for((var) = SLIST_FIRST(head); (var); (var) = SLIST_NEXT(var, field))

#define LIST_ENTRY(type) \
	struct { \
		struct type*  le_next; \
		struct type** le_prev; \
	}
#define LIST_HEAD(name, type) \
	struct name { \
		struct type* lh_first; \
	}
#define LIST_HEAD_INITIALIZER(head) {NULL}
#define LIST_FIRST(head)	    ((head)->lh_first)
#define LIST_NEXT(elm, field)	    ((elm)->field.le_next)
#define LIST_EMPTY(head)	    (LIST_FIRST(head) == NULL)
#define LIST_INIT(head) \
	do { \
		LIST_FIRST(head) = NULL; \
	} while(0)
#define LIST_INSERT_HEAD(head, elm, field) \
	do { \
		if(((elm)->field.le_next = (head)->lh_first) != NULL) \
			(head)->lh_first->field.le_prev = &(elm)->field.le_next; \
		(head)->lh_first     = (elm); \
		(elm)->field.le_prev = &(head)->lh_first; \
	} while(0)
#define LIST_INSERT_AFTER(listelm, elm, field) \
	do { \
		if(((elm)->field.le_next = (listelm)->field.le_next) != NULL) \
			(elm)->field.le_next->field.le_prev = &(elm)->field.le_next; \
		(listelm)->field.le_next = (elm); \
		(elm)->field.le_prev	 = &(listelm)->field.le_next; \
	} while(0)
#define LIST_REMOVE(elm, field) \
	do { \
		if((elm)->field.le_next != NULL) \
			(elm)->field.le_next->field.le_prev = (elm)->field.le_prev; \
		*(elm)->field.le_prev = (elm)->field.le_next; \
	} while(0)
#define LIST_FOREACH(var, head, field) \
	for((var) = LIST_FIRST(head); (var); (var) = LIST_NEXT(var, field))

/* sysexits.h */
#define EX_OK	       0
#define EX_USAGE       64
#define EX_DATAERR     65
#define EX_NOINPUT     66
#define EX_NOUSER      67
#define EX_NOHOST      68
#define EX_UNAVAILABLE 69
#define EX_SOFTWARE    70
#define EX_OSERR       71
#define EX_OSFILE      72
#define EX_CANTCREAT   73
#define EX_IOERR       74
#define EX_TEMPFAIL    75
#define EX_PROTOCOL    76
#define EX_NOPERM      77
#define EX_CONFIG      78

#ifndef PRIxMAX
#define PRIxMAX "llx"
#endif
#ifndef PRIxPTR
#define PRIxPTR "lx"
#endif
#ifndef INET6_ADDRSTRLEN
#define INET6_ADDRSTRLEN 46
#endif

struct sockaddr_storage {
	unsigned char ss_len;
	unsigned char ss_family;
	char	      ss_data[126];
};

/* sigsetjmp: mask handled by unblocking SIGALRM in the handler */
typedef jmp_buf sigjmp_buf;
#define sigsetjmp(env, savesigs) setjmp(env)
#define siglongjmp(env, val)	 longjmp(env, val)

char*	    basename(char*);
const char* getprogname(void);
int	    read_aliases(void);

#endif
