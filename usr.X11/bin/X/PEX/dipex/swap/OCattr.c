/* $XConsortium: OCattr.c,v 5.4 91/07/19 17:14:01 hersh Exp $ */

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
#include "misc.h"
#include "PEX.h"
#include "PEXproto.h"
#include "PEXprotost.h"
#include "pexError.h"
#include "pexSwap.h"
#include "pex_site.h"
#include "ddpex.h"
#include "pexLookup.h"
#include "convertStr.h"

#undef LOCAL_FLAG
#define LOCAL_FLAG
#include "OCattr.h"

ErrorCode
SwapPEXMarkerType(pexSwap* swapPtr, pexMarkerType* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->markerType);
}

ErrorCode
SwapPEXMarkerScale(pexSwap* swapPtr, pexMarkerScale* strmPtr) {
	SWAP_FLOAT(strmPtr->scale);
}

ErrorCode
SwapPEXMarkerColourIndex(pexSwap* swapPtr, pexMarkerColourIndex* strmPtr) {
	SWAP_TABLE_INDEX(strmPtr->index);
}

ErrorCode
SwapPEXMarkerBundleIndex(pexSwap* swapPtr, pexMarkerBundleIndex* strmPtr) {
	SWAP_TABLE_INDEX(strmPtr->index);
}

ErrorCode
SwapPEXAtextStyle(pexSwap* swapPtr, pexAtextStyle* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->style);
}

ErrorCode
SwapPEXTextPrecision(pexSwap* swapPtr, pexTextPrecision* strmPtr) {
	SWAP_CARD16(strmPtr->precision);
}

ErrorCode
SwapPEXCharExpansion(pexSwap* swapPtr, pexCharExpansion* strmPtr) {
	SWAP_FLOAT(strmPtr->expansion);
}

ErrorCode
SwapPEXCharSpacing(pexSwap* swapPtr, pexCharSpacing* strmPtr) {
	SWAP_FLOAT(strmPtr->spacing);
}

ErrorCode
SwapPEXCharHeight(pexSwap* swapPtr, pexCharHeight* strmPtr) {
	SWAP_FLOAT(strmPtr->height);
}

/* typedef pexCharHeight pexAtextHeight;*/

ErrorCode
SwapPEXCharUpVector(pexSwap* swapPtr, pexCharUpVector* strmPtr) {
	SWAP_VECTOR2D(strmPtr->up);
}

/* typedef pexCharUpVector pexAtextUpVector; */

ErrorCode
SwapPEXTextPath(pexSwap* swapPtr, pexTextPath* strmPtr) {
	SWAP_CARD16(strmPtr->path);
}

/* typedef pexTextPath pexAtextPath;*/

ErrorCode
SwapPEXTextAlignment(pexSwap* swapPtr, pexTextAlignment* strmPtr) {
	SWAP_TEXT_ALIGN_DATA(strmPtr->alignment);
}

/* typedef pexTextAlignment pexAtextAlignment;*/

ErrorCode
SwapPEXLineType(pexSwap* swapPtr, pexLineType* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->lineType);
}

ErrorCode
SwapPEXLineWidth(pexSwap* swapPtr, pexLineWidth* strmPtr) {
	SWAP_FLOAT(strmPtr->width);
}

ErrorCode
SwapPEXLineColourIndex(pexSwap* swapPtr, pexLineColourIndex* strmPtr) {
	SWAP_TABLE_INDEX(strmPtr->index);
}

ErrorCode
SwapPEXCurveApproximation(pexSwap* swapPtr, pexCurveApproximation* strmPtr) {

	SWAP_CURVE_APPROX(strmPtr->approx);
}

ErrorCode
SwapPEXPolylineInterp(pexSwap* swapPtr, pexPolylineInterp* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->polylineInterp);
}

ErrorCode
SwapPEXInteriorStyle(pexSwap* swapPtr, pexInteriorStyle* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->interiorStyle);
}

/* typedef pexInteriorStyle pexBfInteriorStyle;*/

ErrorCode
SwapPEXSurfaceColourIndex(pexSwap* swapPtr, pexSurfaceColourIndex* strmPtr) {
	SWAP_TABLE_INDEX(strmPtr->index);
}

/* typedef pexSurfaceColourIndex pexBfSurfaceColourIndex;*/
/* typedef pexSurfaceColour pexBfSurfaceColour;*/

ErrorCode
SwapPEXSurfaceReflModel(pexSwap* swapPtr, pexSurfaceReflModel* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->reflectionModel);
}

/* typedef pexSurfaceReflModel pexBfSurfaceReflModel;*/

ErrorCode
SwapPEXSurfaceInterp(pexSwap* swapPtr, pexSurfaceInterp* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->surfaceInterp);
}

/* typedef pexSurfaceInterp pexBfSurfaceInterp;*/

ErrorCode
SwapPEXSurfaceApproximation(pexSwap*		     swapPtr,
			    pexSurfaceApproximation* strmPtr) {

	SwapSurfaceApprox(swapPtr, &(strmPtr->approx));
}

ErrorCode
SwapPEXCullingMode(pexSwap* swapPtr, pexCullingMode* strmPtr) {
	SWAP_CULL_MODE(strmPtr->cullMode);
}

ErrorCode
SwapPEXDistinguishFlag(pexSwap* swapPtr, pexDistinguishFlag* strmPtr) {
	SWAP_CARD16(strmPtr->distinguish);
}

ErrorCode
SwapPEXPatternSize(pexSwap* swapPtr, pexPatternSize* strmPtr) {
	SWAP_COORD2D(strmPtr->size);
}

ErrorCode
SwapPEXPatternRefPt(pexSwap* swapPtr, pexPatternRefPt* strmPtr) {
	SWAP_COORD2D(strmPtr->point);
}

ErrorCode
SwapPEXPatternAttr(pexSwap* swapPtr, pexPatternAttr* strmPtr) {
	SWAP_COORD3D(strmPtr->refPt);
	SWAP_VECTOR3D(strmPtr->vector1);
	SWAP_VECTOR3D(strmPtr->vector2);
}

ErrorCode
SwapPEXSurfaceEdgeFlag(pexSwap* swapPtr, pexSurfaceEdgeFlag* strmPtr) {
}

ErrorCode
SwapPEXSurfaceEdgeType(pexSwap* swapPtr, pexSurfaceEdgeType* strmPtr) {
	SWAP_ENUM_TYPE_INDEX(strmPtr->edgeType);
}

ErrorCode
SwapPEXSurfaceEdgeWidth(pexSwap* swapPtr, pexSurfaceEdgeWidth* strmPtr) {
	SWAP_FLOAT(strmPtr->width);
}

ErrorCode
SwapPEXSetAsfValues(pexSwap* swapPtr, pexSetAsfValues* strmPtr) {
	SWAP_ASF_ATTR(strmPtr->attribute);
}

ErrorCode
SwapPEXLocalTransform(pexSwap* swapPtr, pexLocalTransform* strmPtr) {
	SWAP_COMPOSITION(strmPtr->compType);
	SWAP_MATRIX(strmPtr->matrix);
}

ErrorCode
SwapPEXLocalTransform2D(pexSwap* swapPtr, pexLocalTransform2D* strmPtr) {
	SWAP_COMPOSITION(strmPtr->compType);
	SWAP_MATRIX_3X3(strmPtr->matrix3X3);
}

ErrorCode
SwapPEXGlobalTransform(pexSwap* swapPtr, pexGlobalTransform* strmPtr) {
	SWAP_MATRIX(strmPtr->matrix);
}

ErrorCode
SwapPEXGlobalTransform2D(pexSwap* swapPtr, pexGlobalTransform2D* strmPtr) {
	SWAP_MATRIX_3X3(strmPtr->matrix3X3);
}

ErrorCode
SwapPEXModelClip(pexSwap* swapPtr, pexModelClip* strmPtr) {
}

ErrorCode
SwapPEXRestoreModelClip(pexSwap* swapPtr, pexRestoreModelClip* strmPtr) {
}

ErrorCode
SwapPEXLightState(pexSwap* swapPtr, pexLightState* strmPtr) {
	int	i;
	CARD16* light;

	SWAP_CARD16(strmPtr->numEnable);
	SWAP_CARD16(strmPtr->numDisable);

	for(i = 0, light = (CARD16*)(strmPtr + 1); i < strmPtr->numEnable; i++, light++)
		SWAP_CARD16((*light));

	/* skip pad if there */
	if(strmPtr->numEnable & 0x1) light++;

	for(i = 0; i < strmPtr->numDisable; i++, light++)
		SWAP_CARD16((*light));
}

ErrorCode
SwapPEXPickId(pexSwap* swapPtr, pexPickId* strmPtr) {
	SWAP_CARD32(strmPtr->pickId);
}

ErrorCode
SwapPEXHlhsrIdentifier(pexSwap* swapPtr, pexHlhsrIdentifier* strmPtr) {
	SWAP_CARD32(strmPtr->hlhsrID);
}

ErrorCode
SwapPEXExecuteStructure(pexSwap* swapPtr, pexExecuteStructure* strmPtr) {
	SWAP_STRUCTURE(strmPtr->id);
}

ErrorCode
SwapPEXLabel(pexSwap* swapPtr, pexLabel* strmPtr) {
	SWAP_CARD32(strmPtr->label);
}

ErrorCode
SwapPEXApplicationData(pexSwap* swapPtr, pexApplicationData* strmPtr) {
	SWAP_CARD16(strmPtr->numElements);
}

ErrorCode
SwapPEXGse(pexSwap* swapPtr, pexGse* strmPtr) {
	SWAP_CARD32(strmPtr->id);
	SWAP_CARD16(strmPtr->numElements);
}

ErrorCode
SwapPEXRenderingColourModel(pexSwap*		     swapPtr,
			    pexRenderingColourModel* strmPtr) {
	SWAP_CARD16(strmPtr->model);
}

ErrorCode
SwapPEXOCUnused(pexSwap* swapPtr, pexElementInfo* strmPtr) {
}

unsigned char*
SwapCoord4DList(pexSwap* swapPtr, pexCoord4D* ptr, CARD32 num) {
	pexCoord4D* pc;
	int	    i;
	for(i = 0, pc = (pexCoord4D*)ptr; i < num; i++, pc++)
		SWAP_COORD4D((*pc));
	return (unsigned char*)pc;
}

unsigned char*
SwapCoord3DList(pexSwap* swapPtr, pexCoord3D* ptr, CARD32 num) {
	pexCoord3D* pc;
	int	    i;
	for(i = 0, pc = ptr; i < num; i++, pc++)
		SWAP_COORD3D((*pc));
	return (unsigned char*)pc;
}

unsigned char*
SwapCoord2DList(pexSwap* swapPtr, pexCoord2D* ptr, CARD32 num) {
	pexCoord2D* pc;
	int	    i;
	for(i = 0, pc = (pexCoord2D*)ptr; i < num; i++, pc++)
		SWAP_COORD2D((*pc));
	return (unsigned char*)pc;
}

unsigned char*
SwapColour(pexSwap* swapPtr, pexColour* pc, pexEnumTypeIndex form) {
	unsigned char* ptr = (unsigned char*)pc;

	switch(form) {

	case PEXIndexedColour:
	{
		SWAP_INDEXED_COLOUR(pc->format.indexed);
		ptr += sizeof(pexIndexedColour);
		break;
	}

	case PEXRgbFloatColour:
	{
		SWAP_RGB_FLOAT_COLOUR(pc->format.rgbFloat);
		ptr += sizeof(pexRgbFloatColour);
		break;
	}

	case PEXCieFloatColour:
	{
		SWAP_CIE_COLOUR(pc->format.cieFloat);
		ptr += sizeof(pexCieColour);
		break;
	}

	case PEXHsvFloatColour:
	{
		SWAP_HSV_COLOUR(pc->format.hsvFloat);
		ptr += sizeof(pexHsvColour);
		break;
	}

	case PEXHlsFloatColour:
	{
		SWAP_HLS_COLOUR(pc->format.hlsFloat);
		ptr += sizeof(pexHlsColour);
		break;
	}

	case PEXRgb16Colour:
	{
		SWAP_RGB16_COLOUR(pc->format.rgb16);
		ptr += sizeof(pexRgb16Colour);
		break;
	}
	case PEXRgb8Colour:
	{
		ptr += sizeof(pexRgb8Colour);
		break;
	}
	}
	return (ptr);
}

void SwapHalfSpace(pexSwap* swapPtr, pexHalfSpace* ph) {
	SWAP_COORD3D(ph->point);
	SWAP_VECTOR3D(ph->vector);
}

void SwapHalfSpace2D(pexSwap* swapPtr, pexHalfSpace2D* ph) {
	SWAP_COORD2D(ph->point);
	SWAP_VECTOR2D(ph->vector);
}

unsigned char*
SwapOptData(pexSwap* swapPtr, unsigned char* po,
	    pexBitmaskShort vertexAttribs, pexColourType colourType) {
	if(vertexAttribs & PEXGAColour) {
		switch(colourType) {

		case PEXIndexedColour:
		{
			pexIndexedColour* pc = (pexIndexedColour*)po;
			SWAP_INDEXED_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}

		case PEXRgbFloatColour:
		{
			pexRgbFloatColour* pc = (pexRgbFloatColour*)po;
			SWAP_RGB_FLOAT_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}

		case PEXCieFloatColour:
		{
			pexCieColour* pc = (pexCieColour*)po;
			SWAP_CIE_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}

		case PEXHsvFloatColour:
		{
			pexHsvColour* pc = (pexHsvColour*)po;
			SWAP_HSV_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}

		case PEXHlsFloatColour:
		{
			pexHlsColour* pc = (pexHlsColour*)po;
			SWAP_HLS_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}

		case PEXRgb8Colour:
		{
			pexRgb8Colour* pc = (pexRgb8Colour*)po;
			po		  = (unsigned char*)(pc + 1);
			break;
		}

		case PEXRgb16Colour:
		{
			pexRgb16Colour* pc = (pexRgb16Colour*)po;
			SWAP_RGB16_COLOUR((*pc));
			po = (unsigned char*)(pc + 1);
			break;
		}
		}
	};

	if(vertexAttribs & PEXGANormal) {
		pexCoord3D* pn = (pexCoord3D*)po;
		SWAP_VECTOR3D((*pn));
		po = (unsigned char*)(pn + 1);
	};

	if(vertexAttribs & PEXGAEdges) {
		CARD16* pe = (CARD16*)po;
		SWAP_CARD16((*pe));
		po = (unsigned char*)(pe + 2); /* padding too */
	};

	return (po);
}

unsigned char*
SwapVertex(pexSwap* swapPtr, pexVertex* pv, pexBitmaskShort vertexAttribs,
	   pexColourType colourType) {
	CARD8* ptr;
	SWAP_COORD3D((pv->point));

	ptr = SwapOptData(swapPtr, (unsigned char*)(pv + 1), vertexAttribs,
			  colourType);
	return (ptr);
}

void SwapTextAlignmentData(pexSwap* swapPtr, pexTextAlignmentData* ptr) {
	SWAP_TEXT_V_ALIGNMENT(ptr->vertical);
	SWAP_TEXT_H_ALIGNMENT(ptr->horizontal);
}

void SwapIndexedColourList(pexSwap* swapPtr, pexIndexedColour* ptr, CARD32 num) {
	int i;
	for(i = 0; i < (num); i++, ptr++) {
		SWAP_INDEXED_COLOUR((*ptr));
	}
}

void SwapRgbFloatColourList(pexSwap* swapPtr, pexRgbFloatColour* ptr, CARD32 num) {
	int		   i;
	pexRgbFloatColour* pc = ptr;
	for(i = 0; i < (num); i++, pc++) {
		SWAP_RGB_FLOAT_COLOUR((*pc));
	}
}

void SwapSurfaceApprox(pexSwap* swapPtr, pexSurfaceApprox* ptr) {
	SWAP_ENUM_TYPE_INDEX(ptr->approxMethod);
	SWAP_FLOAT(ptr->uTolerance);
	SWAP_FLOAT(ptr->vTolerance);
}

unsigned char*
SwapTrimCurve(pexSwap* swapPtr, pexTrimCurve* pTC) {
	int	       i;
	pexCoord3D*    pc;
	PEXFLOAT*      pf  = 0;
	unsigned char* ptr = 0;
	SWAP_CARD16(pTC->order);
	SWAP_INT16(pTC->approxMethod);
	SWAP_FLOAT(pTC->tolerance);
	SWAP_FLOAT(pTC->tMin);
	SWAP_FLOAT(pTC->tMax);

	/* curveType, numKnots and numCoord are swapped by the calling routines */

	for(i = 0, pf = (PEXFLOAT*)(pTC + 1); i < pTC->numKnots; i++, pf++)
		SWAP_FLOAT((*pf));

	ptr = (unsigned char*)pf;
	if(pTC->type == PEXRational)
		ptr = SwapCoord3DList(swapPtr, (pexCoord3D*)ptr, pTC->numCoord);
	else
		ptr = SwapCoord2DList(swapPtr, (pexCoord2D*)ptr, pTC->numCoord);

	return ptr;
}
