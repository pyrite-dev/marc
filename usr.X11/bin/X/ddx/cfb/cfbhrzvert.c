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
/* $XConsortium: cfbhrzvert.c,v 1.5 90/01/31 12:31:37 keith Exp $ */
#include "X.h"

#include "gc.h"
#include "window.h"
#include "pixmap.h"
#include "region.h"

#include "cfb.h"
#include "cfbmskbits.h"

/* horizontal solid line
   abs(len) > 1
*/
void cfbHorzS(int rop, unsigned long and,
	      unsigned long xor, int* addrl, int nlwidth, int x1, int y1,
	      int len) {
	int nlmiddle;
	int startmask;
	int endmask;

	addrl = addrl + (y1 * nlwidth) + (x1 >> PWSH);

	/* all bits inside same longword */
	if(((x1 & PIM) + len) < PPW) {
		maskpartialbits(x1, len, startmask);
		*addrl = DoMaskRRop(*addrl, and, xor, startmask);
	} else {
		maskbits(x1, len, startmask, endmask, nlmiddle);
		if(rop == GXcopy) {
			if(startmask) {
				*addrl = (*addrl & ~startmask) | (xor&startmask);
				addrl++;
			}
			while(nlmiddle--)
				*addrl++ = xor;
			if(endmask)
				*addrl = (*addrl & ~endmask) | (xor&endmask);
		} else {
			if(startmask) {
				*addrl = DoMaskRRop(*addrl, and, xor, startmask);
				addrl++;
			}
			if(rop == GXxor) {
				while(nlmiddle--)
					*addrl++ ^= xor;
			} else {
				while(nlmiddle--) {
					*addrl = DoRRop(*addrl, and, xor);
					addrl++;
				}
			}
			if(endmask)
				*addrl = DoMaskRRop(*addrl, and, xor, endmask);
		}
	}
}

/* vertical solid line */

void cfbVertS(int  rop, unsigned long and, unsigned long xor,
	      int* addrl, int nlwidth, int x1, int y1, int len) {
#if (PPW == 4)
	unsigned char* bits = (unsigned char*)addrl;

	nlwidth <<= 2;
	bits = bits + (y1 * nlwidth) + x1;

	/*
	 * special case copy and xor to avoid a test per pixel
	 */
	if(rop == GXcopy) {
		while(len--) {
			*bits = xor;
			bits += nlwidth;
		}
	} else if(rop == GXxor) {
		while(len--) {
			*bits ^= xor;
			bits += nlwidth;
		}
	} else {
		while(len--) {
			*bits = DoRRop(*bits, and, xor);
			bits += nlwidth;
		}
	}
#else
	addrl = addrl + (y1 * nlwidth) + (x1 >> PWSH);

	and |= ~cfbmask[x1 & PIM];
	xor &= cfbmask[x1 & PIM];

	while(len--) {
		*addrl = DoRRop(*addrl, and, xor);
		addrl += nlwidth;
	}
#endif
}
