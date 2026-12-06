#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE*	     pw_file;
static int	     pw_stayopen;
static char	     pw_line[512];
static struct passwd pw_entry;

static int pw_openfile(void) {
	if(pw_file == NULL) {
		pw_file = fopen(_PATH_PASSWD, "r");
		if(pw_file == NULL) return 0;
	}

	return 1;
}

static struct passwd* pw_parse(void) {
	char* fields[7];
	char* start;
	char* p;
	int   nf = 0;

	start = pw_line;

	for(p = pw_line;; p++) {
		char ch = *p;

		if(ch == ':' || ch == '\n' || ch == 0) {
			if(nf < 7) fields[nf] = start;

			nf++;
			*p = 0;

			if(ch != ':') break;

			start = p + 1;
		}
	}

	if(nf < 7) return NULL;

	pw_entry.pw_name   = fields[0];
	pw_entry.pw_passwd = fields[1];
	pw_entry.pw_uid	   = atoi(fields[2]);
	pw_entry.pw_gid	   = atoi(fields[3]);
	pw_entry.pw_change = 0;
	pw_entry.pw_class  = "";
	pw_entry.pw_gecos  = fields[4];
	pw_entry.pw_dir	   = fields[5];
	pw_entry.pw_shell  = fields[6];
	pw_entry.pw_expire = 0;

	return &pw_entry;
}

struct passwd* getpwent(void) {
	if(!pw_openfile()) return NULL;

	while(fgets(pw_line, sizeof(pw_line), pw_file) != NULL) {
		if(pw_parse() != NULL) return &pw_entry;
	}

	return NULL;
}

struct passwd* getpwuid(uid_t uid) {
	struct passwd* pw;
	struct passwd* found = NULL;

	if(!pw_openfile()) return NULL;

	rewind(pw_file);

	while((pw = getpwent()) != NULL) {
		if(pw->pw_uid == uid) {
			found = pw;
			break;
		}
	}

	if(!pw_stayopen) endpwent();

	return found;
}

struct passwd* getpwnam(const char* name) {
	struct passwd* pw;
	struct passwd* found = NULL;

	if(!pw_openfile()) return NULL;

	rewind(pw_file);

	while((pw = getpwent()) != NULL) {
		if(strcmp(pw->pw_name, name) == 0) {
			found = pw;
			break;
		}
	}

	if(!pw_stayopen) endpwent();

	return found;
}

int setpassent(int stayopen) {
	if(!pw_openfile()) return 0;

	rewind(pw_file);
	pw_stayopen = stayopen;

	return 1;
}

void setpwent(void) {
	if(pw_openfile()) rewind(pw_file);
}

void endpwent(void) {
	if(pw_file != NULL) {
		fclose(pw_file);
		pw_file = NULL;
	}

	pw_stayopen = 0;
}
