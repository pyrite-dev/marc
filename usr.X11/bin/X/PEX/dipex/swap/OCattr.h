/* $XConsortium: OCattr.h,v 5.1 91/02/16 09:57:23 rws Exp $ */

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

LOCAL_FLAG ErrorCode
SwapPEXMarkerType(pexSwap* swapPtr, pexMarkerType* strmPtr),
    SwapPEXMarkerScale(pexSwap* swapPtr, pexMarkerScale* strmPtr),
    SwapPEXMarkerColourIndex(pexSwap* swapPtr, pexMarkerColourIndex* strmPtr),
    SwapPEXMarkerBundleIndex(pexSwap* swapPtr, pexMarkerBundleIndex* strmPtr),
    SwapPEXAtextStyle(pexSwap* swapPtr, pexAtextStyle* strmPtr),
    SwapPEXTextPrecision(pexSwap* swapPtr, pexTextPrecision* strmPtr),
    SwapPEXCharExpansion(pexSwap* swapPtr, pexCharExpansion* strmPtr),
    SwapPEXCharSpacing(pexSwap* swapPtr, pexCharSpacing* strmPtr),
    SwapPEXCharHeight(pexSwap* swapPtr, pexCharHeight* strmPtr),
    SwapPEXCharUpVector(pexSwap* swapPtr, pexCharUpVector* strmPtr),
    SwapPEXTextPath(pexSwap* swapPtr, pexTextPath* strmPtr),
    SwapPEXTextAlignment(pexSwap* swapPtr, pexTextAlignment* strmPtr),
    SwapPEXLineType(pexSwap* swapPtr, pexLineType* strmPtr),
    SwapPEXLineWidth(pexSwap* swapPtr, pexLineWidth* strmPtr),
    SwapPEXLineColourIndex(pexSwap* swapPtr, pexLineColourIndex* strmPtr),
    SwapPEXCurveApproximation(pexSwap* swapPtr, pexCurveApproximation* strmPtr),
    SwapPEXPolylineInterp(pexSwap* swapPtr, pexPolylineInterp* strmPtr),
    SwapPEXInteriorStyle(pexSwap* swapPtr, pexInteriorStyle* strmPtr),
    SwapPEXSurfaceColourIndex(pexSwap* swapPtr, pexSurfaceColourIndex* strmPtr),
    SwapPEXSurfaceReflModel(pexSwap* swapPtr, pexSurfaceReflModel* strmPtr),
    SwapPEXSurfaceInterp(pexSwap* swapPtr, pexSurfaceInterp* strmPtr),
    SwapPEXSurfaceApproximation(pexSwap* swapPtr, pexSurfaceApproximation* strmPtr),
    SwapPEXCullingMode(pexSwap* swapPtr, pexCullingMode* strmPtr),
    SwapPEXDistinguishFlag(pexSwap* swapPtr, pexDistinguishFlag* strmPtr),
    SwapPEXPatternSize(pexSwap* swapPtr, pexPatternSize* strmPtr),
    SwapPEXPatternRefPt(pexSwap* swapPtr, pexPatternRefPt* strmPtr),
    SwapPEXPatternAttr(pexSwap* swapPtr, pexPatternAttr* strmPtr),
    SwapPEXSurfaceEdgeFlag(pexSwap* swapPtr, pexSurfaceEdgeFlag* strmPtr),
    SwapPEXSurfaceEdgeType(pexSwap* swapPtr, pexSurfaceEdgeType* strmPtr),
    SwapPEXSurfaceEdgeWidth(pexSwap* swapPtr, pexSurfaceEdgeWidth* strmPtr),
    SwapPEXSetAsfValues(pexSwap* swapPtr, pexSetAsfValues* strmPtr),
    SwapPEXLocalTransform(pexSwap* swapPtr, pexLocalTransform* strmPtr),
    SwapPEXLocalTransform2D(pexSwap* swapPtr, pexLocalTransform2D* strmPtr),
    SwapPEXGlobalTransform(pexSwap* swapPtr, pexGlobalTransform* strmPtr),
    SwapPEXGlobalTransform2D(pexSwap* swapPtr, pexGlobalTransform2D* strmPtr),
    SwapPEXModelClip(pexSwap* swapPtr, pexModelClip* strmPtr),
    SwapPEXRestoreModelClip(pexSwap* swapPtr, pexRestoreModelClip* strmPtr),
    SwapPEXLightState(pexSwap* swapPtr, pexLightState* strmPtr),
    SwapPEXPickId(pexSwap* swapPtr, pexPickId* strmPtr),
    SwapPEXHlhsrIdentifier(pexSwap* swapPtr, pexHlhsrIdentifier* strmPtr),
    SwapPEXExecuteStructure(pexSwap* swapPtr, pexExecuteStructure* strmPtr),
    SwapPEXLabel(pexSwap* swapPtr, pexLabel* strmPtr),
    SwapPEXApplicationData(pexSwap* swapPtr, pexApplicationData* strmPtr),
    SwapPEXGse(pexSwap* swapPtr, pexGse* strmPtr),
    SwapPEXRenderingColourModel(pexSwap* swapPtr, pexRenderingColourModel* strmPtr),
    SwapPEXOCUnused(pexSwap* swapPtr, pexElementInfo* strmPtr);

LOCAL_FLAG unsigned char* SwapCoord4DList(pexSwap* swapPtr, pexCoord4D* ptr, CARD32 num);
LOCAL_FLAG unsigned char* SwapCoord3DList(pexSwap* swapPtr, pexCoord3D* ptr, CARD32 num);
LOCAL_FLAG unsigned char* SwapCoord2DList(pexSwap* swapPtr, pexCoord2D* ptr, CARD32 num);
LOCAL_FLAG unsigned char* SwapColour(pexSwap* swapPtr, pexColour* pc, pexEnumTypeIndex form);
LOCAL_FLAG unsigned char* SwapOptData(pexSwap* swapPtr, unsigned char* po, pexBitmaskShort vertexAttribs, pexColourType colourType);
LOCAL_FLAG unsigned char* SwapVertex(pexSwap* swapPtr, pexVertex* pv, pexBitmaskShort vertexAttribs, pexColourType colourType);
LOCAL_FLAG unsigned char* SwapTrimCurve(pexSwap* swapPtr, pexTrimCurve* pTC);

LOCAL_FLAG void
SwapSurfaceApprox(pexSwap* swapPtr, pexSurfaceApprox* ptr),
    SwapHalfSpace(pexSwap* swapPtr, pexHalfSpace* ph),
    SwapHalfSpace2D(pexSwap* swapPtr, pexHalfSpace2D* ph);
