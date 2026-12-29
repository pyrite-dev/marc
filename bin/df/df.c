/*
 * Copyright (c) 1980, 1990, 1993, 1994
 *	The Regents of the University of California.  All rights reserved.
 * (c) UNIX System Laboratories, Inc.
 * All or some portions of this file are derived from material licensed
 * to the University of California by American Telephone and Telegraph
 * Co. or Unix System Laboratories, Inc. and are reproduced herein with
 * the permission of UNIX System Laboratories, Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <sys/param.h>
#include <sys/stat.h>
#include <sys/mount.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int	     checkvfsname(const char*, const char**);
const char** makevfslist(char*);
long	     regetmntinfo(struct statfs**, long, const char**);
char*	     getmntpt(char*);
void	     prtstat(struct statfs*, int);
void	     usage(void);

int iflag, nflag;

int main(int argc, char* argv[]) {
	struct stat   stbuf;
	struct statfs statfsbuf, *mntbuf;
	long	      mntsize;
	int	      ch, err, i, maxwidth, width;
	char*	      mntpt;
	const char**  vfslist;

	vfslist = NULL;
	while((ch = getopt(argc, argv, "int:")) != EOF)
		switch(ch) {
		case 'i':
			iflag = 1;
			break;
		case 'n':
			nflag = 1;
			break;
		case 't':
			if(vfslist != NULL)
				errx(1, "only one -t option may be specified.");
			vfslist = makevfslist(optarg);
			break;
		case '?':
		default:
			usage();
		}
	argc -= optind;
	argv += optind;

	mntsize	 = getmntinfo(&mntbuf, MNT_NOWAIT);
	maxwidth = 0;
	for(i = 0; i < mntsize; i++) {
		width = strlen(mntbuf[i].f_mntfromname);
		if(width > maxwidth)
			maxwidth = width;
	}

	if(!*argv) {
		mntsize = regetmntinfo(&mntbuf, mntsize, vfslist);
		if(vfslist != NULL) {
			maxwidth = 0;
			for(i = 0; i < mntsize; i++) {
				width = strlen(mntbuf[i].f_mntfromname);
				if(width > maxwidth)
					maxwidth = width;
			}
		}
		for(i = 0; i < mntsize; i++)
			prtstat(&mntbuf[i], maxwidth);
		exit(0);
	}

	for(; *argv; argv++) {
		if(stat(*argv, &stbuf) < 0) {
			err = errno;
			if((mntpt = getmntpt(*argv)) == 0) {
				errno = err;
				warn("%s", *argv);
				continue;
			}
		} else if((stbuf.st_mode & S_IFMT) == S_IFBLK) {
			if((mntpt = getmntpt(*argv)) == 0) {
				warnx("%s: not mounted", *argv);
				continue;
			}
		} else
			mntpt = *argv;
		/*
		 * Statfs does not take a `wait' flag, so we cannot
		 * implement nflag here.
		 */
		if(statfs(mntpt, &statfsbuf) < 0) {
			warn("%s", mntpt);
			continue;
		}
		if(argc == 1)
			maxwidth = strlen(statfsbuf.f_mntfromname) + 1;
		prtstat(&statfsbuf, maxwidth);
	}
	return (0);
}

char* getmntpt(char* name) {
	long	       mntsize, i;
	struct statfs* mntbuf;

	mntsize = getmntinfo(&mntbuf, MNT_NOWAIT);
	for(i = 0; i < mntsize; i++) {
		if(!strcmp(mntbuf[i].f_mntfromname, name))
			return (mntbuf[i].f_mntonname);
	}
	return (0);
}

/*
 * Make a pass over the filesystem info in ``mntbuf'' filtering out
 * filesystem types not in vfslist and possibly re-stating to get
 * current (not cached) info.  Returns the new count of valid statfs bufs.
 */
long regetmntinfo(struct statfs** mntbufp, long mntsize, const char** vfslist) {
	int	       i, j;
	struct statfs* mntbuf;

	if(vfslist == NULL)
		return (nflag ? mntsize : getmntinfo(mntbufp, MNT_WAIT));

	mntbuf = *mntbufp;
	for(j = 0, i = 0; i < mntsize; i++) {
		if(checkvfsname(mntbuf[i].f_fstypename, vfslist))
			continue;
		if(!nflag)
			(void)statfs(mntbuf[i].f_mntonname, &mntbuf[j]);
		else if(i != j)
			mntbuf[j] = mntbuf[i];
		j++;
	}
	return (j);
}

/*
 * Convert statfs returned filesystem size into BLOCKSIZE units.
 * Attempts to avoid overflow for large filesystems.
 */
#define fsbtoblk(num, fsbs, bs) \
	(((fsbs) != 0 && (fsbs) < (bs)) ? (num) / ((bs) / (fsbs)) : (num) * ((fsbs) / (bs)))

/*
 * Print out status about a filesystem.
 */
void prtstat(struct statfs* sfsp, int maxwidth) {
	static long  blocksize;
	static int   headerlen, timesthrough;
	static char* header;
	long	     used, availblks, inodes;

	if(maxwidth < 11)
		maxwidth = 11;
	if(++timesthrough == 1) {
		header = getbsize(&headerlen, &blocksize);
		(void)printf("%-*.*s %s     Used    Avail Capacity",
			     maxwidth, maxwidth, "Filesystem", header);
		if(iflag)
			(void)printf(" iused   ifree  %%iused");
		(void)printf("  Mounted on\n");
	}
	(void)printf("%-*.*s", maxwidth, maxwidth, sfsp->f_mntfromname);
	used	  = sfsp->f_blocks - sfsp->f_bfree;
	availblks = sfsp->f_bavail + used;
	(void)printf(" %*ld %8ld %8ld", headerlen,
		     fsbtoblk(sfsp->f_blocks, sfsp->f_bsize, blocksize),
		     fsbtoblk(used, sfsp->f_bsize, blocksize),
		     fsbtoblk(sfsp->f_bavail, sfsp->f_bsize, blocksize));
	(void)printf(" %5.0f%%",
		     availblks == 0 ? 100.0 : (double)used / (double)availblks * 100.0);
	if(iflag) {
		inodes = sfsp->f_files;
		used   = inodes - sfsp->f_ffree;
		(void)printf(" %7ld %7ld %5.0f%% ", used, sfsp->f_ffree,
			     inodes == 0 ? 100.0 : (double)used / (double)inodes * 100.0);
	} else
		(void)printf("  ");
	(void)printf("  %s\n", sfsp->f_mntonname);
}

void usage(void) {
	(void)fprintf(stderr,
		      "usage: df [-in] [-t type] [file | file_system ...]\n");
	exit(1);
}
