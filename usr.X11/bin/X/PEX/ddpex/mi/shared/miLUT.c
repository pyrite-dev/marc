/* $XConsortium: miLUT.c,v 5.1 91/02/16 09:56:16 rws Exp $ */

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

#include "miLUT.h"
#include "pexUtils.h"
#include "PEX.h"
#include "PEXErr.h"
#include "PEXprotost.h"

/*  Level 4 Shared Resources  */
/* General Lookup Table Procedures */

/* A flag to know if predefined entries are initialized.
 * Most of them can't be automatically initialized because
 * they contain unions, so they are set dynamically
 * The flag is initialized in ddpexInit()
 */
int predef_initialized;

/* used by other LUT modules */
unsigned colour_type_sizes[] = {
    sizeof(ddIndexedColour),
    sizeof(ddRgbFloatColour),
    sizeof(ddCieColour),
    sizeof(ddHsvColour),
    sizeof(ddHlsColour),
    sizeof(ddRgb8Colour),
    sizeof(ddRgb16Colour)};

static void InitializePDEs(void);

static unsigned entry_size[] = {
    0,				   /* dummy so table type indexes into table */
    sizeof(miLineBundleEntry),	   /* line bundle */
    sizeof(miMarkerBundleEntry),   /* marker bundle */
    sizeof(miTextBundleEntry),	   /* text bundle */
    sizeof(miInteriorBundleEntry), /* interior bundle */
    sizeof(miEdgeBundleEntry),	   /* edge bundle */
    sizeof(miPatternEntry),	   /* pattern table */
    sizeof(miTextFontEntry),	   /* font table */
    sizeof(miColourEntry),	   /* colour table */
    sizeof(miViewEntry),	   /* view table */
    sizeof(miLightEntry),	   /* light table */
    sizeof(miDepthCueEntry),	   /* depth cue table */
    sizeof(miColourApproxEntry),   /* colour approx table */
};

/*++
 |
 |  Function Name:	CreateLUT
 |
 |  Function Description:
 |	 Handles the PEXCreateLookupTable request.
 |
 |  Note(s):
	dipex checks for bad id, drawable, table type
 |
 --*/

/* create procs are called through this table instead of through
 * ops table in lut header.
 */
extern ddpex43rtn LineBundleLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    MarkerBundleLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    TextBundleLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    InteriorBundleLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    EdgeBundleLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    PatternLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    TextFontLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    ColourLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    ViewLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    LightLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    DepthCueLUT_create(diLUTHandle pLUT, miLUTHeader* pheader),
    ColourApproxLUT_create(diLUTHandle pLUT, miLUTHeader* pheader);

miLUTCreateProc createLUTtable[] = {
    LineBundleLUT_create,
    MarkerBundleLUT_create,
    TextBundleLUT_create,
    InteriorBundleLUT_create,
    EdgeBundleLUT_create,
    PatternLUT_create,
    TextFontLUT_create,
    ColourLUT_create,
    ViewLUT_create,
    LightLUT_create,
    DepthCueLUT_create,
    ColourApproxLUT_create,
};

ddpex43rtn
CreateLUT(DrawablePtr pDrawable, diLUTHandle pLUT) {
	miLUTHeader* pheader;
	ddUSHORT     LUTtype = pLUT->lutType;
	ddpex43rtn   err;

#ifdef DDTEST
	ErrorF("\nCreateLUT %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	pLUT->deviceData = NULL;

	if((pheader = (miLUTHeader*)xalloc(sizeof(miLUTHeader))) == NULL)
		return (BadAlloc);

	/* the id and table type are already in the di resource structure */
	pheader->freeFlag = MI_FALSE;

	/* set drawable example and type which supports this drawable */
	MI_SETDRAWEXAMPLE(pDrawable, &(pheader->drawExample));
	MI_WHICHDRAW(pDrawable, pheader->drawType);

	if(!(pheader->wksRefList = puCreateList(DD_WKS))) {
		xfree(pheader);
		return (BadAlloc);
	}

	if(!(pheader->rendRefList = puCreateList(DD_RENDERER))) {
		puDeleteList(pheader->wksRefList);
		xfree(pheader);
		return (BadAlloc);
	}

	/*
	 * now create the predefined entries. for now,
	 * predefined entries don't depend on the drawable type.  If they every
	 * do, make the pde vars a 2-d array - the first dimension based on
	 * drawable type and the second one the entries for that drawable type.
	 * (see InquireEnumTypeInfo for an example of this)
	 */
	if(!predef_initialized) {
		InitializePDEs();
		predef_initialized = 1;
	}

	err = Success;
	err = createLUTtable[LUTtype - 1](pLUT, pheader);
	if(err != Success) {
		MILUT_DESTROY_HEADER(pheader);
	}

	return (err);

} /* CreateLUT */

ddpex43rtn
FreeLUT(diLUTHandle pLUT, ddResourceId LUTid) {
	MILUT_DEFINE_HEADER(pLUT, pheader);

#ifdef DDTEST
	ErrorF("\nFreeLUT %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	pheader->freeFlag = MI_TRUE;
	pLUT->id	  = PEXAlreadyFreed;
	MILUT_CHECK_DESTROY(pLUT, pheader);

	return (Success);
} /* FreeLUT */

/*++
 |
 |  Function Name:	CopyLUT
 |
 |  Function Description:
 |	 Handles the PEXCopyLookupTable request.
 |
 |  Note(s):
	dipex checks for bad ids
 |
 --*/

#define COMPARE_DRAWABLE_EXAMPLES(Ex1, Ex2, Op) \
	((Ex1).type Op(Ex2).type) && ((Ex1).depth Op(Ex2).depth) && ((Ex1).rootDepth Op(Ex2).rootDepth)

ddpex43rtn
CopyLUT(diLUTHandle pSrcLUT, diLUTHandle pDestLUT) {
	MILUT_DEFINE_HEADER(pSrcLUT, srcHeader);
	MILUT_DEFINE_HEADER(pDestLUT, destHeader);

#ifdef DDTEST
	ErrorF("\nCopyLUT src %d type %d\n", pSrcLUT->id, pSrcLUT->lutType);
	ErrorF("\nCopyLUT dest %d type %d\n", pDestLUT->id, pDestLUT->lutType);
#endif

	if(pSrcLUT->lutType != pDestLUT->lutType)
		return (BadMatch);

	/* compare the drawable examples. */
	/*
	 * Here's one way
	 *
	 *  if (! (COMPARE_DRAWABLE_EXAMPLES(srcHeader->drawExample,
	 *		                     destHeader->drawExample,==))
	 *
	 * (see the macro definition above; it compares most of the struct members)
	 * but the one below is more restrictive, I think (it probably means both
	 * drawables are on the same framebuffer) and is likely safe for now.
	 */
	if(srcHeader->drawExample.rootVisual != destHeader->drawExample.rootVisual)
		return (BadMatch);

	return (((miLUTCopyProc)srcHeader->ops[MILUT_REQUEST_OP(PEX_CopyLookupTable)])(pSrcLUT, pDestLUT));
} /* CopyLUT */

/*++
 |
 |  Function Name:	InquireLUTInfo
 |
 |  Function Description:
 |	 Handles the PEXGetTableInfo request.
 |
 |  Note(s):
	dipex checks for bad drawable id and type
 |
 --*/
extern ddpex43rtn LineBundleLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    MarkerBundleLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    TextBundleLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    InteriorBundleLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    EdgeBundleLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    PatternLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    TextFontLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    ColourLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    ViewLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    LightLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    DepthCueLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo),
    ColourApproxLUT_inq_info(DrawablePtr pDrawable, ddTableInfo* pLUTinfo);

miLUTInqInfoProc inq_info_LUTtable[] = {
    LineBundleLUT_inq_info,
    MarkerBundleLUT_inq_info,
    TextBundleLUT_inq_info,
    InteriorBundleLUT_inq_info,
    EdgeBundleLUT_inq_info,
    PatternLUT_inq_info,
    TextFontLUT_inq_info,
    ColourLUT_inq_info,
    ViewLUT_inq_info,
    LightLUT_inq_info,
    DepthCueLUT_inq_info,
    ColourApproxLUT_inq_info,
};

ddpex43rtn
InquireLUTInfo(DrawablePtr pDrawable, ddUSHORT LUTtype,
	       ddTableInfo* pLUTinfo) {

#ifdef DDTEST
	ErrorF("\nInquireLUTInfo type %d\n", LUTtype);
#endif

	return (inq_info_LUTtable[LUTtype - 1](pDrawable, pLUTinfo));
} /* InquireLUTInfo */

ddpex43rtn
InquireLUTPredEntries(DrawablePtr pDrawable, ddUSHORT LUTtype,
		      ddTableIndex start, ddUSHORT count, ddULONG* pNumEntries,
		      ddBufferPtr pBuffer) {
	ddLUTResource lut;
	ddpex43rtn    err43;
	unsigned long hdrSiz	 = pBuffer->pBuf - pBuffer->pHead;
	unsigned long dataSiz	 = 0;
	int	      reply_size = entry_size[LUTtype] * count;
	int	      i;
	ddUSHORT      status;

#ifdef DDTEST
	ErrorF("\nInquireLUTPredEntries type %d\n", LUTtype);
#endif

	*pNumEntries	  = 0;
	pBuffer->dataSize = 0;

	/*
	 * reply_size is an upper-bound on the size of the stuff that
	 * will actually be returned, so once we do this, InquireLUTEntry
	 * shouldn't have to reallocate the buffer
	 */
	PU_CHECK_BUFFER_SIZE(pBuffer, reply_size);

	/*
	 * CreateLUT and InquireLUTEntries have a lot of smarts about
	 * predefined entries and default entries, so use them.
	 */
	lut.id	    = 0;
	lut.lutType = LUTtype;
	if((err43 = CreateLUT(pDrawable, &lut)) != Success)
		return (err43);

	/* see if start and count are in range of predefined entries
	 * or if entry 0 is requested for table which doesn't use 0
	 */
#if 0
    if (( start < MILUT_PREMIN(MILUT_HEADER(&lut)) ) || 
	( (start + count - 1) > MILUT_PREMAX(MILUT_HEADER(&lut)) ) ||
        ( !start && MILUT_START_INDEX(MILUT_HEADER(&lut)) ))
    {
        MILUT_DESTROY_HEADER((miLUTHeader *) lut.deviceData);
	return(BadValue);
    }
#endif

	for(i = 0; i < count; i++) {
		/* call get entry op instead of calling InquireLUTEntry */
		err43 = ((miLUTGetEntryProc)MILUT_HEADER(&lut)->ops[MILUT_REQUEST_OP(PEX_GetTableEntry)])(&lut, i + start, PEXSetValue, &status, pBuffer);

		if(err43 != Success) {
			/* reset data buffer pointer */
			pBuffer->pBuf	  = pBuffer->pHead + hdrSiz;
			pBuffer->dataSize = 0;
			return (err43);
		}

		/*
		 * move data buffer pointer to put next entry after the one just
		 * gotten
		 */
		dataSiz += pBuffer->dataSize;
		pBuffer->pBuf = pBuffer->pHead + hdrSiz + dataSiz;
	}

	/* reset data buffer pointer */
	pBuffer->pBuf	  = pBuffer->pHead + hdrSiz;
	pBuffer->dataSize = dataSiz;
	*pNumEntries	  = count;

	MILUT_DESTROY_HEADER((miLUTHeader*)lut.deviceData);

	return (Success);
} /* InquireLUTPredEntries */

ddpex43rtn
InquireLUTIndices(diLUTHandle pLUT, ddULONG* pNumIndices,
		  ddBufferPtr pBuffer) {
#ifdef DDTEST
	ErrorF("\nInquireLUTIndices %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	*pNumIndices = 0;
	return (((miLUTGetIndicesProc)MILUT_HEADER(pLUT)->ops[MILUT_REQUEST_OP(PEX_GetDefinedIndices)])(pLUT, pNumIndices, pBuffer));
} /* InquireLUTIndices */

ddpex43rtn
InquireLUTEntry(diLUTHandle pLUT, ddTableIndex index, ddUSHORT valueType,
		ddUSHORT* pStatus, ddBufferPtr pBuffer) {
#ifdef DDTEST
	ErrorF("\nInquireLUTEntry %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	*pStatus	  = PEXDefaultEntry;
	pBuffer->dataSize = 0;

	/* see if entry 0 is requested for table which doesn't use 0 */
	if(!index && MILUT_START_INDEX(MILUT_HEADER(pLUT)))
		return (BadValue);

	if((valueType != PEXRealizedValue) && (valueType != PEXSetValue))
		return (BadValue);

	return (((miLUTGetEntryProc)MILUT_HEADER(pLUT)->ops[MILUT_REQUEST_OP(PEX_GetTableEntry)])(pLUT, index, valueType, pStatus, pBuffer));
} /* InquireLUTEntry */

ddpex43rtn
InquireLUTEntries(diLUTHandle pLUT, ddTableIndex start, ddUSHORT count,
		  ddUSHORT valueType, ddULONG* pNumEntries, ddBufferPtr pBuffer) {
	unsigned long hdrSiz	 = pBuffer->pBuf - pBuffer->pHead;
	unsigned long dataSiz	 = 0;
	int	      reply_size = entry_size[MILUT_TYPE(pLUT)] * count;
	int	      i;
	ddUSHORT      status;
	ddpex43rtn    err;

	/*
	 * reply_size is an upper-bound on the size of the stuff that
	 * will actually be returned, so once we do this, InquireLUTEntry
	 * shouldn't have to reallocate the buffer
	 */

	*pNumEntries = 0;
	PU_CHECK_BUFFER_SIZE(pBuffer, reply_size);

	/* see if entry 0 is requested for table which doesn't use 0
	 * or if start + count is greater than 65535
	 */
	if((!start && MILUT_START_INDEX(MILUT_HEADER(pLUT))) ||
	   ((ddULONG)(start + count) > MILUT_MAX_INDEX))
		return (BadValue);

	if((valueType != PEXRealizedValue) && (valueType != PEXSetValue))
		return (BadValue);

	for(i = 0; i < count; i++) {
		/* call get entry op instead of calling InquireLUTEntry */
		err = ((miLUTGetEntryProc)MILUT_HEADER(pLUT)->ops[MILUT_REQUEST_OP(PEX_GetTableEntry)])(pLUT, i + start, valueType, &status, pBuffer);

		if(err != Success) {
			/* reset data buffer pointer */
			pBuffer->pBuf	  = pBuffer->pHead + hdrSiz;
			pBuffer->dataSize = 0;
			return (err);
		}

		/*
		 * move data buffer pointer to put next entry after the one just
		 * gotten
		 */
		dataSiz += pBuffer->dataSize;
		pBuffer->pBuf = pBuffer->pHead + hdrSiz + dataSiz;
	}

	/* reset data buffer pointer */
	pBuffer->pBuf	  = pBuffer->pHead + hdrSiz;
	pBuffer->dataSize = dataSiz;
	*pNumEntries	  = count;

	return (Success);
} /* InquireLUTEntries */

ddpex43rtn
SetLUTEntries(diLUTHandle pLUT, ddTableIndex start, ddUSHORT numEntries,
	      ddPointer pEntries) {

#ifdef DDTEST
	ErrorF("\nSetLUTEntries %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	/* see if entry 0 is requested for table which doesn't use 0
	 * or if start + count is greater than 65535
	 */
	if((!start && MILUT_START_INDEX(MILUT_HEADER(pLUT))) ||
	   ((ddULONG)(start + numEntries) > MILUT_MAX_INDEX))
		return (BadValue);

	return (((miLUTSetEntriesProc)MILUT_HEADER(pLUT)->ops[MILUT_REQUEST_OP(PEX_SetTableEntries)])(pLUT, start, numEntries, pEntries));
} /* SetLUTEntries */

/*++
 |
 |  Function Name:	DeleteLUTEntries
 |
 |  Function Description:
 |	 Handles the PEXDeleteTableEntries request.
 |
 |  Note(s):
 |
 --*/

#define SETSTATUS(ptr, value) \
	for(i = start; i < end; i++, (ptr)++) \
	(ptr)->entry_info.status = (value)

ddpex43rtn
DeleteLUTEntries(diLUTHandle pLUT, ddUSHORT start, ddUSHORT numEntries) {

#ifdef DDTEST
	ErrorF("\nDeleteLUTEntries %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	/* see if start + count is greater than 65535
	 * or if entry 0 is requested for table which doesn't use 0
	 */
	if(((ddULONG)(numEntries + start) > MILUT_MAX_INDEX) ||
	   (!start && MILUT_START_INDEX(MILUT_HEADER(pLUT))))
		return (BadValue);

	return (((miLUTDelEntriesProc)MILUT_HEADER(pLUT)->ops[MILUT_REQUEST_OP(PEX_DeleteTableEntries)])(pLUT, start, numEntries));
} /* DeleteLUTEntries */

ddpex43rtn
UpdateLUTRefs(diLUTHandle pLUT, diResourceHandle pResource,
	      ddResourceType which, ddAction action) {
	miLUTHeader* pheader = (miLUTHeader*)pLUT->deviceData;

#ifdef DDTEST
	ErrorF("\nUpdateLUTRefs %d type %d\n", pLUT->id, pLUT->lutType);
#endif

	switch(which) {
	case WORKSTATION_RESOURCE:
		if(action == ADD) {
			if(puAddToList((ddPointer)&pResource, (ddULONG)1, pheader->wksRefList) == MI_ALLOCERR)
				return (BadAlloc);
		} else
			puRemoveFromList((ddPointer)&pResource, pheader->wksRefList);
		break;

	case RENDERER_RESOURCE:
		if(action == ADD) {
			if(puAddToList((ddPointer)&pResource, (ddULONG)1, pheader->rendRefList) == MI_ALLOCERR)
				return (BadAlloc);
		} else
			puRemoveFromList((ddPointer)&pResource, pheader->rendRefList);
		break;

	default: /* better not get here */
		return (BadValue);
		break;
	}

	MILUT_CHECK_DESTROY(pLUT, pheader);
	return (Success);
} /* UpdateLUTRefs */

ddpex43rtn
MatchLUTDrawable(diLUTHandle pLUT, DrawablePtr pDrawable) {
	miLUTHeader* pheader = (miLUTHeader*)pLUT->deviceData;

	if((pheader->drawExample.type == pDrawable->type) &&
	   (pheader->drawExample.depth == pDrawable->depth) &&
	   (pheader->drawExample.rootDepth == pDrawable->pScreen->rootDepth) &&
	   (pheader->drawExample.rootVisual == pDrawable->pScreen->rootVisual))
		return (Success);
	else
		return (BadMatch);
}

static void
InitializePDEs(void) {
	extern void LineBundleLUT_init_pde(void);
	extern void MarkerBundleLUT_init_pde(void);
	extern void TextBundleLUT_init_pde(void);
	extern void InteriorBundleLUT_init_pde(void);
	extern void EdgeBundleLUT_init_pde(void);
	extern void PatternLUT_init_pde(void);
	extern void TextFontLUT_init_pde(void);
	extern void ColourLUT_init_pde(void);
	extern void ViewLUT_init_pde(void);
	extern void LightLUT_init_pde(void);
	extern void DepthCueLUT_init_pde(void);
	extern void ColourApproxLUT_init_pde(void);

	LineBundleLUT_init_pde();
	MarkerBundleLUT_init_pde();
	TextBundleLUT_init_pde();
	InteriorBundleLUT_init_pde();
	EdgeBundleLUT_init_pde();
	PatternLUT_init_pde();
	TextFontLUT_init_pde();
	ColourLUT_init_pde();
	ViewLUT_init_pde();
	LightLUT_init_pde();
	DepthCueLUT_init_pde();
	ColourApproxLUT_init_pde();
}

extern ddpex43rtn LineBundleLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    MarkerBundleLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    TextBundleLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    InteriorBundleLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    EdgeBundleLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    PatternLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    TextFontLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    ColourLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    ViewLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    LightLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    DepthCueLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry),
    ColourApproxLUT_inq_entry_address(ddUSHORT LUTtype, diLUTHandle pLUT, ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry);

miLUTInqEntryAddrProc inq_entry_address_LUTtable[] = {
    LineBundleLUT_inq_entry_address,
    MarkerBundleLUT_inq_entry_address,
    TextBundleLUT_inq_entry_address,
    InteriorBundleLUT_inq_entry_address,
    EdgeBundleLUT_inq_entry_address,
    PatternLUT_inq_entry_address,
    TextFontLUT_inq_entry_address,
    ColourLUT_inq_entry_address,
    ViewLUT_inq_entry_address,
    LightLUT_inq_entry_address,
    DepthCueLUT_inq_entry_address,
    ColourApproxLUT_inq_entry_address,
};

ddpex43rtn
InquireLUTEntryAddress(ddUSHORT LUTtype, diLUTHandle pLUT,
		       ddTableIndex index, ddUSHORT* pStatus, ddPointer* ppEntry) {
#ifdef DDTEST
	ErrorF("\nInquireLUTEntryAddress %d type \n", LUTtype);
#endif

	return (inq_entry_address_LUTtable[LUTtype - 1](LUTtype, pLUT, index, pStatus, ppEntry));
} /* InquireLUTEntryAddress */
