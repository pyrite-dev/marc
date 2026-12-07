/* supp.c -- support routines for dungeon */

#include <stdio.h>
#include <stdlib.h>

#include <sys/types.h>

#include <sys/time.h>
#include <time.h>

#include "funcs.h"

/* Define these here to avoid using <stdlib.h> */

/* We should have a definition for time_t and struct tm by now.  Make
 * sure we have definitions for the functions we want to call.
 */

/* Terminate the game */

void 
exit_ (void)
{
    fprintf(stderr, "The game is over.\n");
    exit(0);
}

/* Get time in hours, minutes and seconds */

void itime_(integer *hrptr, integer *minptr, integer *secptr)
{
	time_t timebuf;
	struct tm *tmptr;

	time(&timebuf);
	tmptr = localtime(&timebuf);
	
	*hrptr  = tmptr->tm_hour;
	*minptr = tmptr->tm_min;
	*secptr = tmptr->tm_sec;
}
/* Random number generator */

integer rnd_(integer maxval)
{
	return rand() % maxval;
}

#include <term.h>

/* Initialize the more waiting facility (determine how many rows the
 * terminal has).
 */

static integer crows;
static integer coutput;

void 
more_init (void)
{
    char buf[2048];
    char *term;

    term = getenv("TERM");
    if (term == NULL)
	crows = 0;
    else {
	tgetent(buf, term);
	crows = tgetnum("li");
    }
}

/* The program wants to output a line to the terminal.  If z is not
 * NULL it is a simple string which is output here; otherwise it
 * needs some sort of formatting, and is output after this function
 * returns (if all computers had vprintf I would just it, but they
 * probably don't).
 */

void 
more_output (const char *z)
{
/* pager code remarked out to allow streamed input and output */
/*
     if (crows > 0  &&  coutput > crows - 2) {
	printf("Press return to continue: ");
	(void) fflush(stdout);
	while (getchar() != '\n')
	    ;
	coutput = 0;
    }
*/
    if (z != NULL)
	printf("%s\n", z);

    coutput++;
}

/* The terminal is waiting for input (clear the number of output lines) */

void 
more_input (void)
{
    coutput = 0;
}
