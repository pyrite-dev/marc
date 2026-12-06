#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GR_MAXMEM 64

static FILE*	    gr_file;
static int	    gr_stayopen;
static char	    gr_line[512];
static struct group gr_entry;
static char*	    gr_members[GR_MAXMEM];

static int gr_openfile(void) {
	if(gr_file == NULL) {
		gr_file = fopen(_PATH_GROUP, "r");
		if(gr_file == NULL) return 0;
	}

	return 1;
}

static struct group* gr_parse(void) {
	char* fields[4];
	char* start;
	char* p;
	int   nf = 0;
	int   nmem;

	start = gr_line;

	for(p = gr_line;; p++) {
		char ch = *p;

		if(ch == ':' || ch == '\n' || ch == 0) {
			if(nf < 4) fields[nf] = start;

			nf++;
			*p = 0;

			if(ch != ':') break;

			start = p + 1;
		}
	}

	if(nf < 4) return NULL;

	gr_entry.gr_name   = fields[0];
	gr_entry.gr_passwd = fields[1];
	gr_entry.gr_gid	   = atoi(fields[2]);

	nmem = 0;

	if(fields[3][0] != 0) {
		start = fields[3];

		for(p = fields[3];; p++) {
			if(*p == ',' || *p == 0) {
				if(nmem < GR_MAXMEM - 1) gr_members[nmem++] = start;

				if(*p == 0) break;

				*p    = 0;
				start = p + 1;
			}
		}
	}

	gr_members[nmem] = NULL;
	gr_entry.gr_mem	 = gr_members;

	return &gr_entry;
}

struct group* getgrent(void) {
	if(!gr_openfile()) return NULL;

	while(fgets(gr_line, sizeof(gr_line), gr_file) != NULL) {
		if(gr_parse() != NULL) return &gr_entry;
	}

	return NULL;
}

struct group* getgrgid(gid_t gid) {
	struct group* gr;
	struct group* found = NULL;

	if(!gr_openfile()) return NULL;

	rewind(gr_file);

	while((gr = getgrent()) != NULL) {
		if(gr->gr_gid == gid) {
			found = gr;
			break;
		}
	}

	if(!gr_stayopen) endgrent();

	return found;
}

struct group* getgrnam(const char* name) {
	struct group* gr;
	struct group* found = NULL;

	if(!gr_openfile()) return NULL;

	rewind(gr_file);

	while((gr = getgrent()) != NULL) {
		if(strcmp(gr->gr_name, name) == 0) {
			found = gr;
			break;
		}
	}

	if(!gr_stayopen) endgrent();

	return found;
}

int setgroupent(int stayopen) {
	if(!gr_openfile()) return 0;

	rewind(gr_file);
	gr_stayopen = stayopen;

	return 1;
}

int setgrent(void) {
	if(!gr_openfile()) return 0;

	rewind(gr_file);

	return 1;
}

void endgrent(void) {
	if(gr_file != NULL) {
		fclose(gr_file);
		gr_file = NULL;
	}

	gr_stayopen = 0;
}
