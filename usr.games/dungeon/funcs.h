/* funcs.h -- functions for dungeon */

#ifndef FUNCS_H
#define FUNCS_H

#define BINREAD "rb"
#define BINWRITE "wb"

typedef int integer;
typedef int logical;

#define TRUE_ (1)
#define FALSE_ (0)

#define abs(x) ((x) >= 0 ? (x) : -(x))
#define min(a,b) ((a) <= (b) ? (a) : (b))
#define max(a,b) ((a) >= (b) ? (a) : (b))

extern logical
	protected (void),
	wizard (void);

extern void
	more_init (void),
	more_output (const char *),
	more_input (void);

extern void
	bug_ (integer, integer),
	cevapp_ (integer),
	cpgoto_ (integer),
	cpinfo_ (integer, integer),
	encryp_ (const char *, char *),
	exit_ (void),
	fightd_ (void),
	game_ (void),
	gdt_ (void),
	gttime_ (integer *),
	invent_ (integer),
	itime_ (integer *, integer *, integer *), 
	jigsup_ (integer),
	newsta_ (integer, integer, integer, integer, integer),
	orphan_ (integer, integer, integer, integer, integer),
	princo_ (integer, integer),
	princr_ (logical, integer),
	rdline_ (char *, integer),
	rspeak_ (integer),
	rspsb2_ (integer, integer, integer),
	rspsub_ (integer, integer),
	rstrgm_ (void),
	savegm_ (void),
	score_ (logical),
	scrupd_ (integer),
	swordd_ (void),
	thiefd_ (void),
	valuac_ (integer);
extern integer
	blow_ (integer, integer, integer, logical, integer),
	fights_ (integer, logical),
	fwim_ (integer, integer, integer, integer, integer, logical),
	getobj_ (integer, integer, integer),
	schlst_ (integer, integer, integer, integer,  integer, integer),
	mrhere_ (integer),
	oactor_ (integer),
	rnd_ (integer),
	robadv_ (integer, integer, integer, integer), 
	robrm_ (integer, integer, integer, integer, integer),
	sparse_ (const integer *, integer, logical),
	vilstr_ (integer),
	weight_ (integer, integer, integer);
extern logical
	aappli_ (integer),
	ballop_ (integer),
	clockd_ (void),
	cyclop_ (integer),
	drop_ (logical),
	findxt_ (integer, integer),
	ghere_ (integer, integer),
	init_ (void),
	lightp_ (integer),
	lit_ (integer),
	moveto_ (integer, integer),
	nobjs_ (integer, integer),
	oappli_ (integer, integer),
	objact_ (void),
	opncls_ (integer, integer, integer),
	parse_ (char *, logical),
	prob_ (integer, integer),
	put_ (logical),
	rappli_ (integer),
	rappl1_ (integer),
	rappl2_ (integer),
	rmdesc_ (integer),
	sobjs_ (integer, integer),
	sverbs_ (integer),
	synmch_ (void),
	take_ (logical),
	thiefp_ (integer),
	trollp_ (integer),
	qempty_ (integer),
	qhere_ (integer, integer),
	vappli_ (integer),
	walk_ (void),
	winnin_ (integer, integer),
	yesno_ (integer, integer, integer);

#endif
