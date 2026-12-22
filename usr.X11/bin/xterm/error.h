/*
 *	$XConsortium: error.h,v 1.9 93/02/25 17:21:29 gildea Exp $
 */

/*
 * Copyright 1987 by Digital Equipment Corporation, Maynard, Massachusetts.
 *
 *                         All Rights Reserved
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted,
 * provided that the above copyright notice appear in all copies and that
 * both that copyright notice and this permission notice appear in
 * supporting documentation, and that the name of Digital Equipment
 * Corporation not be used in advertising or publicity pertaining to
 * distribution of the software without specific, written prior permission.
 *
 *
 * DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
 * DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
 * ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
 * ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
 * SOFTWARE.
 */

/* @(#)error.h	X10/6.6	11/6/86 */
/* main.c */
#define ERROR_FIONBIO 11 /* main: ioctl() failed on FIONBIO */

#define ERROR_OPDEVTTY 14 /* spawn: login_tty() failed */

#define ERROR_FORK     29 /* spawn: fork() failed */
#define ERROR_EXEC     30 /* spawn: exec() failed */
#define ERROR_PTYS     32 /* spawn: openpty() failed */
#define ERROR_PTY_EXEC 34 /* waiting for initial map */

#define ERROR_INIT 36 /* spawn: can't initialize window */
/* charproc.c */
#define ERROR_SELECT 50 /* in_put: select() failed */
/* Tekproc.c */
#define ERROR_TSELECT 60 /* Tinput: select() failed */
#define ERROR_TINIT   64 /* TekInit: can't initialize window */
/* button.c */
#define ERROR_BMALLOC2 71 /* SaltTextAway: malloc() failed */

/* misc.c */
#ifdef ALLOWLOGGING
#ifdef ALLOWLOGFILEEXEC
#define ERROR_LOGEXEC 80 /* StartLog: exec() failed */
#endif
#endif
#define ERROR_XERROR   83 /* xerror: XError event */
#define ERROR_XIOERROR 84 /* xioerror: X I/O error */
/* screen.c */
#define ERROR_SCALLOC  90 /* Alloc: calloc() failed on base */
#define ERROR_SCALLOC2 91 /* Alloc: calloc() failed on rows */
#define ERROR_SREALLOC 92 /* ScreenResize: realloc() failed on alt base */
#define ERROR_RESIZE   96 /* ScreenResize: malloc() or realloc() failed */
/* scrollbar.c */
#define ERROR_SBRALLOC	110 /* ScrollBarOn: realloc() failed on base */
#define ERROR_SBRALLOC2 111 /* ScrollBarOn: realloc() failed on rows */
/* util.c */
