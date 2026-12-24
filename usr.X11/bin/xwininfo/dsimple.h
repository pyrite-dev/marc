/* $XConsortium: dsimple.h,v 1.2 88/09/06 17:38:22 jim Exp $ */
/*
 * Just_display.h: This file contains the definitions needed to use the
 *                 functions in just_display.c.  It also declares the global
 *                 variables dpy, screen, and program_name which are needed to
 *                 use just_display.c.
 *
 * Written by Mark Lillibridge.   Last updated 7/1/87
 *
 * Send bugs, etc. to chariot@athena.mit.edu.
 */

    /* Global variables used by routines in just_display.c.
       Defined in dsimple.c; the includer must include <X11/Xlib.h> first. */

extern char *program_name;                    /* Name of this program */
extern Display *dpy;                          /* The current display */
extern int screen;                            /* The current screen */

#define INIT_NAME program_name=argv[0]        /* use this in main to setup
                                                 program_name */

    /* Declaritions for functions in just_display.c */

void Fatal_Error(char *msg, ...);
char *Malloc(unsigned int size);
char *Realloc(char *ptr, int size);
char *Get_Display_Name(int *pargc, char **argv);
Display *Open_Display(char *display_name);
void Setup_Display_And_Screen(int *argc, char **argv);
XFontStruct *Open_Font(char *name);
void Beep(void);
Pixmap ReadBitmapFile(Drawable d, char *filename, int *width, int *height,
		      int *x_hot, int *y_hot);
void WriteBitmapFile(char *filename, Pixmap bitmap, int width, int height,
		     int x_hot, int y_hot);
Window Select_Window_Args(int *rargc, char **argv);

#define X_USAGE "[host:display]"              /* X arguments handled by
						 Get_Display_Name */
#define SELECT_USAGE "[{-root|-id <id>|-font <font>|-name <name>}]"

/*
 * Other_stuff.h: Definitions of routines in other_stuff.
 *
 * Written by Mark Lillibridge.   Last updated 7/1/87
 *
 * Send bugs, etc. to chariot@athena.mit.edu.
 */

unsigned long Resolve_Color(Window w, char *name);
Pixmap Bitmap_To_Pixmap(Display *dpy, Drawable d, GC gc, Pixmap bitmap,
			int width, int height);
Window Select_Window(Display *dpy);
void outl(char *msg, ...);
void blip(void);
Window Window_With_Name(Display *dpy, Window top, char *name);

/* Provided by the application using dsimple.c. */
void usage(void);
