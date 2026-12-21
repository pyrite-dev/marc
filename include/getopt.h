#ifndef __GETOPT_H__
#define __GETOPT_H__

#include <sys/cdefs.h>

#define no_argument	    0
#define required_argument   1
#define optional_argument   2

struct option {
	const char* name;
	int	    has_arg;
	int*	    flag;
	int	    val;
};

__BEGIN_EXTERN_C__

int getopt(int argc, char* const* argv, const char* optstring);
int getopt_long(int argc, char* const* argv, const char* optstring,
		const struct option* longopts, int* longindex);
int getopt_long_only(int argc, char* const* argv, const char* optstring,
		     const struct option* longopts, int* longindex);

extern char* optarg;
extern int   opterr;
extern int   optind;
extern int   optopt;
extern int   optreset;

__END_EXTERN_C__

#endif
