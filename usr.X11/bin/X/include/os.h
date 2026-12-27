/***********************************************************
Copyright 1987 by Digital Equipment Corporation, Maynard, Massachusetts,
and the Massachusetts Institute of Technology, Cambridge, Massachusetts.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the names of Digital or MIT not be
used in advertising or publicity pertaining to distribution of the
software without specific, written prior permission.

DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

******************************************************************/

/* $XConsortium: os.h,v 1.44 91/07/18 23:01:12 keith Exp $ */

#ifndef OS_H
#define OS_H
#include "misc.h"

#ifdef INCLUDE_ALLOCA_H
#include <alloca.h>
#endif

#define NullFID ((FID)0)

#define SCREEN_SAVER_ON	    0
#define SCREEN_SAVER_OFF    1
#define SCREEN_SAVER_FORCER 2

#ifndef MAX_REQUEST_SIZE
#define MAX_REQUEST_SIZE 65535
#endif

typedef pointer		      FID;
typedef struct _FontPathRec*  FontPathPtr;
typedef struct _NewClientRec* NewClientPtr;

#ifndef NO_ALLOCA
/*
 * os-dependent definition of local allocation and deallocation
 * If you want something other than Xalloc/Xfree for ALLOCATE/DEALLOCATE
 * LOCAL then you add that in here.
 */
#ifdef __HIGHC__

char* alloca(int size);

#if HCVERSION < 21003
#define ALLOCATE_LOCAL(size) alloca((int)(size))
pragma on(alloca);
#else /* HCVERSION >= 21003 */
#define ALLOCATE_LOCAL(size) _Alloca((int)(size))
#endif /* HCVERSION < 21003 */

#define DEALLOCATE_LOCAL(ptr) /* as nothing */

#endif /* defined(__HIGHC__) */

#ifdef __GNUC__
#define alloca __builtin_alloca
#endif

/*
 * warning: old mips alloca (pre 2.10) is unusable, new one is builtin
 * Test is easy, the new one is named __builtin_alloca and comes
 * from alloca.h which #defines alloca.
 */
#if defined(vax) || defined(sun) || defined(apollo) || defined(stellar) || defined(alloca)
/*
 * Some System V boxes extract alloca.o from /lib/libPW.a; if you
 * decide that you don't want to use alloca, you might want to fix
 * ../os/4.2bsd/Imakefile
 */
#ifndef alloca
char* alloca(int size);
#endif
#define ALLOCATE_LOCAL(size)  alloca((int)(size))
#define DEALLOCATE_LOCAL(ptr) /* as nothing */
#endif			      /* who does alloca */

#endif /* NO_ALLOCA */

#ifndef ALLOCATE_LOCAL
#define ALLOCATE_LOCAL(size)  Xalloc((unsigned long)(size))
#define DEALLOCATE_LOCAL(ptr) Xfree((pointer)(ptr))
#endif /* ALLOCATE_LOCAL */

#define xalloc(size)	    Xalloc((unsigned long)(size))
#define xrealloc(ptr, size) Xrealloc((pointer)(ptr), (unsigned long)(size))
#define xfree(ptr)	    Xfree((pointer)(ptr))

#ifndef X_NOT_STDC_ENV
#include <string.h>
#else
#ifdef SYSV
#include <string.h>
#else
#include <strings.h>
#endif
#endif

int	       ReadRequestFromClient(ClientPtr client);
int	       WriteToClient(ClientPtr who, int count, char* buf);
int	       WaitForSomething(int* pClientsReady);
Bool	       OsLookupColor(int screen, char* name, unsigned len, unsigned short* pred, unsigned short* pgreen, unsigned short* pblue);
int	       AddHost(ClientPtr client, int family, unsigned length, pointer pAddr);
int	       RemoveHost(ClientPtr client, int family, unsigned length, pointer pAddr);
int	       ChangeAccessControl(ClientPtr client, int fEnabled);
void	       OnlyListenToOneClient(ClientPtr client);
void	       ListenToAllClients(void);
void	       IgnoreClient(ClientPtr client);
void	       AttendClient(ClientPtr client);
void	       ResetCurrentRequest(ClientPtr client);
void	       OsInit(void);
void	       CloseDownConnection(ClientPtr client);
FontPathPtr    ExpandFontNamePattern(unsigned lenpat, char* countedPattern, unsigned maxNames);
void	       CreateWellKnownSockets(void);
int	       SetDefaultFontPath(char* path);
void	       FreeFontRecord(FontPathPtr pFP);
int	       SetFontPath(ClientPtr client, int npaths, unsigned char* paths, int* error);
void	       ErrorF(const char* f, ...);
void	       Error(char* str);
void	       FatalError(const char* f, ...);
void	       ProcessCommandLine(int argc, char* argv[]);
void	       Xfree(pointer ptr);
void	       FlushAllOutput(void);
void	       FlushIfCriticalOutputPending(void);
unsigned long* Xalloc(unsigned long amount);
unsigned long* Xrealloc(pointer ptr, unsigned long amount);
long	       GetTimeInMillis(void);
void	       SetTimeSinceLastInputEvent(void);
long	       TimeSinceLastInputEvent(void);
void	       EnableLocalHost(void);
void	       AddLocalHosts(void);
void	       DefineSelf(int fd);
void	       ResetHosts(char* display);
struct sockaddr;
int InvalidHost(struct sockaddr* saddr, int len);
struct _osComm;
int  FlushClient(ClientPtr who, struct _osComm* oc, char* extraBuf, int extraCount);
void ResetAuthorization(void);
void InitAuthorization(char* file_name);
void OsInitColors(void);
void AbortDDX(void);
int  AddAuthorization(unsigned short name_length, char* name, unsigned short data_length, char* data);
int  ffs(int i);

#endif /* OS_H */
