/* $XConsortium: OCprim.h,v 5.2 92/03/04 14:19:20 hersh Exp $ */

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

LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapFacet)(pexSwap* swapPtr, CARD16 facetMask, CARD16 vertexMask, pexEnumTypeIndex colourType, CARD8* ptr);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapColourSpecifier)(pexSwap* swapPtr, pexColourSpecifier* pc);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapReflectionAttr)(pexSwap* swapPtr, pexReflectionAttr* p_data);

LOCAL_FLAG void
    SWAP_FUNC_PREFIX(SwapMonoEncoding)(pexSwap* swapPtr, pexMonoEncoding* pME, CARD32 num);

LOCAL_FLAG ErrorCode
    SWAP_FUNC_PREFIX(PEXModelClipVolume)(pexSwap* swapPtr, pexModelClipVolume* strmPtr),
    SWAP_FUNC_PREFIX(PEXModelClipVolume2D)(pexSwap* swapPtr, pexModelClipVolume2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXAddToNameSet)(pexSwap* swapPtr, pexAddToNameSet* strmPtr),
    SWAP_FUNC_PREFIX(PEXMarker)(pexSwap* swapPtr, pexMarker* strmPtr),
    SWAP_FUNC_PREFIX(PEXMarker2D)(pexSwap* swapPtr, pexMarker2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXPolyline)(pexSwap* swapPtr, pexPolyline* strmPtr),
    SWAP_FUNC_PREFIX(PEXPolyline2D)(pexSwap* swapPtr, pexPolyline2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXPolylineSet)(pexSwap* swapPtr, pexPolylineSet* strmPtr),
    SWAP_FUNC_PREFIX(PEXNurbCurve)(pexSwap* swapPtr, pexNurbCurve* strmPtr),
    SWAP_FUNC_PREFIX(PEXFillArea)(pexSwap* swapPtr, pexFillArea* strmPtr),
    SWAP_FUNC_PREFIX(PEXFillArea2D)(pexSwap* swapPtr, pexFillArea2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXExtFillArea)(pexSwap* swapPtr, pexExtFillArea* strmPtr),
    SWAP_FUNC_PREFIX(PEXFillAreaSet)(pexSwap* swapPtr, pexFillAreaSet* strmPtr),
    SWAP_FUNC_PREFIX(PEXFillAreaSet2D)(pexSwap* swapPtr, pexFillAreaSet2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXExtFillAreaSet)(pexSwap* swapPtr, pexExtFillAreaSet* strmPtr),
    SWAP_FUNC_PREFIX(PEXTriangleStrip)(pexSwap* swapPtr, pexTriangleStrip* strmPtr),
    SWAP_FUNC_PREFIX(PEXQuadrilateralMesh)(pexSwap* swapPtr, pexQuadrilateralMesh* strmPtr),
    SWAP_FUNC_PREFIX(PEXSOFAS)(pexSwap* swapPtr, pexSOFAS* strmPtr),
    SWAP_FUNC_PREFIX(PEXNurbSurface)(pexSwap* swapPtr, pexNurbSurface* strmPtr),
    SWAP_FUNC_PREFIX(PEXCellArray)(pexSwap* swapPtr, pexCellArray* strmPtr),
    SWAP_FUNC_PREFIX(PEXCellArray2D)(pexSwap* swapPtr, pexCellArray2D* strmPtr),
    SWAP_FUNC_PREFIX(PEXExtCellArray)(pexSwap* swapPtr, pexExtCellArray* strmPtr),
    SWAP_FUNC_PREFIX(PEXGdp)(pexSwap* swapPtr, pexGdp* strmPtr),
    SWAP_FUNC_PREFIX(PEXGdp2D)(pexSwap* swapPtr, pexGdp2D* strmPtr),
    SWAP_FUNC_PEX_PFX(Text)(pexSwap* swapPtr, pexText* strmPtr),
    SWAP_FUNC_PEX_PFX(Text2D)(pexSwap* swapPtr, pexText2D* strmPtr),
    SWAP_FUNC_PEX_PFX(AnnotationText)(pexSwap* swapPtr, pexAnnotationText* strmPtr),
    SWAP_FUNC_PEX_PFX(AnnotationText2D)(pexSwap* swapPtr, pexAnnotationText2D* strmPtr),
    SWAP_FUNC_PEX_PFX(ParaSurfCharacteristics)(pexSwap* swapPtr, pexParaSurfCharacteristics* strmPtr),
    SWAP_FUNC_PREFIX(PEXNoop)(pexSwap* swapPtr, pexNoop* strmPtr);
