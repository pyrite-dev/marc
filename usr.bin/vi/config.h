/*
 * vi configuration file
 * We try to automatically configure to various compilers and operating
 * systems. Extend the autoconf section as needed.
 */

#ifndef _CONFIG_H
#define _CONFIG_H

/*************************** end of autoconf section ************************/

/* All undefined symbols are defined to zero here, to allow for older    */
/* compilers which dont understand #if defined() or #if UNDEFINED_SYMBOL */

/*************************** operating systems *****************************/

#define UNIXV	 1
#define ANY_UNIX 1
#define TERMIOS	 1

/*************************** compilers **************************************/

#define HAS_STDLIB 1
#define NEWSTYLE   1

/******************************* Credit ************************************/

#define CREDIT "Marc port by Nishi"

/**************************** Compiler quirks *********************************/

#include <sys/types.h>
#include <unistd.h>
#include <termios.h>

#define SIGTYPE void

#define _free_(ptr) free((void*)ptr)

#define UCHAR(c) ((unsigned char)(c))
#define uchar	 unsigned char

#define tread(fd, buf, n)  read(fd, buf, (unsigned)(n))
#define twrite(fd, buf, n) write(fd, buf, (unsigned)(n))

#define ttywrite(buf, len) write(1, buf, (unsigned)(len)) /* raw write */

/******************* Names of files and environment vars **********************/

#ifndef TMPDIR
#if MINIX
#define TMPDIR "/usr/tmp" /* Keep elvis' temp files off RAM disk! */
#else
#define TMPDIR "/tmp" /* directory where temp files live */
#endif
#endif
#ifndef PRSVDIR
#define PRSVDIR "/usr/preserve" /* directory where preserved file live */
#endif
#ifndef PRSVINDEX
#define PRSVINDEX "/usr/preserve/Index" /* index of files in PRSVDIR */
#endif
#ifndef EXRC
#define EXRC ".exrc" /* init file in current directory */
#endif
#ifndef EXFILERC
#define EXFILERC ".exfilerc" /* init file for each file */
#endif
#define SCRATCHOUT "%s/soXXXXXX" /* temp file used as input to filter */
#ifndef SHELL
#define SHELL "/bin/sh" /* default shell */
#endif
#if COHERENT
#ifndef REDIRECT
#define REDIRECT ">" /* Coherent CC writes errors to stdout */
#endif
#endif
#define gethome(x) getenv("HOME")

#ifndef TAGS
#define TAGS "tags" /* name of the tags file */
#endif

#ifndef TMPNAME
#define TMPNAME "%s/elv_%x.%x" /* format of names for temp files */
#endif

#ifndef EXINIT
#define EXINIT "EXINIT" /* name of EXINIT environment variable */
#endif

#ifndef EXRC
#define EXRC "elvis.rc" /* name of ".exrc" file in current dir */
#endif

#ifndef HMEXRC
#define HMEXRC EXRC /* name of ".exrc" file in home dir */
#endif

#ifndef EXFILERC
#define EXFILERC "exfile.rc" /* name of ".exfilerc" file in home dir */
#endif

#ifndef KEYWORDPRG
#define KEYWORDPRG "ref"
#endif

#ifndef SCRATCHOUT
#define SCRATCHIN  "%s/SIXXXXXX"
#define SCRATCHOUT "%s/SOXXXXXX"
#endif

#ifndef ERRLIST
#define ERRLIST "errlist"
#endif

/* alternate char to be used in place of spaces in filenames while spaces
 * are being used as delimiters (can be a space if they are not allowed
 * in filenames; else any very unlikely non-white char [not tab, CR, LF]) */
#ifndef SPACEHOLDER
#define SPACEHOLDER 0xff
#endif

#ifndef SLASH
#define SLASH '/'
#endif

#ifndef SHELL
#define SHELL "shell"
#endif

#ifndef REG
#define REG register
#endif

#ifndef NEEDSYNC
#define NEEDSYNC FALSE
#endif

#ifndef FILEPERMS
#define FILEPERMS 0666
#endif

#ifndef PRESERVE
#define PRESERVE "elvprsv" /* name of the "preserve" program */
#endif

#ifndef CC_COMMAND
#define CC_COMMAND "cc -c"
#endif

#ifndef MAKE_COMMAND
#define MAKE_COMMAND "make"
#endif

#ifndef REDIRECT
#define REDIRECT "2>"
#endif

#ifndef BLKSIZE
#ifdef CRUNCH
#define BLKSIZE 1024
#else
#define BLKSIZE 2048
#endif
#endif

#ifndef KEYBUFSIZE
#define KEYBUFSIZE 1000
#endif

#ifndef MAILER
#define MAILER "mail"
#endif

#ifndef WSRCH_MAX
#define WSRCH_MAX 50
#endif

#endif /* ndef _CONFIG_H */
