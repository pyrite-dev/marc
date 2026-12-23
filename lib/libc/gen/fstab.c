#include <fstab.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FSTAB_FIELDS 6
#define FSTAB_LINE   1024

static FILE*	    fstab_fp;
static char	    fstab_line[FSTAB_LINE];
static struct fstab fstab_entry;

static char* fstab_field(char** line) {
	char* p = *line;
	char* start;

	while(*p == ' ' || *p == '\t') p++;
	if(*p == '\0' || *p == '\n' || *p == '#') {
		*line = p;
		return NULL;
	}

	start = p;
	while(*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n') p++;
	if(*p != '\0') *p++ = '\0';

	*line = p;

	return start;
}

static struct fstab* fstab_parse(char* line) {
	char* fields[FSTAB_FIELDS];
	char* p = line;
	int   n = 0;
	int   i;

	while(n < FSTAB_FIELDS && (fields[n] = fstab_field(&p)) != NULL) n++;

	if(n < 2) return NULL;

	fstab_entry.fs_spec    = fields[0];
	fstab_entry.fs_file    = fields[1];
	fstab_entry.fs_vfstype = n > 2 ? fields[2] : "unknown";
	fstab_entry.fs_mntops  = n > 3 ? fields[3] : "rw";
	fstab_entry.fs_freq    = n > 4 ? atoi(fields[4]) : 0;
	fstab_entry.fs_passno  = n > 5 ? atoi(fields[5]) : 0;
	fstab_entry.fs_type    = NULL;

	for(i = 0; i < 4; i++) {
		static const char* types[] = {FSTAB_RW, FSTAB_RO, FSTAB_SW, FSTAB_XX};

		if(strstr(fstab_entry.fs_mntops, types[i]) != NULL) {
			fstab_entry.fs_type = types[i];
			break;
		}
	}

	return &fstab_entry;
}

int setfsent(void) {
	if(fstab_fp != NULL) rewind(fstab_fp);
	else
		fstab_fp = fopen(FSTAB_PATH, "r");

	return fstab_fp != NULL;
}

int endfsent(void) {
	if(fstab_fp != NULL) {
		fclose(fstab_fp);
		fstab_fp = NULL;
	}

	return 0;
}

struct fstab* getfsent(void) {
	char* line;

	if(fstab_fp == NULL && !setfsent()) return NULL;

	while((line = fgets(fstab_line, sizeof(fstab_line), fstab_fp)) != NULL) {
		struct fstab* fs = fstab_parse(line);

		if(fs != NULL) return fs;
	}

	return NULL;
}

struct fstab* getfsfile(const char* file) {
	struct fstab* fs;

	setfsent();
	while((fs = getfsent()) != NULL) {
		if(strcmp(fs->fs_file, file) == 0) return fs;
	}

	return NULL;
}

struct fstab* getfsspec(const char* spec) {
	struct fstab* fs;

	setfsent();
	while((fs = getfsent()) != NULL) {
		if(strcmp(fs->fs_spec, spec) == 0) return fs;
	}

	return NULL;
}
