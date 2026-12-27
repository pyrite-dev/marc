/* $XConsortium: miLvl1Tab.c,v 5.1 91/02/16 09:55:03 rws Exp $ */

/***********************************************************
Copyright (c) 1989, 1990, 1991 by Sun Microsystems, Inc. and the X Consortium.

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

/* Level I Rendering routine tables */

#include "mipex.h"
#include "miRender.h"

/* Rendering procedures for ExecuteOCTable */
extern ddpex2rtn miRenderPolyLine(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miRenderFillArea(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list, listofddFacet* input_facet, ddBitmaskShort shape, ddUCHAR noedges),
    miRenderText(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miRenderMarker(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miRenderTriStrip(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list, listofddFacet* input_facet);

RendTableType RenderPrimitiveTable[] = {
    miRenderPolyLine,		     /* 0 Polylines */
    (RendTableType)miRenderFillArea, /* 1 Fill Areas */
    miRenderText,		     /* 2 Text */
    miRenderMarker,		     /* 3 Markers */
    (RendTableType)miRenderTriStrip, /* 4 Triangle Strips */
};

/* Picking procedures for ExecuteOCTable */
extern ddpex2rtn miPick1PolyLine(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miPick1FillArea(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list, listofddFacet* input_facet, ddBitmaskShort shape, ddUCHAR noedges),
    miPick1Text(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miPick1Marker(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list),
    miPick1TriStrip(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input_list, listofddFacet* input_facet);

RendTableType PickPrimitiveTable[] = {
    miPick1PolyLine,		    /* 0 Polylines */
    (RendTableType)miPick1FillArea, /* 1 Fill Areas */
    miPick1Text,		    /* 2 Text */
    miPick1Marker,		    /* 3 Markers */
    (RendTableType)miPick1TriStrip, /* 4 Triangle Strips */
};
