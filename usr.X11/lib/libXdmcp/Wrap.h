/*
 * header file for compatibility with something useful
 */

typedef unsigned char auth_cblock[8];	/* block size */

typedef struct auth_ks_struct { auth_cblock _; } auth_wrapper_schedule[16];

extern void _XdmcpWrapperToOddParity (unsigned char *in, unsigned char *out);
extern void _XdmcpAuthSetup (unsigned char *key, auth_wrapper_schedule schedule);
extern void _XdmcpAuthDoIt (unsigned char *in, unsigned char *out,
			    auth_wrapper_schedule schedule, int encrypt);
