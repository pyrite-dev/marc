/*
 * xdm - display manager daemon
 *
 * $XConsortium: error.c,v 1.12 91/04/02 11:56:56 rws Exp $
 *
 * Copyright 1988 Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted, provided
 * that the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of M.I.T. not be used in advertising or
 * publicity pertaining to distribution of the software without specific,
 * written prior permission.  M.I.T. makes no representations about the
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * Author:  Keith Packard, MIT X Consortium
 */

/*
 * error.c
 *
 * Log display manager errors to a file as
 * we generally do not have a terminal to talk to
 */

#include "dm.h"
#include <stdio.h>
#include <stdarg.h>

void InitErrorLog(void) {
	int i;
	if(errorLogFile[0]) {
		i = creat(errorLogFile, 0666);
		if(i != -1) {
			if(i != 2) {
				dup2(i, 2);
				close(i);
			}
		} else
			LogError("Cannot open errorLogFile %s\n", errorLogFile);
	}
}

void LogInfo(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	fprintf(stderr, "info (pid %d): ", getpid());
	vfprintf(stderr, fmt, args);
	va_end(args);
	fflush(stderr);
}

void LogError(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	fprintf(stderr, "error (pid %d): ", getpid());
	vfprintf(stderr, fmt, args);
	va_end(args);
	fflush(stderr);
}

void LogPanic(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	LogError("panic (pid %d): ", getpid());
	fprintf(stderr, "error (pid %d): ", getpid());
	vfprintf(stderr, fmt, args);
	va_end(args);
	fflush(stderr);
	exit(1);
}

void LogOutOfMem(const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	fprintf(stderr, "xdm: out of memory in routine ");
	vfprintf(stderr, fmt, args);
	va_end(args);
	fflush(stderr);
}

void Panic(char* mesg) {
	int i;

	i = creat("/dev/console", 0666);
	if(i >= 0) {
		write(i, "panic: ", 7);
		write(i, mesg, strlen(mesg));
	}
	exit(1);
}

void Debug(const char* fmt, ...) {
	va_list args;
	if(debugLevel > 0) {
		va_start(args, fmt);
		vprintf(fmt, args);
		va_end(args);
		fflush(stdout);
	}
}
