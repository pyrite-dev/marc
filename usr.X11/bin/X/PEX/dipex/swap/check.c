/* $XConsortium: check.c,v 5.5 92/03/04 14:18:59 hersh Exp $ */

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

#include "X.h"
#include "Xproto.h"
#include "PEX.h"
#include "PEXproto.h"
#include "PEXprotost.h"
#include "dipex.h"
#include "pexSwap.h"
#include "pex_site.h"
#include "pexError.h"

/*
	Check floating point format for every request and set the
	Request and OC tables appropriately.

	Note that the code depends on the fact that every request
	that is concerned with floating point format uses the 3rd short
	as a floating point specifier;
 */

extern void	       SwapFLOAT(PEXFLOAT* f);
extern void	       SwapIEEEToVax(PEXFLOAT* f);
extern void	       SwapVaxToIEEE(PEXFLOAT* f);
extern void	       ConvertIEEEToVax(PEXFLOAT* IEEEnumR);
extern void	       ConvertVaxToIEEE(PEXFLOAT* VaxnumR);
extern OCFunction      cPEXOutputCmd[];
extern OCFunction      uPEXOutputCmd[];
extern RequestFunction PEXRequest[];
extern RequestFunction cPEXRequest[];
extern ReplyFunction   uPEXReply[];

/* define some macros previously taken from swapmacros.h */
/* byte swap AND COPY a short (given pointer) */
#define SWAPSHORTC(x, y) \
	((char*)(y))[1] = ((char*)(x))[0]; \
	((char*)(y))[0] = ((char*)(x))[1]

typedef struct {
	CARD8	       reqType;
	CARD8	       opcode;
	CARD16 length  B16;
	INT16 fpFormat B16;
	CARD16 unused  B16;
} checkStdHeader;

static PEXFLOAT
NoFloatConv(PEXFLOAT f) {
	return (f);
}

static ErrorCode
NoFloat(pexContext* cntxtPtr, checkStdHeader* strmPtr) {
	if(cntxtPtr->client->swapped) {
		cntxtPtr->pexRequest	     = cPEXRequest;
		cntxtPtr->pexSwapRequestOC   = cPEXOutputCmd;
		cntxtPtr->pexSwapReply	     = uPEXReply;
		cntxtPtr->pexSwapReplyOC     = uPEXOutputCmd;
		cntxtPtr->swap->ConvertFLOAT = 0;

	} else {
		cntxtPtr->pexRequest	     = PEXRequest;
		cntxtPtr->pexSwapRequestOC   = 0;
		cntxtPtr->pexSwapReply	     = 0;
		cntxtPtr->pexSwapReplyOC     = 0;
		cntxtPtr->swap->ConvertFLOAT = 0;
	}
	return (Success);
}

/* HACK ALERT ON */
static INT16 lastfp[MAXCLIENTS];
/* HACK ALERT OFF */

static ErrorCode
CheckFloat(pexContext* cntxtPtr, checkStdHeader* strmPtr) {
	/* HACK ALERT ON */
	extern INT16 lastfp[];
	/* HACK ALERT OFF */

	pexEnumTypeIndex fp;

	if(cntxtPtr->client->swapped) {
		cntxtPtr->pexRequest	   = cPEXRequest;
		cntxtPtr->pexSwapRequestOC = cPEXOutputCmd;
		cntxtPtr->pexSwapReply	   = uPEXReply;
		cntxtPtr->pexSwapReplyOC   = uPEXOutputCmd;
		SWAPSHORTC(&(strmPtr->fpFormat), &fp);

		if(fp == SERVER_NATIVE_FP) {
			cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapFLOAT;

		} else {
			if(fp == PEXDEC_F_Floating)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapVaxToIEEE;
			else if(fp == PEXIeee_754_32)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapIEEEToVax;
			/* we don't do the other kinds yet */
			else
				PEX_ERR_EXIT(PEXFloatingPointFormatError, fp, cntxtPtr);
		}

	} else {
		if((fp = strmPtr->fpFormat) == SERVER_NATIVE_FP) {
			cntxtPtr->pexRequest	     = PEXRequest;
			cntxtPtr->pexSwapRequestOC   = 0;
			cntxtPtr->pexSwapReply	     = 0;
			cntxtPtr->pexSwapReplyOC     = 0;
			cntxtPtr->swap->ConvertFLOAT = 0;

		} else {
			cntxtPtr->pexRequest	   = cPEXRequest;
			cntxtPtr->pexSwapRequestOC = cPEXOutputCmd;
			cntxtPtr->pexSwapReply	   = uPEXReply;
			cntxtPtr->pexSwapReplyOC   = uPEXOutputCmd;
			if(fp == PEXDEC_F_Floating)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)ConvertVaxToIEEE;
			else if(fp == PEXIeee_754_32)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)ConvertIEEEToVax;
			/* we don't do the other kinds yet */
			else
				PEX_ERR_EXIT(PEXFloatingPointFormatError, fp, cntxtPtr);
		}
	};

	/* HACK ALERT ON */
	/* set the floating point format for use by HackFloat */
	lastfp[cntxtPtr->client->index] = fp;
	/* HACK ALERT OFF */

	return (Success);
}

static ErrorCode
HackFloat(pexContext* cntxtPtr, checkStdHeader* strmPtr) {
	extern INT16 lastfp[];

	pexEnumTypeIndex fp;

	/* This Routine is  a HACK to set the cntxtPtr up for any Requests
	   that need to SWAP Floats but don't have the fpFormat as part of
	   the request (ie PEXUpdatePickMeasure). Instead of getting the
	   fp type from the request it will retrieve it from a global array
	   which stores, on a per client basis the fpFormat of the last
	   request that had one.
	*/

	fp = lastfp[cntxtPtr->client->index];
	if(cntxtPtr->client->swapped) {
		cntxtPtr->pexRequest	   = cPEXRequest;
		cntxtPtr->pexSwapRequestOC = cPEXOutputCmd;
		cntxtPtr->pexSwapReply	   = uPEXReply;
		cntxtPtr->pexSwapReplyOC   = uPEXOutputCmd;

		if(fp == SERVER_NATIVE_FP) {
			cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapFLOAT;

		} else {
			if(fp == PEXDEC_F_Floating)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapVaxToIEEE;
			else if(fp == PEXIeee_754_32)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)SwapIEEEToVax;
			/* we don't do the other kinds yet */
			else
				PEX_ERR_EXIT(PEXFloatingPointFormatError, fp, cntxtPtr);
		}

	} else {
		if(fp == SERVER_NATIVE_FP) {
			cntxtPtr->pexRequest	     = PEXRequest;
			cntxtPtr->pexSwapRequestOC   = 0;
			cntxtPtr->pexSwapReply	     = 0;
			cntxtPtr->pexSwapReplyOC     = 0;
			cntxtPtr->swap->ConvertFLOAT = 0;

		} else {
			cntxtPtr->pexRequest	   = cPEXRequest;
			cntxtPtr->pexSwapRequestOC = cPEXOutputCmd;
			cntxtPtr->pexSwapReply	   = uPEXReply;
			cntxtPtr->pexSwapReplyOC   = uPEXOutputCmd;
			if(fp == PEXDEC_F_Floating)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)ConvertVaxToIEEE;
			else if(fp == PEXIeee_754_32)
				cntxtPtr->swap->ConvertFLOAT = (ConvFunction)ConvertIEEEToVax;
			/* we don't do the other kinds yet */
			else
				PEX_ERR_EXIT(PEXFloatingPointFormatError, fp, cntxtPtr);
		}
	};
	return (Success);
}

RequestFunction set_tables[] = {
    /*   0	*/ (RequestFunction)NoFloat,	/* PEXRequestUnused */
    /*   1	*/ (RequestFunction)NoFloat,	/* PEXGetExtensionInfo */
    /*   2	*/ (RequestFunction)NoFloat,	/* PEXGetEnumeratedTypeInfo */
    /*   3	*/ (RequestFunction)CheckFloat, /* PEXGetImpDepConstants */
    /*   4	*/ (RequestFunction)NoFloat,	/* PEXCreateLookupTable */
    /*   5	*/ (RequestFunction)NoFloat,	/* PEXCopyLookupTable */
    /*   6	*/ (RequestFunction)NoFloat,	/* PEXFreeLookupTable */
    /*   7	*/ (RequestFunction)NoFloat,	/* PEXGetTableInfo */
    /*   8	*/ (RequestFunction)CheckFloat, /* PEXGetPredefinedEntries */
    /*   9	*/ (RequestFunction)NoFloat,	/* PEXGetDefinedIndices */
    /*  10	*/ (RequestFunction)CheckFloat, /* PEXGetTableEntry */
    /*  11	*/ (RequestFunction)CheckFloat, /* PEXGetTableEntries */
    /*  12	*/ (RequestFunction)CheckFloat, /* PEXSetTableEntries */
    /*  13	*/ (RequestFunction)NoFloat,	/* PEXDeleteTableEntries */
    /*  14	*/ (RequestFunction)CheckFloat, /* PEXCreatePipelineContext */
    /*  15	*/ (RequestFunction)NoFloat,	/* PEXCopyPipelineContext */
    /*  16	*/ (RequestFunction)NoFloat,	/* PEXFreePipelineContext */
    /*  17	*/ (RequestFunction)CheckFloat, /* PEXGetPipelineContext */
    /*  18	*/ (RequestFunction)CheckFloat, /* PEXChangePipelineContext */
    /*  19	*/ (RequestFunction)CheckFloat, /* PEXCreateRenderer */
    /*  20	*/ (RequestFunction)NoFloat,	/* PEXFreeRenderer */
    /*  21	*/ (RequestFunction)CheckFloat, /* PEXChangeRenderer */
    /*  22	*/ (RequestFunction)CheckFloat, /* PEXGetRendererAttributes */
    /*  23	*/ (RequestFunction)NoFloat,	/* PEXGetRendererDynamics */
    /*  24	*/ (RequestFunction)NoFloat,	/* PEXBeginRendering */
    /*  25	*/ (RequestFunction)NoFloat,	/* PEXEndRendering */
    /*  26	*/ (RequestFunction)NoFloat,	/* PEXBeginStructure */
    /*  27	*/ (RequestFunction)NoFloat,	/* PEXEndStructure */
    /*  28	*/ (RequestFunction)CheckFloat, /* PEXRenderOutputCommands */
    /*  29	*/ (RequestFunction)NoFloat,	/* PEXRenderNetwork */
    /*  30	*/ (RequestFunction)NoFloat,	/* PEXCreateStructure */
    /*  31	*/ (RequestFunction)NoFloat,	/* PEXCopyStructure */
    /*  32	*/ (RequestFunction)NoFloat,	/* PEXDestroyStructures */
    /*  33	*/ (RequestFunction)CheckFloat, /* PEXGetStructureInfo */
    /*  34	*/ (RequestFunction)CheckFloat, /* PEXGetElementInfo */
    /*  35	*/ (RequestFunction)NoFloat,	/* PEXGetStructuresInNetwork */
    /*  36	*/ (RequestFunction)NoFloat,	/* PEXGetAncestors */
    /*  37	*/ (RequestFunction)NoFloat,	/* PEXGetDescendants */
    /*  38	*/ (RequestFunction)CheckFloat, /* PEXFetchElements */
    /*  39	*/ (RequestFunction)NoFloat,	/* PEXSetEditingMode */
    /*  40	*/ (RequestFunction)NoFloat,	/* PEXSetElementPointer */
    /*  41	*/ (RequestFunction)NoFloat,	/* PEXSetElementPointerAtLabel */
    /*  42	*/ (RequestFunction)NoFloat,	/* PEXElementSearch */
    /*  43	*/ (RequestFunction)CheckFloat, /* PEXStoreElements */
    /*  44	*/ (RequestFunction)NoFloat,	/* PEXDeleteElements */
    /*  45	*/ (RequestFunction)NoFloat,	/* PEXDeleteElementsToLabel */
    /*  46	*/ (RequestFunction)NoFloat,	/* PEXDeleteBetweenLabels */
    /*  47	*/ (RequestFunction)NoFloat,	/* PEXCopyElements */
    /*  48	*/ (RequestFunction)NoFloat,	/* PEXChangeStructureRefs */
    /*  49	*/ (RequestFunction)NoFloat,	/* PEXCreateNameSet */
    /*  50	*/ (RequestFunction)NoFloat,	/* PEXCopyNameSet */
    /*  51	*/ (RequestFunction)NoFloat,	/* PEXFreeNameSet */
    /*  52	*/ (RequestFunction)NoFloat,	/* PEXGetNameSet */
    /*  53	*/ (RequestFunction)NoFloat,	/* PEXChangeNameSet */
    /*  54	*/ (RequestFunction)CheckFloat, /* PEXCreateSearchContext */
    /*  55	*/ (RequestFunction)NoFloat,	/* PEXCopySearchContext */
    /*  56	*/ (RequestFunction)NoFloat,	/* PEXFreeSearchContext */
    /*  57	*/ (RequestFunction)CheckFloat, /* PEXGetSearchContext */
    /*  58	*/ (RequestFunction)CheckFloat, /* PEXChangeSearchContext */
    /*  59	*/ (RequestFunction)NoFloat,	/* PEXSearchNetwork */
    /*  60	*/ (RequestFunction)NoFloat,	/* PEXCreatePhigsWks */
    /*  61	*/ (RequestFunction)NoFloat,	/* PEXFreePhigsWks */
    /*  62	*/ (RequestFunction)CheckFloat, /* PEXGetWksInfo */
    /*  63	*/ (RequestFunction)NoFloat,	/* PEXGetDynamics */
    /*  64	*/ (RequestFunction)CheckFloat, /* PEXGetViewRep */
    /*  65	*/ (RequestFunction)NoFloat,	/* PEXRedrawAllStructures */
    /*  66	*/ (RequestFunction)NoFloat,	/* PEXUpdateWorkstation */
    /*  67	*/ (RequestFunction)NoFloat,	/* PEXRedrawClipRegion */
    /*  68	*/ (RequestFunction)NoFloat,	/* PEXExecuteDeferredActions */
    /*  69	*/ (RequestFunction)NoFloat,	/* PEXSetViewPriority */
    /*  70	*/ (RequestFunction)NoFloat,	/* PEXSetDisplayUpdateMode */
    /*  71	*/ (RequestFunction)CheckFloat, /* PEXMapDCtoWC */
    /*  72	*/ (RequestFunction)CheckFloat, /* PEXMapWCtoDC */
    /*  73	*/ (RequestFunction)CheckFloat, /* PEXSetViewRep */
    /*  74	*/ (RequestFunction)CheckFloat, /* PEXSetWksWindow */
    /*  75	*/ (RequestFunction)CheckFloat, /* PEXSetWksViewport */
    /*  76	*/ (RequestFunction)NoFloat,	/* PEXSetHlhsrMode */
    /*  77	*/ (RequestFunction)NoFloat,	/* PEXSetWksBufferMode */
    /*  78	*/ (RequestFunction)CheckFloat, /* PEXPostStructure */
    /*  79	*/ (RequestFunction)NoFloat,	/* PEXUnpostStructure */
    /*  80	*/ (RequestFunction)NoFloat,	/* PEXUnpostAllStructures */
    /*  81	*/ (RequestFunction)NoFloat,	/* PEXGetWksPostings */
    /*  82	*/ (RequestFunction)CheckFloat, /* PEXGetPickDevice */
    /*  83	*/ (RequestFunction)CheckFloat, /* PEXChangePickDevice */
    /*  84	*/ (RequestFunction)NoFloat,	/* PEXCreatePickMeasure */
    /*  85	*/ (RequestFunction)NoFloat,	/* PEXFreePickMeasure */
    /*  86	*/ (RequestFunction)NoFloat,	/* PEXGetPickMeasure */
    /*  87	*/ (RequestFunction)HackFloat,	/* PEXUpdatePickMeasure */
    /*  88	*/ (RequestFunction)NoFloat,	/* PEXOpenFont */
    /*  89	*/ (RequestFunction)NoFloat,	/* PEXCloseFont */
    /*  90	*/ (RequestFunction)NoFloat,	/* PEXQueryFont */
    /*  91	*/ (RequestFunction)NoFloat,	/* PEXListFonts */
    /*  92	*/ (RequestFunction)NoFloat,	/* PEXListFontsWithInfo */
    /*  93	*/ (RequestFunction)CheckFloat, /* PEXQueryTextExtents */
    /*  94	*/ (RequestFunction)NoFloat,	/* PEXMatchRendererTargets */
    /*  95	*/ (RequestFunction)NoFloat,	/* PEXEscape */
    /*  96	*/ (RequestFunction)NoFloat,	/* PEXEscapeWithReply */
    /*  97	*/ (RequestFunction)NoFloat,	/* PEXRenderElements */
    /*  98	*/ (RequestFunction)NoFloat,	/* PEXAccumulateState */
    /*  99	*/ (RequestFunction)CheckFloat, /* PEXBeginPickOne */
    /* 100	*/ (RequestFunction)NoFloat,	/* PEXEndPickOne */
    /* 101	*/ (RequestFunction)CheckFloat, /* PEXPickOne */
    /* 102	*/ (RequestFunction)CheckFloat, /* PEXBeginPickAll */
    /* 103	*/ (RequestFunction)NoFloat,	/* PEXEndPickAll */
    /* 104	*/ (RequestFunction)CheckFloat	/* PEXPickAll */
};
