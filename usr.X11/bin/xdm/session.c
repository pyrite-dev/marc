/*
 * xdm - display manager daemon
 *
 * $XConsortium: session.c,v 1.58 92/08/14 12:04:59 eswu Exp $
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
 * session.c
 */

#include "dm.h"
#include <X11/Xlib.h>
#include <signal.h>
#include <X11/Xatom.h>
#include <errno.h>
#include <stdio.h>
#include <ctype.h>
#include <X11/Xmu/Error.h>
#include <grp.h>
#ifdef AIXV3
#include <usersec.h>
#endif
#ifdef SECURE_RPC
#include <rpc/rpc.h>
#include <rpc/key_prot.h>
#endif

static Bool StartClient(struct verify_info*, struct display*, int*, char*, char*);

static int		  clientPid;
static struct greet_info  greet;
static struct verify_info verify;

static Jmp_buf abortSession;

/* ARGSUSED */
static SIGVAL
catchTerm(int n) {
	(void)n;
	Longjmp(abortSession, 1);
}

static Jmp_buf pingTime;

/* ARGSUSED */
static SIGVAL
catchAlrm(int n) {
	(void)n;
	Longjmp(pingTime, 1);
}

void SessionPingFailed(struct display* d) {
	if(clientPid > 1) {
		AbortClient(clientPid);
		source(verify.systemEnviron, d->reset);
	}
	SessionExit(d, RESERVER_DISPLAY, TRUE);
}

/*
 * We need our own error handlers because we can't be sure what exit code Xlib
 * will use, and our Xlib does exit(1) which matches REMANAGE_DISPLAY, which
 * can cause a race condition leaving the display wedged.  We need to use
 * RESERVER_DISPLAY for IO errors, to ensure that the manager waits for the
 * server to terminate.  For other X errors, we should give up.
 */

/*ARGSUSED*/
static int
IOErrorHandler(Display* dpy) {
	(void)dpy;
	char* s = strerror(errno);

	LogError("fatal IO error %d (%s)\n", errno, s);
	exit(RESERVER_DISPLAY);
	return 0;
}

static int
ErrorHandler(Display* dpy, XErrorEvent* event) {
	LogError("X error\n");
	if(XmuPrintDefaultErrorMessage(dpy, event, stderr) == 0) return 0;
	exit(UNMANAGE_DISPLAY);
	/*NOTREACHED*/
}

void ManageSession(struct display* d) {
	int	 pid, code;
	Display* dpy;

	Debug("ManageSession %s\n", d->name);
	(void)XSetIOErrorHandler(IOErrorHandler);
	(void)XSetErrorHandler(ErrorHandler);
	SetTitle(d->name, (char*)0);
	/*
	 * Load system default Resources
	 */
	LoadXloginResources(d);
	dpy = InitGreet(d);
	/*
	 * Run the setup script - note this usually will not work when
	 * the server is grabbed, so we don't even bother trying.
	 */
	if(!d->grabServer)
		SetupDisplay(d);
	if(!dpy) {
		LogError("Cannot reopen display %s for greet window\n", d->name);
		exit(RESERVER_DISPLAY);
	}
	for(;;) {
		/*
		 * Greet user, requesting name/password
		 */
		code = Greet(d, &greet);
		if(code != 0) {
			CloseGreet(d);
			SessionExit(d, code, FALSE);
		}
		/*
		 * Verify user
		 */
		if(Verify(d, &greet, &verify))
			break;
		else
			FailedLogin(d, &greet);
	}
	DeleteXloginResources(d, dpy);
#ifdef SECURE_RPC
	for(i = 0; i < d->authNum; i++) {
		if(d->authorizations[i]->name_length == 9 &&
		   bcmp(d->authorizations[i]->name, "SUN-DES-1", 9) == 0) {
			XHostAddress addr;
			char	     netname[MAXNETNAMELEN + 1];
			char	     domainname[MAXNETNAMELEN + 1];

			getdomainname(domainname, sizeof domainname);
			user2netname(netname, verify.uid, domainname);
			addr.family  = FamilyNetname;
			addr.length  = strlen(netname);
			addr.address = netname;
			XAddHost(dpy, &addr);
			break;
		}
	}
#endif
	CloseGreet(d);
	Debug("Greet loop finished\n");
	/*
	 * Run system-wide initialization file
	 */
	if(source(verify.systemEnviron, d->startup) != 0) {
		Debug("Startup program %s exited with non-zero status\n",
		      d->startup);
		SessionExit(d, OBEYSESS_DISPLAY, FALSE);
	}
	clientPid = 0;
	if(!Setjmp(abortSession)) {
		(void)Signal(SIGTERM, catchTerm);
		/*
		 * Start the clients, changing uid/groups
		 *	   setting up environment and running the session
		 */
		if(StartClient(&verify, d, &clientPid, greet.name, greet.password)) {
			Debug("Client Started\n");
			/*
			 * Wait for session to end,
			 */
			for(;;) {
				if(d->pingInterval) {
					if(!Setjmp(pingTime)) {
						(void)Signal(SIGALRM, catchAlrm);
						(void)alarm(d->pingInterval * 60);
						pid = wait((waitType*)0);
						(void)alarm(0);
					} else {
						(void)alarm(0);
						if(!PingServer(d, (Display*)NULL))
							SessionPingFailed(d);
					}
				} else {
					pid = wait((waitType*)0);
				}
				if(pid == clientPid)
					break;
			}
		} else {
			LogError("session start failed\n");
		}
	} else {
		/*
		 * when terminating the session, nuke
		 * the child and then run the reset script
		 */
		AbortClient(clientPid);
	}
	/*
	 * run system-wide reset file
	 */
	Debug("Source reset program %s\n", d->reset);
	source(verify.systemEnviron, d->reset);
	SessionExit(d, OBEYSESS_DISPLAY, TRUE);
}

void LoadXloginResources(struct display* d) {
	char **args, **parseArgs();
	char **env = 0, **setEnv(), **systemEnv();

	if(d->resources[0] && access(d->resources, 4) == 0) {
		env  = systemEnv(d, (char*)0, (char*)0);
		args = parseArgs((char**)0, d->xrdb);
		args = parseArgs(args, d->resources);
		Debug("Loading resource file: %s\n", d->resources);
		(void)runAndWait(args, env);
		freeArgs(args);
		freeEnv(env);
	}
}

void SetupDisplay(struct display* d) {
	char **env = 0, **setEnv(), **systemEnv();

	if(d->setup && d->setup[0]) {
		env = systemEnv(d, (char*)0, (char*)0);
		(void)source(env, d->setup);
		freeEnv(env);
	}
}

/*ARGSUSED*/
void DeleteXloginResources(struct display* d, Display* dpy) {
	(void)d;
	int  i;
	Atom prop = XInternAtom(dpy, "SCREEN_RESOURCES", True);

	XDeleteProperty(dpy, RootWindow(dpy, 0), XA_RESOURCE_MANAGER);
	if(prop) {
		for(i = ScreenCount(dpy); --i >= 0;)
			XDeleteProperty(dpy, RootWindow(dpy, i), prop);
	}
}

static Jmp_buf syncJump;

/* ARGSUSED */
static SIGVAL
syncTimeout(int n) {
	(void)n;
	Longjmp(syncJump, 1);
}

void SecureDisplay(struct display* d, Display* dpy) {
	Debug("SecureDisplay %s\n", d->name);
	(void)Signal(SIGALRM, syncTimeout);
	if(Setjmp(syncJump)) {
		LogError("WARNING: display %s could not be secured\n",
			 d->name);
		SessionExit(d, RESERVER_DISPLAY, FALSE);
	}
	(void)alarm((unsigned)d->grabTimeout);
	Debug("Before XGrabServer %s\n", d->name);
	XGrabServer(dpy);
	if(XGrabKeyboard(dpy, DefaultRootWindow(dpy), True, GrabModeAsync,
			 GrabModeAsync, CurrentTime) != GrabSuccess) {
		(void)alarm(0);
		(void)Signal(SIGALRM, SIG_DFL);
		LogError("WARNING: keyboard on display %s could not be secured\n",
			 d->name);
		SessionExit(d, RESERVER_DISPLAY, FALSE);
	}
	Debug("XGrabKeyboard succeeded %s\n", d->name);
	(void)alarm(0);
	(void)Signal(SIGALRM, SIG_DFL);
	pseudoReset(dpy);
	if(!d->grabServer) {
		XUngrabServer(dpy);
		XSync(dpy, 0);
	}
	Debug("done secure %s\n", d->name);
}

void UnsecureDisplay(struct display* d, Display* dpy) {
	Debug("Unsecure display %s\n", d->name);
	if(d->grabServer) {
		XUngrabServer(dpy);
		XSync(dpy, 0);
	}
}

void SessionExit(struct display* d, int status, int removeAuth) {
	/* make sure the server gets reset after the session is over */
	if(d->serverPid >= 2 && d->resetSignal)
		kill(d->serverPid, d->resetSignal);
	else
		ResetServer(d);
	if(removeAuth) {
#ifdef NGROUPS_MAX
		setgid(verify.groups[0]);
#else
		setgid(verify.gid);
#endif
		setuid(verify.uid);
		RemoveUserAuthorization(d, &verify);
	}
	Debug("Display %s exiting with status %d\n", d->name, status);
	exit(status);
}

static Bool
StartClient(struct verify_info* verify, struct display* d, int* pidp, char* name, char* passwd) {
	(void)name;
	char **f, *home;
	char*  failsafeArgv[2];
	int    pid;

	if(verify->argv) {
		Debug("StartSession %s: ", verify->argv[0]);
		for(f = verify->argv; *f; f++)
			Debug("%s ", *f);
		Debug("; ");
	}
	if(verify->userEnviron) {
		for(f = verify->userEnviron; *f; f++)
			Debug("%s ", *f);
		Debug("\n");
	}
	switch(pid = fork()) {
	case 0:
		CleanUpChild();

		/* Do system-dependent login setup here */

#ifdef AIXV3
		/*
		 * Set the user's credentials: uid, gid, groups,
		 * audit classes, user limits, and umask.
		 */
		if(setpcred(name, NULL) == -1) {
			LogError("can't start session, setpcred failed, errno=%d\n", errno);
			return (0);
		}
#else /* AIXV3 */
#ifdef NGROUPS_MAX
		if(setgid(verify->groups[0]) == -1 ||
		   setgroups(verify->ngroups, (gid_t*)verify->groups) == -1)
#else
		if(setgid(verify->gid) == -1)
#endif
		{
			LogError("can't set gid, errno=%d\n", errno);
			exit(1);
		}
		if(setuid(verify->uid) == -1) {
			LogError("can't set uid, errno=%d\n", errno);
			exit(1);
		}
#endif /* AIXV3 */

#ifdef SECURE_RPC
		{
			char netname[MAXNETNAMELEN + 1], secretkey[HEXKEYBYTES + 1];
			int  ret;
			int  len;

			getnetname(netname);
			Debug("User netname: %s\n", netname);
			len = strlen(passwd);
			if(len > 8)
				bzero(passwd + 8, len - 8);
			ret = getsecretkey(netname, secretkey, passwd);
			Debug("getsecretkey returns %d, key length %d\n",
			      ret, strlen(secretkey));
			ret = key_setsecret(secretkey);
			Debug("key_setsecret returns %d\n", ret);
		}
#endif
		bzero(passwd, strlen(passwd));
		SetUserAuthorization(d, verify);
		home = getEnv(verify->userEnviron, "HOME");
		if(home)
			if(chdir(home) == -1) {
				LogError("user \"%s\": no home directory \"%s\", using \"/\"\n",
					 getEnv(verify->userEnviron, "USER"), home);
				chdir("/");
				verify->userEnviron = setEnv(verify->userEnviron, "HOME", "/");
			}
		if(verify->argv) {
			Debug("executing session %s\n", verify->argv[0]);
			execute(verify->argv, verify->userEnviron);
			LogError("Session execution failed %s\n", verify->argv[0]);
		} else {
			LogError("Session has no command/arguments\n");
		}
		failsafeArgv[0] = d->failsafeClient;
		failsafeArgv[1] = 0;
		execute(failsafeArgv, verify->userEnviron);
		exit(1);
	case -1:
		bzero(passwd, strlen(passwd));
		Debug("StartSession, fork failed\n");
		LogError("can't start session for %s, fork failed, errno=%d\n",
			 d->name, errno);
		return 0;
	default:
		bzero(passwd, strlen(passwd));
		Debug("StartSession, fork suceeded %d\n", pid);
		*pidp = pid;
		return 1;
	}
}

static Jmp_buf tenaciousClient;

/* ARGSUSED */
static SIGVAL
waitAbort(int n) {
	(void)n;
	Longjmp(tenaciousClient, 1);
}

#if defined(_POSIX_SOURCE) || defined(SYSV) || defined(SVR4)
#define killpg(pgrp, sig) kill(-(pgrp), sig)
#endif

void AbortClient(int pid) {
	int sig = SIGTERM;
#if __STDC__
	volatile int i;
#else
	int i;
#endif
	int retId;
	for(i = 0; i < 4; i++) {
		if(killpg(pid, sig) == -1) {
			switch(errno) {
			case EPERM:
				LogError("xdm can't kill client\n");
			case EINVAL:
			case ESRCH:
				return;
			}
		}
		if(!Setjmp(tenaciousClient)) {
			(void)Signal(SIGALRM, waitAbort);
			(void)alarm((unsigned)10);
			retId = wait((waitType*)0);
			(void)alarm((unsigned)0);
			(void)Signal(SIGALRM, SIG_DFL);
			if(retId == pid)
				break;
		} else
			(void)Signal(SIGALRM, SIG_DFL);
		sig = SIGKILL;
	}
}

int source(char** environ, char* file) {
	char **args, *args_safe[2];
	int    ret;

	if(file && file[0]) {
		Debug("source %s\n", file);
		args = parseArgs((char**)0, file);
		if(!args) {
			args	= args_safe;
			args[0] = file;
			args[1] = NULL;
		}
		ret = runAndWait(args, environ);
		if(args != args_safe)
			freeArgs(args);
		return ret;
	}
	return 0;
}

int runAndWait(char** args, char** environ) {
	int	 pid;
	waitType result;

	switch(pid = fork()) {
	case 0:
		CleanUpChild();
		execute(args, environ);
		LogError("can't execute %s\n", args[0]);
		exit(1);
	case -1:
		Debug("fork failed\n");
		LogError("can't fork to execute %s\n", args[0]);
		return 1;
	default:
		while(wait(&result) != pid)
			/* SUPPRESS 530 */
			;
		break;
	}
	return waitVal(result);
}

void execute(char** argv, char** environ) {
	/* give /dev/null as stdin */
	(void)close(0);
	open("/dev/null", 0);
	/* make stdout follow stderr to the log file */
	dup2(2, 1);
	execve(argv[0], argv, environ);
	/*
	 * In case this is a shell script which hasn't been
	 * made executable (or this is a SYSV box), do
	 * a reasonable thing
	 */
	if(errno != ENOENT) {
		char   program[1024], *e, *p, *optarg;
		FILE*  f;
		char **newargv, **av;
		int    argc;

		/*
		 * emulate BSD kernel behaviour -- read
		 * the first line; check if it starts
		 * with "#!", in which case it uses
		 * the rest of the line as the name of
		 * program to run.  Else use "/bin/sh".
		 */
		f = fopen(argv[0], "r");
		if(!f)
			return;
		if(fgets(program, sizeof(program) - 1, f) == NULL) {
			fclose(f);
			return;
		}
		fclose(f);
		e = program + strlen(program) - 1;
		if(*e == '\n')
			*e = '\0';
		if(!strncmp(program, "#!", 2)) {
			p = program + 2;
			while(*p && isspace(*p))
				++p;
			optarg = p;
			while(*optarg && !isspace(*optarg))
				++optarg;
			if(*optarg) {
				*optarg = '\0';
				do
					++optarg;
				while(*optarg && isspace(*optarg));
			} else
				optarg = 0;
		} else {
			p      = "/bin/sh";
			optarg = 0;
		}
		Debug("Shell script execution: %s (optarg %s)\n",
		      p, optarg ? optarg : "(null)");
		for(av = argv, argc = 0; *av; av++, argc++)
			/* SUPPRESS 530 */
			;
		newargv = (char**)malloc((argc + (optarg ? 3 : 2)) * sizeof(char*));
		if(!newargv)
			return;
		av    = newargv;
		*av++ = p;
		if(optarg)
			*av++ = optarg;
		/* SUPPRESS 560 */
		while((*av++ = *argv++))
			/* SUPPRESS 530 */
			;
		execve(newargv[0], newargv, environ);
	}
}
