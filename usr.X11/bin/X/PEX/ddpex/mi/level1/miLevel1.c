/* $XConsortium: miLevel1.c,v 5.1 91/02/16 09:55:00 rws Exp $ */

/***********************************************************
Copyright (c) 1990, 1991 by Sun Microsystems, Inc. and the X Consortium.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the names of Sun Microsystems,
the X Consortium, and MIT not be used in advertising or publicity
pertaining to distribution of the software without specific, written
prior permission.

SUN MICROSYSTEMS DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT
SHALL SUN MICROSYSTEMS BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL
DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

******************************************************************/

#include "ddpex.h"

ddpex1rtn
PexTriangle(ddRendererPtr pRend, ddDeviceCoord* pPt1, ddDeviceCoord* pPt2,
	    ddDeviceCoord* pPt3, ddColourSpecifier* pColour1,
	    ddColourSpecifier* pColour2, ddColourSpecifier* pColour3) {
	return (Success);
}

ddpex1rtn
PexTrapezoid(ddRendererPtr pRend, ddDeviceCoord* pPt1, ddDeviceCoord* pPt2,
	     ddDeviceCoord* pPt3, ddDeviceCoord* pPt4, ddColourSpecifier* pColour1,
	     ddColourSpecifier* pColour2, ddColourSpecifier* pColour3,
	     ddColourSpecifier* pColour4) {
	return (Success);
}

ddpex1rtn
PexInterpSpan1(ddRendererPtr pRend, ddDeviceCoord* pPt1, ddDeviceCoord* pPt2,
	       ddTableIndex startColour, ddUSHORT numSteps) {
	return (Success);
}

ddpex1rtn
PexInterpSpan2(ddRendererPtr pRend, ddDeviceCoord* pPt1, ddDeviceCoord* pPt2,
	       ddTableIndex startColour, ddTableIndex endColour) {
	return (Success);
}

typedef struct {
	ddULONG	  width;
	ddULONG	  height;
	ddULONG	  depth;
	ddULONG	  numBytes;
	ddPointer pBytes;
} ddGlyphStr;

ddpex1rtn
PexGlyph(ddRendererPtr pRend, ddDeviceCoord* pUpperLeft,
	 ddColourSpecifier* pForeground, ddColourSpecifier* pBackground,
	 ddGlyphStr* pGlyph) {
	return (Success);
}
