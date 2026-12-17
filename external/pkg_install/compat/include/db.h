#ifndef _PKG_COMPAT_DB_H_
#define _PKG_COMPAT_DB_H_

#include <sys/types.h>
#include <stddef.h>

typedef struct {
	void*  data;
	size_t size;
} DBT;

typedef struct DB DB;

struct DB {
	int (*close)(DB*);
	int (*put)(DB*, DBT*, DBT*, unsigned int);
	int (*get)(DB*, DBT*, DBT*, unsigned int);
	int (*seq)(DB*, DBT*, DBT*, unsigned int);
	int (*del)(DB*, DBT*, unsigned int);
	void* internal;
};

typedef struct {
	unsigned long flags;
	unsigned long cachesize;
	unsigned long maxkeypage;
	unsigned long minkeypage;
	unsigned long psize;
	int (*compare)(const DBT*, const DBT*);
	void* prefix;
	int   lorder;
} BTREEINFO;

#define DB_BTREE      1
#define R_NOOVERWRITE 1
#define R_FIRST	      1
#define R_NEXT	      2

DB* dbopen(const char* file, int flags, int mode, int type, const void* info);

#endif
