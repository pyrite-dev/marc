/* $XConsortium: miTestOCs.c,v 5.1 91/02/16 09:55:20 rws Exp $ */

/***********************************************************
Copyright 1989, 1990, 1991 by Sun Microsystems, Inc. and the X Consortium.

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

#include "mipex.h"
#include "ddpex3.h"
#include "miStruct.h"
#include "miRender.h"
#include "PEXErr.h"
#include "PEXprotost.h"

/* Level III Output Command Primitives */

static char* ptTypeNames[] = {
    "DD_2D_POINT",		   /* 2D point */
    "DD_3D_POINT",		   /* 3D point */
    "DD_INDEX_POINT",		   /* 3D point w/ colour */
    "DD_RGB8_POINT",		   /* 3D point w/ colour */
    "DD_RGB16_POINT",		   /* 3D point w/ colour */
    "DD_RGBFLOAT_POINT",	   /* 3D point w/ colour */
    "DD_HSV_POINT",		   /* 3D point w/ colour */
    "DD_HLS_POINT",		   /* 3D point w/ colour */
    "DD_CIE_POINT",		   /* 3D point w/ colour */
    "DD_NORM_POINT",		   /* 3D point w/ normal */
    "DD_EDGE_POINT",		   /* 3D point w/ edge flag */
    "DD_INDEX_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_RGB8_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_RGB16_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_RGBFLOAT_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_HSV_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_HLS_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_CIE_NORM_POINT",	   /* 3D point w/ colour & normal */
    "DD_INDEX_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_RGB8_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_RGB16_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_RGBFLOAT_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_HSV_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_HLS_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_CIE_EDGE_POINT",	   /* 3D point w/ colour & edge flag */
    "DD_NORM_EDGE_POINT",	   /* 3D point w/ normal & edge flag */
    "DD_INDEX_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_RGB8_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_RGB16_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_RGBFLOAT_NORM_EDGE_POINT", /* 3D point w/ colour, normal & edge */
    "DD_HSV_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_HLS_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_CIE_NORM_EDGE_POINT",	   /* 3D point w/ colour, normal & edge */
    "DD_HOMOGENOUS_POINT"	   /* homogenous point (4D) */
};

static char* pfTypeNames[] = {
    "DD_FACET_NONE",	      /* no facet attributes */
    "DD_FACET_INDEX",	      /* facet colour */
    "DD_FACET_RGB8",	      /* facet colour */
    "DD_FACET_RGB16",	      /* facet colour */
    "DD_FACET_RGBFLOAT",      /* facet colour */
    "DD_FACET_HSV",	      /* facet colour */
    "DD_FACET_HLS",	      /* facet colour */
    "DD_FACET_CIE",	      /* facet colour */
    "DD_FACET_NORM",	      /* facet normal */
    "DD_FACET_INDEX_NORM",    /* facet colour & normal */
    "DD_FACET_RGB8_NORM",     /* facet colour & normal */
    "DD_FACET_RGB16_NORM",    /* facet colour & normal */
    "DD_FACET_RGBFLOAT_NORM", /* facet colour & normal */
    "DD_FACET_HSV_NORM",      /* facet colour & normal */
    "DD_FACET_HLS_NORM",      /* facet colour & normal */
    "DD_FACET_CIE_NORM"	      /* facet colour & normal */
};

static char* piTypeNames[] = {
    "DD_VERTEX",
    "DD_VERTEX_EDGE"};

static int test_print_flag = 0;

#define PRINT_POINT_INFO(pt) \
\
	ErrorF("\tPoint Type: %d %s\tNum Lists: %d\n", \
	       (pt)->type, ptTypeNames[(int)((pt)->type)], (pt)->numLists)

#define PRINT_FACET_INFO(pf) \
\
	ErrorF("\tFacet Type: %d %s\tNum Facets: %d\n", \
	       (pf)->type, pfTypeNames[(int)((pf)->type)], (pf)->numFacets)

#define PRINT_INDEX_INFO(pi) \
\
	ErrorF("\tIndex Type: %d %s\tNum Index: %d\n", \
	       (pi)->type, piTypeNames[(int)((pi)->type)], (pi)->numIndex)

ddpex2rtn
miTestNurbSurface(ddRendererPtr pRend, ddNurbSurface* pSurf,
		  ddULONG numCurves, listofTrimCurve* pTrimCurve) {
	if(test_print_flag) ErrorF("miTestNurbSurface\n");
	return (Success);
}

ddpex2rtn
miTestCellArrays(ddRendererPtr pRend, miGenericStr* pExecuteOC) {
	if(test_print_flag) ErrorF("miTestCellArrays\n");
	return (Success);
}

ddpex2rtn
miTestExtCellArray(ddRendererPtr pRend, miGenericStr* pExecuteOC) {
	if(test_print_flag) ErrorF("miTestExtCellArray\n");
	return (Success);
}

ddpex2rtn
miTestGDP(ddRendererPtr pRend, miGenericStr* pExecuteOC) {
	if(test_print_flag) ErrorF("miTestGDP\n");
	return (Success);
}

ddpex2rtn
miTestSetAttribute(ddRendererPtr pRend, miGenericStr* pExecuteOC) {
	if(test_print_flag) ErrorF("miTestSetAttribute\n");
	return (Success);
}

ddpex2rtn
miTestColourOC(ddRendererPtr pRend, miGenericStr* pExecuteOC) {
	if(test_print_flag) ErrorF("miTestColourOC\n");
	return (Success);
}
