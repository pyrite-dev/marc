/* $XConsortium: uconvRep.h,v 5.2 92/03/04 14:19:18 hersh Exp $ */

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

LOCAL_FLAG void
    SWAP_FUNC_PREFIX(ConvertGetExtensionInfoReply)(pexContext* cntxtPtr, pexGetExtensionInfoReq* strmPtr, pexGetExtensionInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetEnumeratedTypeInfoReply)(pexContext* cntxtPtr, pexGetEnumeratedTypeInfoReq* strmPtr, pexGetEnumeratedTypeInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetImpDepConstantsReply)(pexContext* cntxtPtr, pexGetImpDepConstantsReq* strmPtr, pexGetImpDepConstantsReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetTableInfoReply)(pexContext* cntxtPtr, pexGetTableInfoReq* strmPtr, pexGetTableInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetPredefinedEntriesReply)(pexContext* cntxtPtr, pexGetPredefinedEntriesReq* strmPtr, pexGetPredefinedEntriesReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetDefinedIndicesReply)(pexContext* cntxtPtr, pexGetDefinedIndicesReq* strmPtr, pexGetDefinedIndicesReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetTableEntryReply)(pexContext* cntxtPtr, pexGetTableEntryReq* strmPtr, pexGetTableEntryReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetTableEntriesReply)(pexContext* cntxtPtr, pexGetTableEntriesReq* strmPtr, pexGetTableEntriesReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetPipelineContextReply)(pexContext* cntxtPtr, pexGetPipelineContextReq* strmPtr, pexGetPipelineContextReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetRendererAttributesReply)(pexContext* cntxtPtr, pexGetRendererAttributesReq* strmPtr, pexGetRendererAttributesReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetRendererDynamicsReply)(pexContext* cntxtPtr, pexGetRendererDynamicsReq* strmPtr, pexGetRendererDynamicsReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetStructureInfoReply)(pexContext* cntxtPtr, pexGetStructureInfoReq* strmPtr, pexGetStructureInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetElementInfoReply)(pexContext* cntxtPtr, pexGetElementInfoReq* strmPtr, pexGetElementInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetStructuresInNetworkReply)(pexContext* cntxtPtr, pexGetStructuresInNetworkReq* strmPtr, pexGetStructuresInNetworkReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetAncestorsReply)(pexContext* cntxtPtr, pexGetAncestorsReq* strmPtr, pexGetAncestorsReply* reply),
    SWAP_FUNC_PREFIX(ConvertElementSearchReply)(pexContext* cntxtPtr, pexElementSearchReq* strmPtr, pexElementSearchReply* reply),
    SWAP_FUNC_PREFIX(ConvertFetchElementsReply)(pexContext* cntxtPtr, pexFetchElementsReq* strmPtr, pexFetchElementsReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetNameSetReply)(pexContext* cntxtPtr, pexGetNameSetReq* strmPtr, pexGetNameSetReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetSearchContextReply)(pexContext* cntxtPtr, pexGetSearchContextReq* strmPtr, pexGetSearchContextReply* reply),
    SWAP_FUNC_PREFIX(ConvertSearchNetworkReply)(pexContext* cntxtPtr, pexSearchNetworkReq* strmPtr, pexSearchNetworkReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetWksInfoReply)(pexContext* cntxtPtr, pexGetWksInfoReq* strmPtr, pexGetWksInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetDynamicsReply)(pexContext* cntxtPtr, pexGetDynamicsReq* strmPtr, pexGetDynamicsReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetViewRepReply)(pexContext* cntxtPtr, pexGetViewRepReq* strmPtr, pexGetViewRepReply* reply),
    SWAP_FUNC_PREFIX(ConvertMapDCtoWCReply)(pexContext* cntxtPtr, pexMapDCtoWCReq* strmPtr, pexMapDCtoWCReply* reply),
    SWAP_FUNC_PREFIX(ConvertMapWCtoDCReply)(pexContext* cntxtPtr, pexMapWCtoDCReq* strmPtr, pexMapWCtoDCReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetWksPostingsReply)(pexContext* cntxtPtr, pexGetWksPostingsReq* strmPtr, pexGetWksPostingsReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetPickDeviceReply)(pexContext* cntxtPtr, pexGetPickDeviceReq* strmPtr, pexGetPickDeviceReply* reply),
    SWAP_FUNC_PREFIX(ConvertGetPickMeasureReply)(pexContext* cntxtPtr, pexGetPickMeasureReq* strmPtr, pexGetPickMeasureReply* reply),
    SWAP_FUNC_PREFIX(ConvertQueryFontReply)(pexContext* cntxtPtr, pexQueryFontReq* strmPtr, pexQueryFontReply* reply),
    SWAP_FUNC_PREFIX(ConvertListFontsReply)(pexContext* cntxtPtr, pexListFontsReq* strmPtr, pexListFontsReply* reply),
    SWAP_FUNC_PREFIX(ConvertListFontsWithInfoReply)(pexContext* cntxtPtr, pexListFontsWithInfoReq* strmPtr, pexListFontsWithInfoReply* reply),
    SWAP_FUNC_PREFIX(ConvertQueryTextExtentsReply)(pexContext* cntxtPtr, pexQueryTextExtentsReq* strmPtr, pexQueryTextExtentsReply* reply),
    SWAP_FUNC_PREFIX(ConvertMatchRendererTargetsReply)(pexContext* cntxtPtr, pexMatchRendererTargetsReq* strmPtr, pexMatchRendererTargetsReply* reply),
    SWAP_FUNC_PREFIX(EscapeWithReplyReply)(pexContext* cntxtPtr, pexEscapeWithReplyReq* strmPtr, pexEscapeWithReplyReply* reply),
    SWAP_FUNC_PREFIX(ConvertEndPickOneReply)(pexContext* cntxtPtr, pexEndPickOneReq* strmPtr, pexEndPickOneReply* reply),
    SWAP_FUNC_PREFIX(ConvertPickOneReply)(pexContext* cntxtPtr, pexPickOneReq* strmPtr, pexPickOneReply* reply),
    SWAP_FUNC_PREFIX(ConvertEndPickAllReply)(pexContext* cntxtPtr, pexEndPickAllReq* strmPtr, pexEndPickAllReply* reply),
    SWAP_FUNC_PREFIX(ConvertPickAllReply)(pexContext* cntxtPtr, pexPickAllReq* strmPtr, pexPickAllReply* reply),
    SWAP_FUNC_PREFIX(NoReply)(pexContext* cntxtPtr, pexResourceReq* strmPtr);

LOCAL_FLAG void
    SWAP_FUNC_PREFIX(SwapTable)(pexSwap* swapPtr, pexTableType TType, CARD32 num, unsigned char* where),
    SWAP_FUNC_PREFIX(SwapSearchContext)(pexSwap* swapPtr, CARD32 im, unsigned char* ptr),
    SWAP_FUNC_PREFIX(SwapPickMeasAttr)(pexSwap* swapPtr, CARD32 im, unsigned char* p_data),
    SWAP_FUNC_PREFIX(SwapPickDevAttr)(pexSwap* swapPtr, CARD32 im, unsigned char* pdata),
    SWAP_FUNC_PREFIX(SwapRendererAttributes)(pexSwap* swapPtr, CARD32 im, CARD8* p_data);

LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapStringList)(pexSwap* swapPtr, CARD32 numStrings, pexString* stringPtr);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapLightEntry)(pexSwap* swapPtr, pexLightEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapLineBundleEntry)(pexSwap* swapPtr, pexLineBundleEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapMarkerBundleEntry)(pexSwap* swapPtr, pexMarkerBundleEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapTextBundleEntry)(pexSwap* swapPtr, pexTextBundleEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapInteriorBundleEntry)(pexSwap* swapPtr, pexInteriorBundleEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapEdgeBundleEntry)(pexSwap* swapPtr, pexEdgeBundleEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapDepthCueEntry)(pexSwap* swapPtr, pexDepthCueEntry* p_data);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapPatternEntry)(pexSwap* swapPtr, pexPatternEntry* p_data, CARD16 numx, CARD16 numy);
LOCAL_FLAG unsigned char* SWAP_FUNC_PREFIX(SwapPipelineContextAttr)(pexSwap* swapPtr, CARD32* itemMask, CARD8* p_data);

LOCAL_FLAG CARD8* SWAP_FUNC_PREFIX(SwapFontInfo)(pexSwap* swapPtr, pexFontInfo* pfi);
