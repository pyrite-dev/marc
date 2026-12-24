/*
 * xdm - display manager daemon
 *
 * $XConsortium: dm.h,v 1.51 91/09/19 16:28:35 keith Exp $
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
 * dm.h
 *
 * public interfaces for greet/verify functionality
 */

#include <X11/Xos.h>
#include <X11/Xfuncs.h>
#include <X11/Xmd.h>
#include <X11/Xauth.h>
#include <X11/Xlib.h>
#include <stdio.h>

#if !defined(X_NOT_POSIX) && !defined(_POSIX_SOURCE)
#define _POSIX_SOURCE
#include <setjmp.h>
#undef _POSIX_SOURCE
#else
#include <setjmp.h>
#endif

/* If XDMCP symbol defined, compile to run XDMCP protocol */

#define XDMCP

#ifdef XDMCP
#include <X11/Xdmcp.h>
#endif

#ifndef X_NOT_POSIX
#ifdef _POSIX_SOURCE
#include <limits.h>
#else
#define _POSIX_SOURCE
#include <limits.h>
#undef _POSIX_SOURCE
#endif
#endif
#ifndef NGROUPS_MAX
#include <sys/param.h>
#ifdef NGROUPS
#define NGROUPS_MAX NGROUPS
#endif
#endif

#ifdef pegasus
#undef dirty /* Some bozo put a macro called dirty in sys/param.h */
#endif	     /* pegasus */

#ifndef X_NOT_POSIX
#ifdef _POSIX_SOURCE
#include <sys/wait.h>
#else
#define _POSIX_SOURCE
#include <sys/wait.h>
#undef _POSIX_SOURCE
#endif
#define waitCode(w) (WIFEXITED(w) ? WEXITSTATUS(w) : 0)
#define waitSig(w)  (WIFSIGNALED(w) ? WTERMSIG(w) : 0)
#define waitCore(w) 0 /* not in POSIX.  so what? */
typedef int waitType;
#else /* X_NOT_POSIX */
#ifdef SYSV
#define waitCode(w) (((w) >> 8) & 0x7f)
#define waitSig(w)  ((w) & 0xff)
#define waitCore(w) (((w) >> 15) & 0x01)
typedef int waitType;
#else /* SYSV */
#include <sys/wait.h>
#define waitCode(w) ((w).w_T.w_Retcode)
#define waitSig(w)  ((w).w_T.w_Termsig)
#define waitCore(w) ((w).w_T.w_Coredump)
typedef union wait waitType;
#endif
#endif /* X_NOT_POSIX */

#define waitCompose(sig, core, code) ((sig) * 256 + (core) * 128 + (code))
#define waitVal(w)		     waitCompose(waitSig(w), waitCore(w), waitCode(w))

typedef enum displayStatus {
	running,
	notRunning,
	zombie,
	phoenix
} DisplayStatus;

#ifndef FD_ZERO
typedef struct my_fd_set {
	int fds_bits[1];
} my_fd_set;
#define FD_ZERO(fdp)	 bzero((fdp), sizeof(*(fdp)))
#define FD_SET(f, fdp)	 ((fdp)->fds_bits[(f) / (sizeof(int) * 8)] |= (1 << ((f) % (sizeof(int) * 8))))
#define FD_CLR(f, fdp)	 ((fdp)->fds_bits[(f) / (sizeof(int) * 8)] &= ~(1 << ((f) % (sizeof(int) * 8))))
#define FD_ISSET(f, fdp) ((fdp)->fds_bits[(f) / (sizeof(int) * 8)] & (1 << ((f) % (sizeof(int) * 8))))
#define FD_TYPE		 my_fd_set
#else
#define FD_TYPE fd_set
#endif

/*
 * local     - server runs on local host
 * foreign   - server runs on remote host
 * permanent - session restarted when it exits
 * transient - session not restarted when it exits
 * fromFile  - started via entry in servers file
 * fromXDMCP - started with XDMCP
 */

typedef struct displayType {
	unsigned int location : 1;
	unsigned int lifetime : 1;
	unsigned int origin : 1;
} DisplayType;

#define Local	1
#define Foreign 0

#define Permanent 1
#define Transient 0

#define FromFile  1
#define FromXDMCP 0

typedef enum fileState {
	NewEntry,
	OldEntry,
	MissingEntry
} FileState;

struct display {
	struct display* next;
	/* Xservers file / XDMCP information */
	char* name;		 /* DISPLAY name */
	char* class;		 /* display class (may be NULL) */
	DisplayType displayType; /* method to handle with */
	char**	    argv;	 /* program name and arguments */

	/* display state */
	DisplayStatus status;	  /* current status */
	int	      pid;	  /* process id of child */
	int	      serverPid;  /* process id of server (-1 if none) */
	FileState     state;	  /* state during HUP processing */
	int	      startTries; /* current start try */

#ifdef XDMCP
	/* XDMCP state */
	CARD32	     sessionID; /* ID of active session */
	XdmcpNetaddr peer;	/* display peer address */
	int	     peerlen;	/* length of peer address */
	XdmcpNetaddr from;	/* XDMCP port of display */
	int	     fromlen;
	CARD16	     displayNumber;
	int	     useChooser;     /* Run the chooser for this display */
	ARRAY8	     clientAddr;     /* for chooser picking */
	CARD16	     connectionType; /* ... */
#endif
	/* server management resources */
	int serverAttempts;  /* number of attempts at running X */
	int openDelay;	     /* open delay time */
	int openRepeat;	     /* open attempts to make */
	int openTimeout;     /* abort open attempt timeout */
	int startAttempts;   /* number of attempts at starting */
	int pingInterval;    /* interval between XSync */
	int pingTimeout;     /* timeout for XSync */
	int terminateServer; /* restart for each session */
	int grabServer;	     /* keep server grabbed for Login */
	int grabTimeout;     /* time to wait for grab */
	int resetSignal;     /* signal to reset server */
	int termSignal;	     /* signal to terminate server */
	int resetForAuth;    /* server reads auth file at reset */

	/* session resources */
	char* resources;      /* resource file */
	char* xrdb;	      /* xrdb program */
	char* setup;	      /* Xsetup program */
	char* startup;	      /* Xstartup program */
	char* reset;	      /* Xreset program */
	char* session;	      /* Xsession program */
	char* userPath;	      /* path set for session */
	char* systemPath;     /* path set for startup/reset */
	char* systemShell;    /* interpreter for startup/reset */
	char* failsafeClient; /* a client to start when the session fails */
	char* chooser;	      /* chooser program */

	/* authorization resources */
	int		authorize;	/* enable authorization */
	char**		authNames;	/* authorization protocol names */
	unsigned short* authNameLens;	/* authorization protocol name lens */
	char*		clientAuthFile; /* client specified auth file */
	char*		userAuthDir;	/* backup directory for tickets */
	int		authComplain;	/* complain when no auth for XDMCP */

	/* information potentially derived from resources */
	int	authNameNum;	/* number of protocol names */
	Xauth** authorizations; /* authorization data */
	int	authNum;	/* number of authorizations */
	char*	authFile;	/* file to store authorization in */
};

#ifdef XDMCP

#define PROTO_TIMEOUT (30 * 60) /* 30 minutes should be long enough */

struct protoDisplay {
	struct protoDisplay* next;
	XdmcpNetaddr	     address; /* UDP address */
	int		     addrlen; /* UDP address length */
	unsigned long	     date;    /* creation date */
	CARD16		     displayNumber;
	CARD16		     connectionType;
	ARRAY8		     connectionAddress;
	CARD32		     sessionID;
	Xauth*		     fileAuthorization;
	Xauth*		     xdmcpAuthorization;
	ARRAY8		     authenticationName;
	ARRAY8		     authenticationData;
	XdmAuthKeyRec	     key;
};
#endif /* XDMCP */

struct greet_info {
	char* name;	/* user name */
	char* password; /* user password */
	char* string;	/* random string */
};

/* setgroups is not covered by POSIX, arg type varies */
#if defined(SYSV) || defined(SVR4)
#define GID_T gid_t
#else
#define GID_T int
#endif

struct verify_info {
	int uid; /* user id */
#ifdef NGROUPS_MAX
	GID_T groups[NGROUPS_MAX]; /* group list */
	int   ngroups;		   /* number of elements in groups */
#else
	int gid; /* group id */
#endif
	char** argv;	      /* arguments to session */
	char** userEnviron;   /* environment for session */
	char** systemEnviron; /* environment for startup/reset */
};

/* display manager exit status definitions */

#define OBEYSESS_DISPLAY   0 /* obey multipleSessions resource */
#define REMANAGE_DISPLAY   1 /* force remanage */
#define UNMANAGE_DISPLAY   2 /* force deletion */
#define RESERVER_DISPLAY   3 /* force server termination */
#define OPENFAILED_DISPLAY 4 /* XOpenDisplay failed, retry */

#ifndef TRUE
#define TRUE  1
#define FALSE 0
#endif

extern char* config;

extern char*  servers;
extern int    request_port;
extern int    debugLevel;
extern char*  errorLogFile;
extern int    daemonMode;
extern char*  pidFile;
extern int    lockPidFile;
extern char*  authDir;
extern int    autoRescan;
extern int    removeDomainname;
extern char*  keyFile;
extern char*  accessFile;
extern char** exportList;
extern char*  randomFile;

/*
 * CloseOnFork flags
 */

#define CLOSE_ALWAYS	  0
#define LEAVE_FOR_DISPLAY 1

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#if defined(X_NOT_POSIX) && defined(SIGNALRETURNSINT)
#define SIGVAL int
#else
#define SIGVAL void
#endif

#ifdef X_NOT_POSIX
#ifdef SYSV
#define SIGNALS_RESET_WHEN_CAUGHT
#define UNRELIABLE_SIGNALS
#endif
#define Setjmp(e)     setjmp(e)
#define Longjmp(e, v) longjmp(e, v)
#define Jmp_buf	      jmp_buf
#else
#define Setjmp(e)     setjmp(e)
#define Longjmp(e, v) longjmp(e, v)
#define Jmp_buf	      jmp_buf
#endif

SIGVAL (*Signal(int sig, SIGVAL (*handler)(int)))(int);

struct displayResource;
struct sockaddr;

ARRAY8Ptr	     getLocalAddress(void);
int		     ScanAccessDatabase(void);
int		     ForEachMatchingIndirectHost(ARRAY8Ptr clientAddress, CARD16 connectionType, void (*function)(CARD16, ARRAY8Ptr, char*), char* closure);
int		     UseChooser(ARRAY8Ptr clientAddress, CARD16 connectionType);
void		     ForEachChooserHost(ARRAY8Ptr clientAddress, CARD16 connectionType, void (*function)(CARD16, ARRAY8Ptr, char*), char* closure);
int		     AcceptableDisplayAddress(ARRAY8Ptr clientAddress, CARD16 connectionType, xdmOpCode type);
int		     ValidAuthorization(unsigned short name_length, char* name);
void		     SetProtoDisplayAuthorization(struct protoDisplay* pdpy, unsigned short authorizationNameLen, char* authorizationName);
int		     SaveServerAuthorizations(struct display* d, Xauth** auths, int count);
void		     SetLocalAuthorization(struct display* d);
void		     SetAuthorization(struct display* d);
void		     SetUserAuthorization(struct display* d, struct verify_info* verify);
void		     RemoveUserAuthorization(struct display* d, struct verify_info* verify);
int		     RememberIndirectClient(ARRAY8Ptr clientAddress, CARD16 connectionType);
void		     ForgetIndirectClient(ARRAY8Ptr clientAddress, CARD16 connectionType);
int		     IsIndirectClient(ARRAY8Ptr clientAddress, CARD16 connectionType);
ARRAY8Ptr	     IndirectChoice(ARRAY8Ptr clientAddress, CARD16 connectionType);
void		     ProcessChooserSocket(int fd);
void		     RunChooser(struct display* d);
void		     BecomeOrphan(void);
void		     BecomeDaemon(void);
void		     ScanServers(void);
void		     SetConfigFileTime(void);
void		     SetAccessFileTime(void);
void		     WaitForChild(void);
void		     StartDisplays(void);
void		     StartDisplay(struct display* d);
void		     TerminateProcess(int pid, int signal);
void		     StopDisplay(struct display* d);
void		     RegisterCloseOnFork(int fd);
void		     ClearCloseOnFork(int fd);
void		     CloseOnFork(void);
int		     StorePid(void);
void		     UnlockPidFile(void);
int		     AnyDisplaysLeft(void);
void		     ForEachDisplay(void (*f)(struct display*));
struct display*	     FindDisplayByName(char* name);
struct display*	     FindDisplayByPid(int pid);
struct display*	     FindDisplayByServerPid(int serverPid);
struct display*	     FindDisplayBySessionID(CARD32 sessionID);
struct display*	     FindDisplayByAddress(XdmcpNetaddr addr, int addrlen, CARD16 displayNumber);
void		     RemoveDisplay(struct display* old);
struct display*	     NewDisplay(char* name, char* class);
void		     InitErrorLog(void);
void		     LogInfo(const char* fmt, ...);
void		     LogError(const char* fmt, ...);
void		     LogPanic(const char* fmt, ...);
void		     LogOutOfMem(const char* fmt, ...);
void		     Panic(char* mesg);
void		     Debug(const char* fmt, ...);
int		     DisplayTypeMatch(DisplayType d1, DisplayType d2);
void		     freeSomeArgs(char** args, int n);
void		     ParseDisplay(char* source, DisplayType* acceptableTypes, int numAcceptable);
DisplayType	     parseDisplayType(char* string, int* usedDefault);
void		     GenerateAuthorization(char* auth, int len);
Display*	     InitGreet(struct display* d);
void		     CloseGreet(struct display* d);
int		     Greet(struct display* d, struct greet_info* greet);
void		     FailedLogin(struct display* d, struct greet_info* greet);
void		     MitInitAuth(unsigned short name_len, char* name);
Xauth*		     MitGetAuth(unsigned short namelen, char* name);
int		     NetaddrFamily(XdmcpNetaddr netaddrp);
int		     addressEqual(XdmcpNetaddr a1, int len1, XdmcpNetaddr a2, int len2);
ARRAY8Ptr	     ChooseAuthentication(ARRAYofARRAY8Ptr authenticationNames);
int		     CheckAuthentication(struct protoDisplay* pdpy, ARRAY8Ptr displayID, ARRAY8Ptr name, ARRAY8Ptr data);
int		     SelectAuthorizationTypeIndex(ARRAY8Ptr authenticationName, ARRAYofARRAY8Ptr authorizationNames);
int		     Willing(ARRAY8Ptr addr, CARD16 connectionType, ARRAY8Ptr authenticationName, ARRAY8Ptr status, xdmOpCode type);
ARRAY8Ptr	     Accept(struct sockaddr* from, int fromlen, CARD16 displayNumber);
int		     SelectConnectionTypeIndex(ARRAY16Ptr connectionTypes, ARRAYofARRAY8Ptr connectionAddresses);
struct protoDisplay* FindProtoDisplay(XdmcpNetaddr address, int addrlen, CARD16 displayNumber);
struct protoDisplay* NewProtoDisplay(XdmcpNetaddr address, int addrlen, CARD16 displayNumber, CARD16 connectionType, ARRAY8Ptr connectionAddress, CARD32 sessionID);
void		     DisposeProtoDisplay(struct protoDisplay* pdpy);
void		     pseudoReset(Display* dpy);
void		     GetResource(char* name, char* class, int valueType, char** valuep, char* default_value);
void		     InitResources(int argc, char** argv);
void		     ReinitResources(void);
void		     LoadDMResources(void);
void		     LoadDisplayResources(struct display* d, struct displayResource* resources, int numResources);
void		     LoadServerResources(struct display* d);
void		     LoadSessionResources(struct display* d);
#ifdef SECURE_RPC
void SecureRPCInitAuth(unsigned short name_len, char* name);
#endif
#ifdef SECURE_RPC
Xauth* SecureRPCGetAuth(unsigned short namelen, char* name);
#endif
int    StartServerOnce(struct display* d);
int    StartServer(struct display* d);
int    WaitForServer(struct display* d);
void   ResetServer(struct display* d);
int    PingServer(struct display* d, Display* alternateDpy);
void   SessionPingFailed(struct display* d);
void   ManageSession(struct display* d);
void   LoadXloginResources(struct display* d);
void   SetupDisplay(struct display* d);
void   DeleteXloginResources(struct display* d, Display* dpy);
void   SecureDisplay(struct display* d, Display* dpy);
void   UnsecureDisplay(struct display* d, Display* dpy);
void   AbortClient(int pid);
int    source(char** environ, char* file);
int    runAndWait(char** args, char** environ);
void   execute(char** argv, char** environ);
void   CreateWellKnownSockets(void);
int    GetChooserAddr(char* addr, int* lenp);
void   printEnv(char** e);
char*  getEnv(char** e, char* name);
char** setEnv(char** e, char* name, char* value);
void   freeEnv(char** env);
char** parseArgs(char** argv, char* string);
void   freeArgs(char** argv);
void   CleanUpChild(void);
char*  localHostname(void);
int    Verify(struct display* d, struct greet_info* greet, struct verify_info* verify);
char** defaultEnv(void);
char** userEnv(struct display* d, int useSystemPath, char* user, char* home, char* shell);
char** systemEnv(struct display* d, char* user, char* home);
int    groupMember(char* name, char** members);
void   getGroups(char* name, struct verify_info* verify, int gid);
#ifdef HASXDMAUTH
void XdmPrintDataHex(char* s, char* a, int l);
#endif
#ifdef HASXDMAUTH
void XdmPrintKey(char* s, XdmAuthKeyRec* k);
#endif
#ifdef HASXDMAUTH
void XdmPrintArray8Hex(char* s, ARRAY8Ptr a);
#endif
#ifdef HASXDMAUTH
void XdmInitAuth(unsigned short name_len, char* name);
#endif
#ifdef HASXDMAUTH
Xauth* XdmGetAuth(unsigned short namelen, char* name);
#endif
#ifdef HASXDMAUTH
void XdmGetXdmcpAuth(struct protoDisplay* pdpy, unsigned short authorizationNameLen, char* authorizationName);
#endif
#ifdef HASXDMAUTH
int XdmGetKey(struct protoDisplay* pdpy, ARRAY8Ptr displayID);
#endif
#ifdef HASXDMAUTH
int XdmCheckAuthentication(struct protoDisplay* pdpy, ARRAY8Ptr displayID, ARRAY8Ptr authenticationName, ARRAY8Ptr authenticationData);
#endif
void  DestroyWellKnownSockets(void);
int   AnyWellKnownSockets(void);
void  WaitForSomething(void);
void  registerHostname(char* name, int namelen);
void  ProcessRequestSocket(void);
void  query_respond(struct sockaddr* from, int fromlen, int length);
void  broadcast_respond(struct sockaddr* from, int fromlen, int length);
void  direct_query_respond(struct sockaddr* from, int fromlen, int length, xdmOpCode type);
void  indirect_respond(struct sockaddr* from, int fromlen, int length);
void  forward_respond(struct sockaddr* from, int fromlen, int length);
void  all_query_respond(struct sockaddr* from, int fromlen, ARRAYofARRAY8Ptr authenticationNames, xdmOpCode type);
void  send_willing(struct sockaddr* from, int fromlen, ARRAY8Ptr authenticationName, ARRAY8Ptr status);
void  send_unwilling(struct sockaddr* from, int fromlen, ARRAY8Ptr authenticationName, ARRAY8Ptr status);
void  request_respond(struct sockaddr* from, int fromlen, int length);
void  send_accept(struct sockaddr* to, int tolen, CARD32 sessionID, ARRAY8Ptr authenticationName, ARRAY8Ptr authenticationData, ARRAY8Ptr authorizationName, ARRAY8Ptr authorizationData);
void  send_decline(struct sockaddr* to, int tolen, ARRAY8Ptr authenticationName, ARRAY8Ptr authenticationData, ARRAY8Ptr status);
void  manage(struct sockaddr* from, int fromlen, int length);
void  SendFailed(struct display* d, char* reason);
void  send_failed(struct sockaddr* from, int fromlen, char* name, CARD32 sessionID, char* reason);
void  send_refuse(struct sockaddr* from, int fromlen, CARD32 sessionID);
void  send_alive(struct sockaddr* from, int fromlen, int length);
char* NetworkAddressToHostname(CARD16 connectionType, ARRAY8Ptr connectionAddress);
char* NetaddrPort(XdmcpNetaddr netaddrp, int* lenp);
char* NetaddrAddress(XdmcpNetaddr netaddrp, int* lenp);
int   ConvertAddr(XdmcpNetaddr saddr, int* len, char** addr);
void  SetTitle(char* name, ...);
void  SessionExit(struct display* d, int status, int removeAuth);
