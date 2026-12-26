/* $XConsortium: ddpex4.h,v 5.1 91/02/16 09:57:38 rws Exp $ */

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

#include "ddpex.h"
#include "PEXprotost.h"

#ifndef DDPEX4_H
#define DDPEX4_H

/*  structures for ddPEX Level 4 Workstation Support */

typedef struct {
	DrawablePtr	pDrawable;
	Drawable	drawableId;
	diLUTHandle	pMarkerLUT; /* handles to LUTs and NS */
	diLUTHandle	pTextLUT;
	diLUTHandle	pLineLUT;
	diLUTHandle	pIntLUT;
	diLUTHandle	pEdgeLUT;
	diLUTHandle	pColourLUT;
	diLUTHandle	pDepthCueLUT;
	diLUTHandle	pLightLUT;
	diLUTHandle	pColourAppLUT;
	diLUTHandle	pPatternLUT;
	diLUTHandle	pFontLUT;
	diNSHandle	pHighInclSet;
	diNSHandle	pHighExclSet;
	diNSHandle	pInvisInclSet;
	diNSHandle	pInvisExclSet;
	ddEnumTypeIndex bufferMode;
} ddWksInit;

typedef struct {
	ddBYTE viewRep;
	ddBYTE markerBundle;
	ddBYTE textBundle;
	ddBYTE lineBundle;
	ddBYTE interiorBundle;
	ddBYTE edgeBundle;
	ddBYTE colourTable;
	ddBYTE patternTable;
	ddBYTE wksTransform;
	ddBYTE highlightFilter;
	ddBYTE invisFilter;
	ddBYTE hlhsrMode;
	ddBYTE strModify;
	ddBYTE postStr;
	ddBYTE unpostStr;
	ddBYTE deleteStr;
	ddBYTE refModify;
	ddBYTE bufferModify;
	ddBYTE lightTable;
	ddBYTE depthCueTable;
	ddBYTE colourApproxTable;
} ddWksDynamics;

typedef struct {
	diNSHandle incl;
	diNSHandle excl;
} ddNSPair;

typedef struct {
	ddULONG	  numPairs;
	ddULONG	  maxPairs;
	ddNSPair* pPairs;
} listofNSPair;

typedef struct {
	ddULONG	     id;
	ddUSHORT     status;
	ddCoord3D    position;	    /* search reference position */
	ddFLOAT	     distance;	    /* search distance */
	ddUSHORT     ceiling;	    /* search ceiling */
	ddBOOL	     modelClipFlag; /* model clip flag */
	listofObj*   startPath;	    /* start path */
	listofNSPair normal;
	listofNSPair inverted;
} ddSCStr;

typedef struct {
	ddTableIndex index;
	ddUSHORT     unused;
	ddViewEntry  view;
} ddViewRep;

typedef struct {
	ddUSHORT whence;
	ddUSHORT unused;
	ddLONG	 offset;
} ddElementPos;

typedef struct {
	ddElementPos position1;
	ddElementPos position2;
} ddElementRange;

typedef struct {
	ddSHORT x;
	ddSHORT y;
} ddDeviceCoord2D;

typedef struct {
	ddDeviceCoord2D position;
	ddFLOAT		distance;
} ddPC_DC_HitBox;

typedef ddNpcSubvolume ddPC_NPC_HitVolume;

/* level 4 workstation/structure interface */
extern ddpex4rtn CreateStructure(diStructHandle pStruct);
extern ddpex4rtn CopyStructure(diStructHandle pSrcStruct,
			       diStructHandle pDestStruct);
extern ddpex4rtn DeleteStructure(diStructHandle pStruct, ddResourceId Sid);
extern ddpex4rtn StoreElements(diStructHandle pStruct, ddULONG numOCs,
			       ddElementInfo* pOCs, pexOutputCommandError** ppErr);
extern ddpex4rtn CopyElements(diStructHandle  pSrcStruct,
			      ddElementRange* pSrcRange, diStructHandle pDestStruct,
			      ddElementPos* pDestPosition);
extern ddpex4rtn DeleteElements(diStructHandle	pStruct,
				ddElementRange* pRange);
extern ddpex4rtn DeleteToLabel(diStructHandle pStruct,
			       ddElementPos* pPosition, ddLONG label);
extern ddpex4rtn DeleteBetweenLabels(diStructHandle pStruct, ddLONG label1,
				     ddLONG label2);
extern ddpex4rtn ChangeStructureReferences(diStructHandle pStruct,
					   diStructHandle pNewStruct);
extern ddpex4rtn SetEditMode(diStructHandle pStruct, ddUSHORT editMode);
extern ddpex4rtn SetElementPointer(diStructHandle pStruct,
				   ddElementPos*  pPosition);
extern ddpex4rtn SetElementPointerAtLabel(diStructHandle pStruct,
					  ddLONG label, ddLONG offset);
extern ddpex4rtn ElementSearch(diStructHandle pStruct,
			       ddElementPos* pPosition, ddULONG direction, ddULONG numIncl,
			       ddULONG numExcl, ddUSHORT* pIncls, ddUSHORT* pExcls, ddUSHORT* pStatus,
			       ddULONG* pOffset);
extern ddpex4rtn InquireStructureInfo(ddEnumTypeIndex fpFormat,
				      diStructHandle pStruct, ddBitmask itemMask, ddUSHORT* pEditMode,
				      ddULONG* pElOffset, ddULONG* pNumElements, ddULONG* pLength,
				      ddUSHORT* pHasRefs);
extern ddpex4rtn InquireElementInfo(diStructHandle  pStruct,
				    ddElementRange* pRange, ddULONG* pNumElements, ddBufferPtr pBuffer);
extern ddpex4rtn InquireStructureNetwork(diStructHandle pStruct,
					 ddUSHORT which, ddULONG* pNumSids, ddBufferPtr pBuffer);
extern ddpex4rtn InquireAncestors(diStructHandle pStruct, ddUSHORT pathPart,
				  ddULONG depth, ddULONG* pNumLists, ddBufferPtr pBuffer);
extern ddpex4rtn InquireDescendants(diStructHandle pStruct, ddUSHORT pathPart,
				    ddULONG depth, ddULONG* pNumLists, ddBufferPtr pBuffer);
extern ddpex4rtn InquireElements(diStructHandle	 pStruct,
				 ddElementRange* pRange, ddULONG* pNumOCs, ddBufferPtr pBuffer);
extern ddpex4rtn UpdateStructRefs(diStructHandle   pStruct,
				  diResourceHandle pResource, ddResourceType which, ddAction action);
extern ddpex3rtn RenderElements(ddRendererPtr pRend, diStructHandle pStr,
				ddElementRange* range);
extern ddpex3rtn BeginSearching(ddRendererPtr pRend, ddSCStr* pSC);
extern ddpex3rtn EndSearching(ddRendererPtr pRend);
extern int	 miTraverse(diWKSHandle pWks);
extern ddpex4rtn CreatePhigsWks(ddWksInit* pInitInfo, diWKSHandle pWKS);
extern ddpex4rtn InquireWksInfo(diWKSHandle pWKS, ddBitmask mask[2],
				ddULONG* pNumValues, ddBufferPtr pBuffer);
extern ddpex4rtn InquireWksDynamics(DrawablePtr	   pDrawable,
				    ddWksDynamics* pValues);
extern ddpex4rtn UpdateWks(diWKSHandle pWKS);
extern ddpex4rtn ExecuteDeferred(diWKSHandle pWKS);
extern ddpex4rtn SetViewPriority(diWKSHandle pWKS, ddTableIndex index1,
				 ddTableIndex index2, ddUSHORT priority);
extern ddpex4rtn SetDisplayUpdateMode(diWKSHandle pWKS, ddSHORT mode);
extern ddpex4rtn MapDcWc(diWKSHandle pWKS, ddULONG numPoints,
			 ddDeviceCoord* pDCpoints, ddULONG* pRetPoints, ddCoord3D* pWCpoints,
			 ddUSHORT* pView);
extern ddpex4rtn MapWcDc(diWKSHandle pWKS, ddULONG numPoints,
			 ddCoord3D* pWCpoints, ddTableIndex view, ddULONG* pRetPoints,
			 ddDeviceCoord* pDCpoints);
extern ddpex4rtn InquireViewRep(diWKSHandle pWKS, ddTableIndex index,
				ddUSHORT* pUpdate, ddViewRep* pRequested, ddViewRep* pCurrent);
extern ddpex4rtn SetViewRep(diWKSHandle pWKS, ddViewRep* pView);
extern ddpex4rtn SetWksWindow(diWKSHandle     pWKS,
			      ddNpcSubvolume* pNpcSubvolume);
extern ddpex4rtn SetWksViewport(diWKSHandle pWKS, ddViewport* pViewport);
extern ddpex4rtn SetHlhsrMode(diWKSHandle pWKS, ddEnumTypeIndex mode);
extern ddpex4rtn SetBufferMode(diWKSHandle pWKS, ddUSHORT mode);
extern ddpex4rtn PostStructure(diWKSHandle pWKS, diStructHandle pStruct,
			       ddFLOAT priority);
extern ddpex4rtn UnpostStructure(diWKSHandle pWKS, diStructHandle pStruct);
extern ddpex4rtn UnpostAllStructures(diWKSHandle pWKS);
extern ddpex4rtn InquireWksPostings(diStructHandle pStruct,
				    ddBufferPtr	   pBuffer);
extern ddpex4rtn RedrawStructures(diWKSHandle pWKS);
extern ddpex4rtn RedrawClipRegion(diWKSHandle pWKS, ddULONG numRects,
				  ddDeviceRect* pRects);
extern ddpex4rtn CreatePickMeasure(diWKSHandle pWKS, ddEnumTypeIndex devType,
				   diPMHandle pPM);
extern ddpex4rtn InquirePickDevice(diWKSHandle pWKS, ddEnumTypeIndex devType,
				   ddBitmask mask, ddULONG* pNumItems, ddBufferPtr pBuffer);
extern ddpex4rtn ChangePickDevice(diWKSHandle pWKS, ddEnumTypeIndex devType,
				  ddBitmask mask, ddPointer pItems);
extern ddpex4rtn InquirePickMeasure(diPMHandle pPM, ddBitmask itemMask,
				    ddULONG* pNumItems, ddBufferPtr pBuffer);
extern ddpex4rtn UpdatePickMeasure(diPMHandle pPM, ddULONG size,
				   ddPointer pInput);
extern ddpex4rtn SearchNetwork(ddSCStr* pSC, ddULONG* pNumRefs,
			       ddBufferPtr pBuffer);

#endif /* DDPEX4_H  */
