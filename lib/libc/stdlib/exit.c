#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

struct exit_entry {
	void (*cxa)(void*);
	void* arg;
	void* dso;
	void (*plain)(void);
};

static struct exit_entry* entries;
static size_t		  count;
static size_t		  cap;
static int		  exiting;
static int		  finalizing;

static int add_exit_entry(void (*cxa)(void*), void* arg, void* dso, void (*plain)(void)) {
	if(exiting) return -1;
	if(count == cap) {
		size_t		   ncap = cap ? cap * 2 : 32;
		struct exit_entry* n;
		if(ncap < cap || ncap > (size_t)-1 / sizeof(*n)) return -1;
		n = realloc(entries, ncap * sizeof(*n));
		if(n == NULL) return -1;
		entries = n;
		cap	= ncap;
	}
	entries[count].cxa   = cxa;
	entries[count].arg   = arg;
	entries[count].dso   = dso;
	entries[count].plain = plain;
	count++;
	return 0;
}

int atexit(void (*fn)(void)) {
	if(fn == NULL) return -1;
	return add_exit_entry(NULL, NULL, NULL, fn);
}

int __cxa_atexit(void (*fn)(void*), void* arg, void* dso) {
	if(fn == NULL) return -1;
	return add_exit_entry(fn, arg, dso, NULL);
}

void __cxa_finalize(void* dso) {
	size_t i;
	size_t n;

	if(entries == NULL) return;
	finalizing++;
	n = count;
	for(i = n; i > 0; i--) {
		struct exit_entry* e = &entries[i - 1];
		void (*cxa)(void*)   = e->cxa;
		void* arg	     = e->arg;
		void (*plain)(void)  = e->plain;

		if(cxa == NULL && plain == NULL) continue;
		if(dso != NULL && e->dso != dso) continue;

		e->cxa	 = NULL;
		e->arg	 = NULL;
		e->dso	 = NULL;
		e->plain = NULL;

		if(cxa != NULL) cxa(arg);
		else if(plain != NULL)
			plain();
	}
	finalizing--;

	if(finalizing == 0) {
		size_t j = 0;
		for(i = 0; i < count; i++) {
			if(entries[i].cxa != NULL || entries[i].plain != NULL) {
				if(j != i) entries[j] = entries[i];
				j++;
			}
		}
		count = j;
	}
}

void exit(int status) {
	if(!exiting) {
		exiting = 1;
		__cxa_finalize(NULL);
	}

	fflush(NULL);
	_exit(status);

	while(1);
}
