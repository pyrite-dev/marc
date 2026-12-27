/* $XConsortium: dixfontstr.h,v 1.10 91/02/22 21:53:12 keith Exp $ */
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

#ifndef DIXFONTSTRUCT_H
#define DIXFONTSTRUCT_H
#include "X.h"
#define NEED_EVENTS
#define NEED_REPLIES
#include "Xproto.h"

#include "servermd.h"
#include "dixfont.h"
#include "fontstruct.h"
#include "misc.h"
#include "closure.h"

#ifdef NOTDEF
extern FontPtr FontFileLoad(char* name, unsigned length); /* OS layer */
extern Bool    FontFilePropLoad(char* name, unsigned int length, FontPtr* font, FontInfoPtr fi, DIXFontPropPtr* props);
extern void    FontUnload(FontPtr font);
#endif

#ifndef R4_FONT_STRUCTURES
#define FONTCHARSET(font)	   (font)
#define FONTMAXBOUNDS(font, field) (font)->info.maxbounds.field
#define FONTMINBOUNDS(font, field) (font)->info.minbounds.field
#define TERMINALFONT(font)	   (font)->info.terminalFont
#define FONTASCENT(font)	   (font)->info.fontAscent
#define FONTDESCENT(font)	   (font)->info.fontDescent
#define FONTGLYPHS(font)	   0
#define FONTCONSTMETRICS(font)	   (font)->info.constantMetrics
#define FONTCONSTWIDTH(font)	   (font)->info.constantWidth
#define FONTALLEXIST(font)	   (font)->info.allExist
#define FONTFIRSTCOL(font)	   (font)->info.firstCol
#define FONTLASTCOL(font)	   (font)->info.lastCol
#define FONTFIRSTROW(font)	   (font)->info.firstRow
#define FONTLASTROW(font)	   (font)->info.lastRow
#define FONTDEFAULTCH(font)	   (font)->info.defaultCh
#define FONTINKMIN(font)	   (&((font)->info.ink_minbounds))
#define FONTINKMAX(font)	   (&((font)->info.ink_maxbounds))
#define FONTPROPS(font)		   (font)->info.props
#define FONTGLYPHBITS(base, pci)   ((unsigned char*)(pci)->bits)
#define FONTINFONPROPS(font)	   (font)->info.nprops
#else

typedef struct _DIXFontProp {
	ATOM  name;
	INT32 value; /* assumes ATOM is not larger than INT32 */
} DIXFontProp;

/*
 * FONT is created at font load time; it is not part of the
 * font file format.
 */
typedef struct _Font {
	FontInfoPtr  pFI;
	DIXFontProp* pFP;
	CharInfoPtr  pCI; /* bitmap metrics and offset */
	char*	     pGlyphs;
	pointer	     osPrivate;
	int	     fileType;		  /* tag for OS layer */
	int	     refcnt;		  /* free storage when this goes to 0 */
	pointer	     devPriv[MAXSCREENS]; /* information private to screen */
	CharInfoPtr  pInkCI;		  /* ink metrics */
	CharInfoPtr  pInkMin;		  /* ink metrics */
	CharInfoPtr  pInkMax;		  /* ink metrics */
} FontRec;

#define FONTCHARSET(font)	   (font)->pFI
#define FONTMAXBOUNDS(font, field) (font)->pFI->maxbounds.metrics.field
#define FONTMINBOUNDS(font, field) (font)->pFI->minbounds.metrics.field
#define TERMINALFONT(font)	   (font)->pFI->terminalFont
#define FONTASCENT(font)	   (font)->pFI->fontAscent
#define FONTDESCENT(font)	   (font)->pFI->fontDescent
#define FONTGLYPHS(font)	   (font)->pGlyphs
#define FONTCONSTMETRICS(font)	   (font)->pFI->constantMetrics
#define FONTCONSTWIDTH(font)	   (font)->pFI->constantWidth
#define FONTALLEXIST(font)	   (font)->pFI->allExist
#define FONTFIRSTCOL(font)	   (font)->pFI->firstCol
#define FONTLASTCOL(font)	   (font)->pFI->lastCol
#define FONTFIRSTROW(font)	   (font)->pFI->firstRow
#define FONTLASTROW(font)	   (font)->pFI->lastRow
#define FONTDEFAULTCH(font)	   (font)->pCI->chDefault
#define FONTHASINK(font)	   (font)->pFI->inkMetrics
#define FONTINKMIN(font)	   (&(font)->pInkMin.metrics)
#define FONTINKMAX(font)	   (&(font)->pInkMax.metrics)
#define FONTPROPS(font)		   (font)->pFP
#define FONTGLYPHBITS(base, pci)   (((unsigned char*)base) + (pci)->byteOffset)
#define FONTINFONPROPS(pfi)	   (pfi)->nProps

typedef struct _FontInfoRec FontInfoRec,
    *FontInfoPtr;
typedef struct _DIXFontProp DIXFontPropRec,
    *DIXFontPropPtr;

#endif

/* some things haven't changed names, but we'll be careful anyway */

#define FONTREFCNT(font) (font)->refcnt

/*
 * for linear char sets
 */
#define N1dChars(pfont) (FONTLASTCOL(pfont) - FONTFIRSTCOL(pfont) + 1)

/*
 * for 2D char sets
 */
#define N2dChars(pfont) (N1dChars(pfont) * \
			 (FONTLASTROW(pfont) - FONTFIRSTROW(pfont) + 1))

/* in dixfont.c */

#ifndef GLYPHPADBYTES
#define GLYPHPADBYTES -1
#endif

#if GLYPHPADBYTES == 0 || GLYPHPADBYTES == 1
#define GLYPHWIDTHBYTESPADDED(pci) (GLYPHWIDTHBYTES(pci))
#define PADGLYPHWIDTHBYTES(w)	   (((w) + 7) >> 3)
#endif

#if GLYPHPADBYTES == 2
#define GLYPHWIDTHBYTESPADDED(pci) ((GLYPHWIDTHBYTES(pci) + 1) & ~0x1)
#define PADGLYPHWIDTHBYTES(w)	   (((((w) + 7) >> 3) + 1) & ~0x1)
#endif

#if GLYPHPADBYTES == 4
#define GLYPHWIDTHBYTESPADDED(pci) ((GLYPHWIDTHBYTES(pci) + 3) & ~0x3)
#define PADGLYPHWIDTHBYTES(w)	   (((((w) + 7) >> 3) + 3) & ~0x3)
#endif

#if GLYPHPADBYTES == 8 /* for a cray? */
#define GLYPHWIDTHBYTESPADDED(pci) ((GLYPHWIDTHBYTES(pci) + 7) & ~0x7)
#define PADGLYPHWIDTHBYTES(w)	   (((((w) + 7) >> 3) + 7) & ~0x7)
#endif

extern Bool QueryTextExtents(FontPtr pFont, unsigned long count, unsigned char* chars, ExtentInfoRec* info);
extern void GetGlyphs(FontPtr font, unsigned long count, unsigned char* chars, FontEncoding fontEncoding, unsigned long* glyphcount, CharInfoPtr* glyphs);
extern void QueryGlyphExtents(FontPtr pFont, xCharInfo** charinfo, unsigned long count, ExtentInfoRec* info);
extern void ResetFontPrivateIndex(void);
extern void EmptyFontPatternCache(FontPatternCachePtr cache);
extern void FontFileRegisterFpeFunctions(void);
extern void fs_register_fpe_functions(void);

/* dixfonts.c */
extern int	      RegisterFPEFunctions(int (*name_check)(char*), int (*init_fpe)(FontPathElementPtr), int (*free_fpe)(FontPathElementPtr), int (*reset_fpe)(FontPathElementPtr), int (*open_font)(pointer, FontPathElementPtr, int, char*, int, fsBitmapFormat, fsBitmapFormatMask, XID, FontPtr*, char**), void (*close_font)(FontPathElementPtr, FontPtr), int (*list_fonts)(pointer, FontPathElementPtr, char*, int, int, FontNamesPtr), int (*start_list_fonts_with_info)(pointer, FontPathElementPtr, char*, int, int, pointer*), int (*list_next_font_with_info)(pointer, FontPathElementPtr, char**, int*, FontInfoPtr*, int*, pointer), int (*wakeup_fpe)(FontPathElementPtr, long*), int (*client_died)(pointer, FontPathElementPtr));
extern int	      FontToXError(int err);
extern Bool	      SetDefaultFont(char* defaultfontname);
extern int	      OpenFont(ClientPtr client, XID fid, Mask flags, unsigned lenfname, char* pfontname);
extern void	      QueueFontWakeup(FontPathElementPtr fpe);
extern void	      RemoveFontWakeup(FontPathElementPtr fpe);
extern int	      FontWakeup(pointer data, int count, long* LastSelectMask);
extern void	      UseFPE(FontPathElementPtr fpe);
extern void	      FreeFPE(FontPathElementPtr fpe, Bool force);
extern int	      CloseFont(FontPtr pfont, Font fid);
extern int	      ListFonts(ClientPtr client, unsigned char* pattern, unsigned int length, unsigned int max_names);
extern int	      doListFontsWithInfo(ClientPtr client, LFWIclosurePtr c);
extern int	      StartListFontsWithInfo(ClientPtr client, int length, char* pattern, int max_names);
extern int	      SetFontPath(ClientPtr client, int npaths, unsigned char* paths, int* error);
extern int	      SetDefaultFontPath(char* path);
extern unsigned char* GetFontPath(int* count, int* length);
extern int	      LoadGlyphs(ClientPtr client, FontPtr pfont, unsigned nchars, int item_size, unsigned char* data);
extern void	      DeleteClientFontStuff(ClientPtr client);
extern void	      InitFonts(void);
extern int	      GetDefaultPointSize(void);
extern void	      FreeFonts(void);
extern FontPtr	      find_old_font(XID id);
extern Font	      GetNewFontClientID(void);
extern int	      StoreFontClientFont(FontPtr pfont, Font id);
extern void	      DeleteFontClientID(Font id);
extern int	      init_fs_handlers(FontPathElementPtr fpe, void (*block_handler)(pointer, struct timeval**, pointer));
extern void	      remove_fs_handlers(FontPathElementPtr fpe, void (*block_handler)(pointer, struct timeval**, pointer), Bool all);
extern void	      dump_char_ascii(CharInfoPtr cip);

#endif /* DIXFONTSTRUCT_H */
