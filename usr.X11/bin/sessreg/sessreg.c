/*
 * $XConsortium: sessreg.c,v 1.8 91/07/18 22:00:12 rws Exp $
 *
 * Copyright 1990 Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of M.I.T. not be used in advertising or
 * publicity pertaining to distribution of the software without specific,
 * written prior permission.  M.I.T. makes no representations about the
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * M.I.T. DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING ALL
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL M.I.T.
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Author:  Keith Packard, MIT X Consortium
 */

/*
 * sessreg
 *
 * simple wtmp/utmp frobber
 *
 * usage: sessreg [ -w <wtmp-file> ] [ -u <utmp-file> ]
 *		  [ -l <line> ] [ -h <host-name> ]
 *		  [ -s <slot-number> ] [ -x Xservers-file ]
 *		  [ -t <ttys-file> ]
 *	          [ -a ] [ -d ] user-name
 *
 * one of -a or -d must be specified
 */

#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <utmp.h>

#ifndef WTMP_FILE
#ifdef _PATH_WTMP
#define WTMP_FILE _PATH_WTMP
#else
#define WTMP_FILE "/var/log/wtmp"
#endif
#endif
#ifndef UTMP_FILE
#ifdef _PATH_UTMP
#define UTMP_FILE _PATH_UTMP
#else
#define UTMP_FILE "/var/run/utmp"
#endif
#endif
#ifndef SERVERS_FILE
#define SERVERS_FILE "/usr/X11/lib/X11/xdm/Xservers"
#endif
#ifndef TTYS_FILE
#define TTYS_FILE "/etc/ttys"
#endif

static void  usage(int x);
static char* getstring(char*** avp, int* flagp);
static void  syserr(int x, char* s);
static void  sysnerr(int x, char* s);
static void  set_utmp(struct utmp* u, char* line, char* user, char* host, long date, int addp);
static int   Xslot(char* ttys_file, char* servers_file, char* display_name);
static void  write_utmp(char* file, int slot, struct utmp* entry);

static int   wflag, uflag, lflag;
static char *wtmp_file, *utmp_file, *line;
static int   utmp_none, wtmp_none;
static int   hflag, sflag, xflag, tflag;
static char* host_name;
static int   slot_number;
static char *xservers_file, *ttys_file;
static char* user_name;
static int   aflag, dflag;
static char* program_name;

static void usage(int x) {
	if(x) {
		fprintf(stderr, "%s: usage %s {-a -d} [-w wtmp-file] [-u utmp-file]\n", program_name, program_name);
		fprintf(stderr, "             [-t ttys-file] [-l line-name] [-h host-name]\n");
		fprintf(stderr, "             [-s slot-number] [-x servers-file] user-name\n");
		exit(1);
	}
}

static char* getstring(char*** avp, int* flagp) {
	char** a = *avp;

	usage((*flagp)++);
	if(*++*a)
		return *a;
	++a;
	usage(!*a);
	*avp = a;
	return *a;
}

static void syserr(int x, char* s) {
	if(x == -1) {
		perror(s);
		exit(1);
	}
}

static void sysnerr(int x, char* s) {
	if(x == 0) {
		perror(s);
		exit(1);
	}
}

int main(int argc, char** argv) {
	char*	    line_tmp;
	int	    wtmp;
	long	    current_time;
	struct utmp utmp_entry;

	(void)argc;
	program_name = argv[0];
	while(*++argv && **argv == '-') {
		switch(*++*argv) {
		case 'w':
			wtmp_file = getstring(&argv, &wflag);
			if(!strcmp(wtmp_file, "none"))
				wtmp_none = 1;
			break;
		case 'u':
			utmp_file = getstring(&argv, &uflag);
			if(!strcmp(utmp_file, "none"))
				utmp_none = 1;
			break;
		case 't':
			ttys_file = getstring(&argv, &tflag);
			break;
		case 'l':
			line = getstring(&argv, &lflag);
			break;
		case 'h':
			host_name = getstring(&argv, &hflag);
			break;
		case 's':
			slot_number = atoi(getstring(&argv, &sflag));
			break;
		case 'x':
			xservers_file = getstring(&argv, &xflag);
			break;
		case 'a':
			aflag++;
			break;
		case 'd':
			dflag++;
			break;
		default:
			usage(1);
		}
	}
	usage(!(user_name = *argv++));
	usage(*argv != 0);
	/*
	 * complain if neither aflag nor dflag are set,
	 * or if both are set.
	 */
	usage(!(aflag ^ dflag));
	usage(xflag && !lflag);
	/* set up default file names */
	if(!wflag)
		wtmp_file = WTMP_FILE;
	if(!uflag)
		utmp_file = UTMP_FILE;
	if(!tflag)
		ttys_file = TTYS_FILE;
	if(!sflag) {
		if(xflag)
			slot_number = Xslot(ttys_file, xservers_file, line);
		else
			slot_number = ttyslot();
	}
	if(!lflag) {
		if(!(line_tmp = ttyname(0)))
			sysnerr(0, "ttyname");
		if(strncmp(line_tmp, "/dev/", 5) == 0)
			line = line_tmp + 5;
		else
			line = line_tmp;
	}
	current_time = (long)time((time_t*)0);
	set_utmp(&utmp_entry, line, user_name, host_name, current_time, aflag);
	if(!utmp_none)
		write_utmp(utmp_file, slot_number, &utmp_entry);
	if(!wtmp_none) {
		wtmp = open(wtmp_file, O_WRONLY | O_APPEND | O_CREAT, 0644);
		if(wtmp != -1) {
			sysnerr(write(wtmp, (char*)&utmp_entry, sizeof(utmp_entry)) == (int)sizeof(utmp_entry), "write wtmp entry");
			close(wtmp);
		}
	}
	return 0;
}

static void write_utmp(char* file, int slot, struct utmp* entry) {
	struct utmp cur;
	off_t	    pos;
	off_t	    freepos;
	int	    fd;

	fd = open(file, O_RDWR | O_CREAT, 0644);
	if(fd == -1)
		return;
	if(slot > 0) {
		pos = (off_t)slot * (off_t)sizeof(struct utmp);
	} else {
		pos	= -1;
		freepos = -1;
		while(read(fd, &cur, sizeof(cur)) == (int)sizeof(cur)) {
			off_t here;

			here = lseek(fd, 0, SEEK_CUR) - (off_t)sizeof(cur);
			if(strncmp(cur.ut_line, entry->ut_line, UT_LINESIZE) == 0) {
				pos = here;
				break;
			}
			if(freepos < 0 && cur.ut_name[0] == '\0')
				freepos = here;
		}
		if(pos < 0)
			pos = freepos;
	}
	if(pos >= 0)
		syserr((int)lseek(fd, pos, SEEK_SET), "lseek");
	else
		syserr((int)lseek(fd, 0, SEEK_END), "lseek");
	sysnerr(write(fd, (char*)entry, sizeof(*entry)) == (int)sizeof(*entry), "write utmp entry");
	close(fd);
}

/*
 * fill in the appropriate records of the utmp entry
 */

static void set_utmp(struct utmp* u, char* line, char* user, char* host, long date, int addp) {
	memset(u, 0, sizeof(*u));
	if(line)
		(void)strncpy(u->ut_line, line, sizeof(u->ut_line));
	if(addp && user)
		(void)strncpy(u->ut_name, user, sizeof(u->ut_name));
	if(addp && host)
		(void)strncpy(u->ut_host, host, sizeof(u->ut_host));
	u->ut_time = date;
}

/*
 * compute the slot-number for an X display.  This is computed
 * by counting the lines in /etc/ttys and adding the line-number
 * that the display appears on in Xservers.  This is a poor
 * design, but is limited by the non-existant interface to utmp.
 */

static int Xslot(char* ttys_file, char* servers_file, char* display_name) {
	FILE *ttys, *servers;
	int   slot    = 1;
	int   column0 = 1;
	char  servers_line[1024];
	char  disp_name[512];
	int   len;
	char *pos, *p;

	/* remove screen number from the display name */
	strncpy(disp_name, display_name, sizeof(disp_name) - 1);
	disp_name[sizeof(disp_name) - 1] = '\0';
	pos				 = strrchr(disp_name, ':');
	if(pos) {
		pos = strchr(pos, '.');
		if(pos)
			*pos = '\0';
	}
	if(!(ttys = fopen(ttys_file, "r")))
		sysnerr(0, ttys_file);
	while(fgets(servers_line, sizeof(servers_line), ttys)) {
		p = servers_line;
		while(isspace(*p))
			++p;
		if(*p && *p != '#')
			++slot;
	}
	(void)fclose(ttys);
	if(!(servers = fopen(servers_file, "r")))
		sysnerr(0, servers_file);
	len	= strlen(disp_name);
	column0 = 1;
	while(fgets(servers_line, sizeof(servers_line), servers)) {
		p = servers_line;
		while(*p == ' ' || *p == '\t')
			++p;
		if(column0 && *p && *p != '\n' && *p != '#') {
			if(!strncmp(disp_name, servers_line, len) &&
			   (servers_line[len] == ' ' ||
			    servers_line[len] == '\t')) {
				(void)fclose(servers);
				return slot;
			}
			++slot;
		}
		if(servers_line[0] && servers_line[strlen(servers_line) - 1] != '\n')
			column0 = 0;
		else
			column0 = 1;
	}
	(void)fclose(servers);
	return 0;
}
