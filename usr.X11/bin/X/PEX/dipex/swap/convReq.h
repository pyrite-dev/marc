/* $XConsortium: convReq.h,v 5.2 92/03/04 14:18:57 hersh Exp $ */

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
    SWAP_FUNC_PREFIX(PEXRequestUnused)(pexContext* cntxtPtr, pexReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGenericRequest)(pexContext* cntxtPtr, pexReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGenericResourceRequest)(pexContext* cntxtPtr, pexResourceReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetExtensionInfo)(pexContext* cntxtPtr, pexGetExtensionInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetEnumeratedTypeInfo)(pexContext* cntxtPtr, pexGetEnumeratedTypeInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetImpDepConstants)(pexContext* cntxtPtr, pexGetImpDepConstantsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreateLookupTable)(pexContext* cntxtPtr, pexCreateLookupTableReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopyLookupTable)(pexContext* cntxtPtr, pexCopyLookupTableReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetTableInfo)(pexContext* cntxtPtr, pexGetTableInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetPredefinedEntries)(pexContext* cntxtPtr, pexGetPredefinedEntriesReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetTableEntry)(pexContext* cntxtPtr, pexGetTableEntryReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetTableEntries)(pexContext* cntxtPtr, pexGetTableEntriesReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetTableEntries)(pexContext* cntxtPtr, pexSetTableEntriesReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXDeleteTableEntries)(pexContext* cntxtPtr, pexDeleteTableEntriesReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreatePipelineContext)(pexContext* cntxtPtr, pexCreatePipelineContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopyPipelineContext)(pexContext* cntxtPtr, pexCopyPipelineContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetPipelineContext)(pexContext* cntxtPtr, pexGetPipelineContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangePipelineContext)(pexContext* cntxtPtr, pexChangePipelineContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreateRenderer)(pexContext* cntxtPtr, pexCreateRendererReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangeRenderer)(pexContext* cntxtPtr, pexChangeRendererReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetRendererAttributes)(pexContext* cntxtPtr, pexGetRendererAttributesReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXBeginRendering)(pexContext* cntxtPtr, pexBeginRenderingReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXBeginStructure)(pexContext* cntxtPtr, pexBeginStructureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXRenderOutputCommands)(pexContext* cntxtPtr, pexRenderOutputCommandsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXRenderNetwork)(pexContext* cntxtPtr, pexRenderNetworkReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopyStructure)(pexContext* cntxtPtr, pexCopyStructureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXDestroyStructures)(pexContext* cntxtPtr, pexDestroyStructuresReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetStructureInfo)(pexContext* cntxtPtr, pexGetStructureInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetElementInfo)(pexContext* cntxtPtr, pexGetElementInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetStructuresInNetwork)(pexContext* cntxtPtr, pexGetStructuresInNetworkReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetAncestors)(pexContext* cntxtPtr, pexGetAncestorsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXFetchElements)(pexContext* cntxtPtr, pexFetchElementsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetEditingMode)(pexContext* cntxtPtr, pexSetEditingModeReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetElementPointer)(pexContext* cntxtPtr, pexSetElementPointerReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetElementPointerAtLabel)(pexContext* cntxtPtr, pexSetElementPointerAtLabelReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXElementSearch)(pexContext* cntxtPtr, pexElementSearchReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXStoreElements)(pexContext* cntxtPtr, pexStoreElementsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXDeleteElements)(pexContext* cntxtPtr, pexDeleteElementsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXDeleteElementsToLabel)(pexContext* cntxtPtr, pexDeleteElementsToLabelReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXDeleteBetweenLabels)(pexContext* cntxtPtr, pexDeleteBetweenLabelsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopyElements)(pexContext* cntxtPtr, pexCopyElementsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangeStructureRefs)(pexContext* cntxtPtr, pexChangeStructureRefsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopyNameSet)(pexContext* cntxtPtr, pexCopyNameSetReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangeNameSet)(pexContext* cntxtPtr, pexChangeNameSetReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreateSearchContext)(pexContext* cntxtPtr, pexCreateSearchContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCopySearchContext)(pexContext* cntxtPtr, pexCopySearchContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetSearchContext)(pexContext* cntxtPtr, pexGetSearchContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangeSearchContext)(pexContext* cntxtPtr, pexChangeSearchContextReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreatePhigsWks)(pexContext* cntxtPtr, pexCreatePhigsWksReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetWksInfo)(pexContext* cntxtPtr, pexGetWksInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetDynamics)(pexContext* cntxtPtr, pexGetDynamicsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetViewRep)(pexContext* cntxtPtr, pexGetViewRepReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXRedrawClipRegion)(pexContext* cntxtPtr, pexRedrawClipRegionReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetViewPriority)(pexContext* cntxtPtr, pexSetViewPriorityReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetDisplayUpdateMode)(pexContext* cntxtPtr, pexSetDisplayUpdateModeReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXMapDCtoWC)(pexContext* cntxtPtr, pexMapDCtoWCReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXMapWCtoDC)(pexContext* cntxtPtr, pexMapWCtoDCReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetViewRep)(pexContext* cntxtPtr, pexSetViewRepReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetWksWindow)(pexContext* cntxtPtr, pexSetWksWindowReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetWksViewport)(pexContext* cntxtPtr, pexSetWksViewportReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetHlhsrMode)(pexContext* cntxtPtr, pexSetHlhsrModeReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXSetWksBufferMode)(pexContext* cntxtPtr, pexSetWksBufferModeReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXPostStructure)(pexContext* cntxtPtr, pexPostStructureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXUnpostStructure)(pexContext* cntxtPtr, pexUnpostStructureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetPickDevice)(pexContext* cntxtPtr, pexGetPickDeviceReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXChangePickDevice)(pexContext* cntxtPtr, pexChangePickDeviceReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXCreatePickMeasure)(pexContext* cntxtPtr, pexCreatePickMeasureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXGetPickMeasure)(pexContext* cntxtPtr, pexGetPickMeasureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXUpdatePickMeasure)(pexContext* cntxtPtr, pexUpdatePickMeasureReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXOpenFont)(pexContext* cntxtPtr, pexOpenFontReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXQueryFont)(pexContext* cntxtPtr, pexQueryFontReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXListFonts)(pexContext* cntxtPtr, pexListFontsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXListFontsWithInfo)(pexContext* cntxtPtr, pexListFontsWithInfoReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXQueryTextExtents)(pexContext* cntxtPtr, pexQueryTextExtentsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXMatchRendererTargets)(pexContext* cntxtPtr, pexMatchRendererTargetsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXEscape)(pexContext* cntxtPtr, pexEscapeReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXEscapeWithReply)(pexContext* cntxtPtr, pexEscapeWithReplyReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXRenderElements)(pexContext* cntxtPtr, pexRenderElementsReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXAccumulateState)(pexContext* cntxtPtr, pexAccumulateStateReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXBeginPickOne)(pexContext* cntxtPtr, pexBeginPickOneReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXEndPickOne)(pexContext* cntxtPtr, pexEndPickOneReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXPickOne)(pexContext* cntxtPtr, pexPickOneReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXBeginPickAll)(pexContext* cntxtPtr, pexBeginPickAllReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXEndPickAll)(pexContext* cntxtPtr, pexEndPickAllReq* strmPtr),
    SWAP_FUNC_PREFIX(PEXPickAll)(pexContext* cntxtPtr, pexPickAllReq* strmPtr);

LOCAL_FLAG void
    SWAP_FUNC_PREFIX(SwapTable)(pexSwap* swapPtr, pexTableType TType, CARD32 num, unsigned char* where),
    SWAP_FUNC_PREFIX(SwapSearchContext)(pexSwap* swapPtr, CARD32 im, unsigned char* ptr),
    SWAP_FUNC_PREFIX(SwapPickMeasAttr)(pexSwap* swapPtr, CARD32 im, unsigned char* p_data),
    SWAP_FUNC_PREFIX(SwapPickDevAttr)(pexSwap* swapPtr, CARD32 im, unsigned char* pdata),
    SWAP_FUNC_PREFIX(SwapPickRecord)(pexSwap* swapPtr, pexPickRecord* p_data),
    SWAP_FUNC_PREFIX(SwapRendererAttributes)(pexSwap* swapPtr, CARD32 im, CARD8* p_data);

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
