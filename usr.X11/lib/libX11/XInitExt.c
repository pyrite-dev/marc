/* $XConsortium: XInitExt.c,v 11.28 91/01/08 14:41:05 gildea Exp $ */
/* Copyright  Massachusetts Institute of Technology 1987 */

/*
Permission to use, copy, modify, distribute, and sell this software and its
documentation for any purpose is hereby granted without fee, provided that
the above copyright notice appear in all copies and that both that
copyright notice and this permission notice appear in supporting
documentation, and that the name of M.I.T. not be used in advertising or
publicity pertaining to distribution of the software without specific,
written prior permission.  M.I.T. makes no representations about the
suitability of this software for any purpose.  It is provided "as is"
without express or implied warranty.
*/

#include <X11/Xlibint.h>
#include <X11/Xos.h>
#include <stdio.h>

extern Bool _XDefaultWireError(Display *display, XErrorEvent *he, xError *we);

/*
 * This routine is used to link a extension in so it will be called
 * at appropriate times.
 */

XExtCodes *XInitExtension (
	Display *dpy,
	const char *name)
{
	XExtCodes codes;	/* temp. place for extension information. */
	_XExtension *ext;/* need a place to build it all */
	if (!XQueryExtension(dpy, name, 
		&codes.major_opcode, &codes.first_event,
		&codes.first_error)) return (NULL);

	LockDisplay (dpy);
	if (! (ext = (_XExtension *) Xcalloc (1, sizeof (_XExtension))) ||
	    ! (ext->name = Xmalloc((unsigned) strlen(name) + 1))) {
	    if (ext) Xfree((char *) ext);
	    UnlockDisplay(dpy);
	    return (XExtCodes *) NULL;
	}
	codes.extension = dpy->ext_number++;
	ext->codes = codes;
	(void) strcpy(ext->name, name);

	/* chain it onto the display list */	
	ext->next = dpy->ext_procs;
	dpy->ext_procs = ext;
	UnlockDisplay (dpy);

	return (&ext->codes);		/* tell him which extension */
}

XExtCodes *XAddExtension(Display *dpy)
{
    _XExtension *ext;

    LockDisplay (dpy);
    if (! (ext = (_XExtension *) Xcalloc (1, sizeof (_XExtension)))) {
	UnlockDisplay(dpy);
	return (XExtCodes *) NULL;
    }
    ext->codes.extension = dpy->ext_number++;

    /* chain it onto the display list */
    ext->next = dpy->ext_procs;
    dpy->ext_procs = ext;
    UnlockDisplay (dpy);

    return (&ext->codes);		/* tell him which extension */
}

static _XExtension *XLookupExtension (dpy, extension)
	Display *dpy;	/* display */
	int extension;	/* extension number */
{
	_XExtension *ext = dpy->ext_procs;
	while (ext != NULL) {
		if (ext->codes.extension == extension) return (ext);
		ext = ext->next;
	}
	return (NULL);
}

XExtData **XEHeadOfExtensionList(XEDataObject object)
{
    return *(XExtData ***)&object;
}

int XAddToExtensionList(XExtData **structure, XExtData *ext_data)
{
    ext_data->next = *structure;
    *structure = ext_data;
}

XExtData *XFindOnExtensionList(XExtData **structure, int number)
{
    XExtData *ext;

    ext = *structure;
    while (ext && (ext->number != number))
	ext = ext->next;
    return ext;
}

/*
 * Routines to hang procs on the extension structure.
 */
int (*XESetCreateGC(
    Display*	dpy,
    int		extension,
    int (*proc) (
	      Display*		/* display */,
	      GC		/* gc */,
	      XExtCodes*	/* codes */
	    )
    ))(
    Display*, GC, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, GC, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->create_GC;
	e->create_GC = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetCopyGC(
	Display * dpy,
	int extension,
	int (*proc)(
	      Display*			/* display */,
              GC			/* gc */,
              XExtCodes*		/* codes */
		    )
))(
    Display*, GC, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, GC, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->copy_GC;
	e->copy_GC = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetFlushGC(
    Display* dpy,
    int extension,
    int (*proc) (
	      Display*			/* display */,
              GC			/* gc */,
              XExtCodes*		/* codes */
            )
))(
    Display*, GC, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, GC, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->flush_GC;
	e->flush_GC = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetFreeGC(
    Display* dpy,
    int extension,
    int (*proc) (
	      Display*			/* display */,
              GC			/* gc */,
              XExtCodes*		/* codes */
            )
))(
    Display*, GC, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, GC, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->free_GC;
	e->free_GC = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetCreateFont(
    Display* dpy,
    int extension,
    int (*proc) (
	      Display*			/* display */,
              XFontStruct*		/* fs */,
              XExtCodes*		/* codes */
            )
))(
    Display*, XFontStruct*, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, XFontStruct *, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->create_Font;
	e->create_Font = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetFreeFont(
    Display* dpy,
    int	extension,
    int (*proc) (
	      Display*			/* display */,
              XFontStruct*		/* fs */,
              XExtCodes*		/* codes */
            )
))(
    Display*, XFontStruct*, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, XFontStruct *, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->free_Font;
	e->free_Font = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetCloseDisplay(
    Display* dpy,
    int	extension,
    int (*proc) (
	      Display*			/* display */,
              XExtCodes*		/* codes */
            )
))(
    Display*, XExtCodes*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, XExtCodes *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->close_display;
	e->close_display = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

int (*XESetWireToEvent(
    Display* dpy,
    int event_number,
    Bool (*proc) (
	       Display*			/* display */,
               XEvent*			/* re */,
               xEvent*			/* event */
             )
))(
    Display*, XEvent*, xEvent*
)
{
	Bool (*oldproc)(Display *, XEvent *, xEvent *);
	if (proc == NULL) proc = _XUnknownWireEvent;
	LockDisplay (dpy);
	oldproc = dpy->event_vec[event_number];
	dpy->event_vec[event_number] = proc;
	UnlockDisplay (dpy);
	return (oldproc);
}

Status (*XESetEventToWire(
    Display* dpy,
    int	event_number,
    int (*proc) (
	      Display*			/* display */,
              XEvent*			/* re */,
              xEvent*			/* event */
            )
))(
    Display*, XEvent*, xEvent*
)
{
	Status (*oldproc)(Display *, XEvent *, xEvent *);
	if (proc == NULL) proc = _XUnknownNativeEvent;
	LockDisplay (dpy);
	oldproc = dpy->wire_vec[event_number];
	dpy->wire_vec[event_number] = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

Status (*XESetWireToError(
    Display* dpy,
    int	error_number,
    Bool (*proc) (
	       Display*			/* display */,
	       XErrorEvent*		/* he */,
	       xError*			/* we */
            )
))(
    Display*, XErrorEvent*, xError*
)
{
	Bool (*oldproc)(Display *, XErrorEvent *, xError *);
	if (proc == NULL) proc = _XDefaultWireError;
	LockDisplay (dpy);
	if (!dpy->error_vec) {
	    int i;
	    dpy->error_vec = (Bool (**)(Display *, XErrorEvent *, xError *))Xmalloc(256 * sizeof(oldproc));
	    for (i = 1; i < 256; i++)
		dpy->error_vec[i] = _XDefaultWireError;
	}
	if (dpy->error_vec) {
	    oldproc = dpy->error_vec[error_number];
	    dpy->error_vec[error_number] = proc;
	}
	UnlockDisplay (dpy);
	return (oldproc);
}

int (*XESetError(
    Display* dpy,
    int	extension,
    int (*proc) (
	      Display*			/* display */,
              xError*			/* err */,
              XExtCodes*		/* codes */,
              int*			/* ret_code */
            )		/* proc */    
))(
    Display*, xError*, XExtCodes*, int*
)
{
	_XExtension *e;	/* for lookup of extension */
	int (*oldproc)(Display *, xError *, XExtCodes *, int *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->error;
	e->error = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

char* (*XESetErrorString(
    Display* dpy,
    int extension,
    char* (*proc) (
	        Display*		/* display */,
                int			/* code */,
                XExtCodes*		/* codes */,
                char*			/* buffer */,
                int			/* nbytes */
              )
))(
    Display*, int, XExtCodes*, char*, int
)
{
	_XExtension *e;	/* for lookup of extension */
	char *(*oldproc)(Display *, int, XExtCodes *, char *, int);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->error_string;
	e->error_string = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}

void (*XESetPrintErrorValues (
    Display* dpy,
    int extension,
    void (*proc)(
	      Display*			/* display */,
	      XErrorEvent*		/* ev */,
	      void*			/* fp */
	     )
))(
    Display*, XErrorEvent*, void*
)
{
	_XExtension *e;	/* for lookup of extension */
	void (*oldproc)(Display *, XErrorEvent *, void *);
	if ((e = XLookupExtension (dpy, extension)) == NULL) return (NULL);
	LockDisplay(dpy);
	oldproc = e->error_values;
	e->error_values = proc;
	UnlockDisplay(dpy);
	return (oldproc);
}
