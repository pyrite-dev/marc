/*
 * authorization hooks for the server
 *
 * $XConsortium: auth.c,v 1.12 91/07/24 18:36:16 keith Exp $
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

#include "X.h"
#include "Xauth.h"
#include "misc.h"
#include "os.h"

struct protocol {
	unsigned short name_length;
	char*	       name;
	int (*Add)(unsigned short, char*, XID);
	XID (*Check)(unsigned short, char*);
	int (*Reset)(void);
	XID (*ToID)(unsigned short, char*);
	int (*FromID)(XID, unsigned short*, char**);
	int (*Remove)(unsigned short, char*);
};

int MitAddCookie(unsigned short data_length, char* data, XID id);
XID MitCheckCookie(unsigned short data_length, char* data);
int MitResetCookie(void);
XID MitToID(unsigned short data_length, char* data);
int MitFromID(XID id, unsigned short* data_lenp, char** datap);
int MitRemoveCookie(unsigned short data_length, char* data);

#ifdef HASXDMAUTH
int XdmAddCookie(unsigned short data_length, char* data, XID id);
XID XdmCheckCookie(unsigned short data_length, char* data);
int XdmResetCookie(void);
XID XdmToID(unsigned short data_length, char* data);
int XdmFromID(XID id, unsigned short* data_lenp, char** datap);
int XdmRemoveCookie(unsigned short data_length, char* data);
#endif

#ifdef SECURE_RPC
int SecureRPCAdd(unsigned short data_length, char* data, XID id);
XID SecureRPCCheck(unsigned short data_length, char* data);
int SecureRPCReset(void);
XID SecureRPCToID(unsigned short data_length, char* data);
int SecureRPCFromID(XID id, unsigned short* data_lenp, char** datap);
int SecureRPCRemove(unsigned short data_length, char* data);
#endif

static struct protocol protocols[] = {
    {
	(unsigned short)18,
	"MIT-MAGIC-COOKIE-1",
	MitAddCookie,
	MitCheckCookie,
	MitResetCookie,
	MitToID,
	MitFromID,
	MitRemoveCookie,
    },
#ifdef HASXDMAUTH
    {
	(unsigned short)19,
	"XDM-AUTHORIZATION-1",
	XdmAddCookie,
	XdmCheckCookie,
	XdmResetCookie,
	XdmToID,
	XdmFromID,
	XdmRemoveCookie,
    },
#endif
#ifdef SECURE_RPC
    {
	(unsigned short)9,
	"SUN-DES-1",
	SecureRPCAdd,
	SecureRPCCheck,
	SecureRPCReset,
	SecureRPCToID,
	SecureRPCFromID,
	SecureRPCRemove,
    },
#endif
};

#define NUM_AUTHORIZATION (sizeof(protocols) / \
			   sizeof(struct protocol))

/*
 * Initialize all classes of authorization by reading the
 * specified authorization file
 */

static char* authorization_file = (char*)NULL;

static int  AuthorizationIndex = 0;
static Bool ShouldLoadAuth     = TRUE;

void InitAuthorization(char* file_name) {
	authorization_file = file_name;
}

int LoadAuthorization(void) {
	FILE*  f;
	Xauth* auth;
	int    i;
	int    count = 0;

	ShouldLoadAuth = FALSE;
	if(!authorization_file)
		return 0;
	f = fopen(authorization_file, "r");
	if(!f)
		return 0;
	AuthorizationIndex = 0;
	while(auth = XauReadAuth(f)) {
		for(i = 0; i < NUM_AUTHORIZATION; i++) {
			if(protocols[i].name_length == auth->name_length &&
			   bcmp(protocols[i].name, auth->name, (int)auth->name_length) == 0) {
				++count;
				(*protocols[i].Add)(auth->data_length, auth->data,
						    ++AuthorizationIndex);
			}
		}
		XauDisposeAuth(auth);
	}
	fclose(f);
	return count;
}

#ifdef XDMCP
/*
 * XdmcpInit calls this function to discover all authorization
 * schemes supported by the display
 */
void RegisterAuthorizations(void) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++)
		XdmcpRegisterAuthorization(protocols[i].name,
					   (int)protocols[i].name_length);
}
#endif

XID CheckAuthorization(unsigned short name_length, char* name, unsigned short data_length, char* data) {
	int i;

	if(ShouldLoadAuth) {
		if(!LoadAuthorization())
			EnableLocalHost();
	}
	if(name_length)
		for(i = 0; i < NUM_AUTHORIZATION; i++) {
			if(protocols[i].name_length == name_length &&
			   bcmp(protocols[i].name, name, (int)name_length) == 0) {
				return (*protocols[i].Check)(data_length, data);
			}
		}
	return (XID)~0L;
}

void ResetAuthorization(void) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++)
		(*protocols[i].Reset)();
	ShouldLoadAuth = TRUE;
}

XID AuthorizationToID(unsigned short name_length, char* name, unsigned short data_length, char* data) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++) {
		if(protocols[i].name_length == name_length &&
		   bcmp(protocols[i].name, name, (int)name_length) == 0) {
			return (*protocols[i].ToID)(data_length, data);
		}
	}
	return (XID)~0L;
}

int AuthorizationFromID(XID id, unsigned short* name_lenp, char** namep, unsigned short* data_lenp, char** datap) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++) {
		if((*protocols[i].FromID)(id, data_lenp, datap)) {
			*name_lenp = protocols[i].name_length;
			*namep	   = protocols[i].name;
			return 1;
		}
	}
	return 0;
}

int RemoveAuthorization(unsigned short name_length, char* name, unsigned short data_length, char* data) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++) {
		if(protocols[i].name_length == name_length &&
		   bcmp(protocols[i].name, name, (int)name_length) == 0) {
			return (*protocols[i].Remove)(data_length, data);
		}
	}
	return 0;
}

int AddAuthorization(unsigned short name_length, char* name, unsigned short data_length, char* data) {
	int i;

	for(i = 0; i < NUM_AUTHORIZATION; i++) {
		if(protocols[i].name_length == name_length &&
		   bcmp(protocols[i].name, name, (int)name_length) == 0) {
			return (*protocols[i].Add)(data_length, data,
						   ++AuthorizationIndex);
		}
	}
	return 0;
}
