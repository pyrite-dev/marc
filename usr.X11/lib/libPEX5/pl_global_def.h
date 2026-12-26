/* $XConsortium: pl_global_def.h,v 1.6 92/08/26 13:05:23 mor Exp $ */

/******************************************************************************
Copyright 1992 by the Massachusetts Institute of Technology

                        All Rights Reserved

Permission to use, copy, modify, distribute, and sell this software and its
documentation for any purpose is hereby granted without fee, provided that
the above copyright notice appear in all copies and that both that
copyright notice and this permission notice appear in supporting
documentation, and that the name of M.I.T. not be used in advertising or
publicity pertaining to distribution of the software without specific,
written prior permission.  M.I.T. makes no representations about the
suitability of this software for any purpose.  It is provided "as is"
without express or implied warranty.
******************************************************************************/

/*
 * Header to linked list of open displays.
 */

PEXDisplayInfo 	*PEXDisplayInfoHeader = NULL;


/*
 * Pick path cache.
 */

PEXPickPath	*PEXPickCache = NULL;
unsigned int	PEXPickCacheSize = 0;
int		PEXPickCacheInUse = 0;


/*
 * Encode OC function table.
 */

extern void _PEXEncodeEnumType(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeTableIndex(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeColor(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFloat(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeCARD16(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeVector2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeTextAlignment(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeCurveApprox(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeReflectionAttr(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeSurfaceApprox(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeCullMode(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeSwitch(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePatternSize(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePatternAttr2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePatternAttr(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeASF(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeLocalTransform(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeLocalTransform2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeGlobalTransform(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeGlobalTransform2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeModelClipVolume(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeModelClipVolume2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeRestoreModelClip(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeLightSourceState(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeID(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePSC(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeNameSet(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeExecuteStructure(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeLabel(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeApplicationData(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeGSE(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeMarkers(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePolyline(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeMarkers2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePolyline2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeText(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeText2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeAnnoText(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeAnnoText2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodePolylineSet(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeNURBCurve(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillArea(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillArea2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillAreaWithData(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillAreaSet(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillAreaSet2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeFillAreaSetWithData(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeTriangleStrip(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeQuadMesh(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeSOFA(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeNURBSurface(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeCellArray(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeCellArray2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeExtendedCellArray(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeGDP(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeGDP2D(int float_format, PEXOCData *ocSrc, char **ocDest);
extern void _PEXEncodeNoop(int float_format, PEXOCData *ocSrc, char **ocDest);

void (*(PEX_encode_oc_funcs[]))() = {
NULL,				/* DUMMY		           0 */
_PEXEncodeEnumType,		/* PEXOCMarkerType                 1 */
_PEXEncodeFloat,		/* PEXOCMarkerScale                2 */
_PEXEncodeTableIndex,		/* PEXOCMarkerColorIndex           3 */
_PEXEncodeColor,		/* PEXOCMarkerColor                4 */
_PEXEncodeTableIndex,		/* PEXOCMarkerBundleIndex          5 */
_PEXEncodeTableIndex,		/* PEXOCTextFontIndex              6 */
_PEXEncodeCARD16,		/* PEXOCTextPrecision              7 */
_PEXEncodeFloat,		/* PEXOCCharExpansion              8 */
_PEXEncodeFloat,		/* PEXOCCharSpacing                9 */
_PEXEncodeTableIndex,		/* PEXOCTextColorIndex             10 */
_PEXEncodeColor,		/* PEXOCTextColor                  11 */
_PEXEncodeFloat,		/* PEXOCCharHeight                 12 */
_PEXEncodeVector2D,		/* PEXOCCharUpVector               13 */
_PEXEncodeCARD16,		/* PEXOCTextPath                   14 */
_PEXEncodeTextAlignment,	/* PEXOCTextAlignment              15 */
_PEXEncodeFloat,		/* PEXOCATextHeight                16 */
_PEXEncodeVector2D,		/* PEXOCATextUpVector              17 */
_PEXEncodeCARD16,		/* PEXOCATextPath                  18 */
_PEXEncodeTextAlignment,	/* PEXOCATextAlignment             19 */
_PEXEncodeEnumType,		/* PEXOCATextStyle                 20 */
_PEXEncodeTableIndex,		/* PEXOCTextBundleIndex            21 */
_PEXEncodeEnumType,		/* PEXOCLineType                   22 */
_PEXEncodeFloat,		/* PEXOCLineWidth                  23 */
_PEXEncodeTableIndex,		/* PEXOCLineColorIndex             24 */
_PEXEncodeColor,		/* PEXOCLineColor                  25 */
_PEXEncodeCurveApprox,		/* PEXOCCurveApprox                26 */
_PEXEncodeEnumType,		/* PEXOCPolylineInterpMethod       27 */
_PEXEncodeTableIndex,		/* PEXOCLineBundleIndex            28 */
_PEXEncodeEnumType,		/* PEXOCInteriorStyle              29 */
_PEXEncodeTableIndex,		/* PEXOCInteriorStyleIndex         30 */
_PEXEncodeTableIndex,		/* PEXOCSurfaceColorIndex          31 */
_PEXEncodeColor,		/* PEXOCSurfaceColor               32 */
_PEXEncodeReflectionAttr,	/* PEXOCReflectionAttributes       33 */
_PEXEncodeEnumType,		/* PEXOCReflectionModel            34 */
_PEXEncodeEnumType,		/* PEXOCSurfaceInterpMethod        35 */
_PEXEncodeEnumType,		/* PEXOCBFInteriorStyle            36 */
_PEXEncodeTableIndex,		/* PEXOCBFInteriorStyleIndex       37 */
_PEXEncodeTableIndex,		/* PEXOCBFSurfaceColorIndex        38 */
_PEXEncodeColor,		/* PEXOCBFSurfaceColor             39 */
_PEXEncodeReflectionAttr,	/* PEXOCBFReflectionAttributes     40 */
_PEXEncodeEnumType,		/* PEXOCBFReflectionModel          41 */
_PEXEncodeEnumType,		/* PEXOCBFSurfaceInterpMethod      42 */
_PEXEncodeSurfaceApprox,	/* PEXOCSurfaceApprox              43 */
_PEXEncodeCullMode,		/* PEXOCFacetCullingMode           44 */
_PEXEncodeSwitch,		/* PEXOCFacetDistinguishFlag       45 */
_PEXEncodePatternSize,		/* PEXOCPatternSize                46 */
_PEXEncodePatternAttr2D,	/* PEXOCPatternAttributes2D        47 */
_PEXEncodePatternAttr,		/* PEXOCPatternAttributes          48 */
_PEXEncodeTableIndex,		/* PEXOCInteriorBundleIndex        49 */
_PEXEncodeSwitch,		/* PEXOCSurfaceEdgeFlag            50 */
_PEXEncodeEnumType,		/* PEXOCSurfaceEdgeType            51 */
_PEXEncodeFloat,		/* PEXOCSurfaceEdgeWidth           52 */
_PEXEncodeTableIndex,		/* PEXOCSurfaceEdgeColorIndex      53 */
_PEXEncodeColor,		/* PEXOCSurfaceEdgeColor           54 */
_PEXEncodeTableIndex,		/* PEXOCEdgeBundleIndex            55 */
_PEXEncodeASF,			/* PEXOCIndividualASF              56 */
_PEXEncodeLocalTransform,	/* PEXOCLocalTransform             57 */
_PEXEncodeLocalTransform2D,	/* PEXOCLocalTransform2D           58 */
_PEXEncodeGlobalTransform,	/* PEXOCGlobalTransform            59 */
_PEXEncodeGlobalTransform2D,	/* PEXOCGlobalTransform2D          60 */
_PEXEncodeSwitch,		/* PEXOCModelClipFlag              61 */
_PEXEncodeModelClipVolume,	/* PEXOCModelClipVolume            62 */
_PEXEncodeModelClipVolume2D,	/* PEXOCModelClipVolume2D          63 */
_PEXEncodeRestoreModelClip,	/* PEXOCRestoreModelClipVolume     64 */
_PEXEncodeTableIndex,		/* PEXOCViewIndex                  65 */
_PEXEncodeLightSourceState,	/* PEXOCLightSourceState           66 */
_PEXEncodeTableIndex,		/* PEXOCDepthCueIndex              67 */
_PEXEncodeID,			/* PEXOCPickID                     68 */
_PEXEncodeID,			/* PEXOCHLHSRID                    69 */
_PEXEncodeTableIndex,		/* PEXOCColorApproxIndex           70 */
_PEXEncodeEnumType,		/* PEXOCRenderingColorModel        71 */
_PEXEncodePSC,			/* PEXOCParaSurfCharacteristics    72 */
_PEXEncodeNameSet,		/* PEXOCAddToNameSet               73 */
_PEXEncodeNameSet,		/* PEXOCRemoveFromNameSet          74 */
_PEXEncodeExecuteStructure,	/* PEXOCExecuteStructure           75 */
_PEXEncodeLabel,		/* PEXOCLabel                      76 */
_PEXEncodeApplicationData,	/* PEXOCApplicationData            77 */
_PEXEncodeGSE,			/* PEXOCGSE                        78 */
_PEXEncodeMarkers,		/* PEXOCMarkers                    79 */
_PEXEncodeMarkers2D,		/* PEXOCMarkers2D                  80 */
_PEXEncodeText,			/* PEXOCText                       81 */
_PEXEncodeText2D,		/* PEXOCText2D                     82 */
_PEXEncodeAnnoText,		/* PEXOCAnnotationText             83 */
_PEXEncodeAnnoText2D,		/* PEXOCAnnotationText2D           84 */
_PEXEncodePolyline,		/* PEXOCPolyline                   85 */
_PEXEncodePolyline2D,		/* PEXOCPolyline2D                 86 */
_PEXEncodePolylineSet,		/* PEXOCPolylineSetWithData        87 */
_PEXEncodeNURBCurve,		/* PEXOCNURBCurve                  88 */
_PEXEncodeFillArea,		/* PEXOCFillArea                   89 */
_PEXEncodeFillArea2D,		/* PEXOCFillArea2D                 90 */
_PEXEncodeFillAreaWithData,	/* PEXOCFillAreaWithData           91 */
_PEXEncodeFillAreaSet,		/* PEXOCFillAreaSet                92 */
_PEXEncodeFillAreaSet2D,	/* PEXOCFillAreaSet2D              93 */
_PEXEncodeFillAreaSetWithData,	/* PEXOCFillAreaSetWithData        94 */
_PEXEncodeTriangleStrip,	/* PEXOCTriangleStrip              95 */
_PEXEncodeQuadMesh,		/* PEXOCQuadrilateralMesh          96 */
_PEXEncodeSOFA,			/* PEXOCSetOfFillAreaSets          97 */
_PEXEncodeNURBSurface,		/* PEXOCNURBSurface                98 */
_PEXEncodeCellArray,		/* PEXOCCellArray                  99 */
_PEXEncodeCellArray2D,		/* PEXOCCellArray2D                100 */
_PEXEncodeExtendedCellArray,	/* PEXOCExtendedCellArray          101 */
_PEXEncodeGDP,			/* PEXOCGDP                        102 */
_PEXEncodeGDP2D,		/* PEXOCGDP2D                      103 */
_PEXEncodeNoop			/* PEXOCNoop                       104 */
};


/*
 * Decode OC function table.
 */

extern void _PEXDecodeEnumType(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeTableIndex(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeColor(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFloat(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeCARD16(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeVector2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeTextAlignment(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeCurveApprox(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeReflectionAttr(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeSurfaceApprox(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeCullMode(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeSwitch(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePatternSize(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePatternAttr2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePatternAttr(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeASF(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeLocalTransform(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeLocalTransform2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeGlobalTransform(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeGlobalTransform2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeModelClipVolume(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeModelClipVolume2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeRestoreModelClip(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeLightSourceState(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeID(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePSC(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeNameSet(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeExecuteStructure(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeLabel(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeApplicationData(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeGSE(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeMarkers(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePolyline(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeMarkers2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePolyline2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeText(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeText2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeAnnoText(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeAnnoText2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodePolylineSet(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeNURBCurve(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillArea(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillArea2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillAreaWithData(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillAreaSet(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillAreaSet2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeFillAreaSetWithData(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeTriangleStrip(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeQuadMesh(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeSOFA(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeNURBSurface(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeCellArray(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeCellArray2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeExtendedCellArray(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeGDP(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeGDP2D(int float_format, char **ocSrc, PEXOCData *ocDest);
extern void _PEXDecodeNoop(int float_format, char **ocSrc, PEXOCData *ocDest);

void (*(PEX_decode_oc_funcs[]))() = {
NULL,				/* DUMMY		           0 */
_PEXDecodeEnumType,		/* PEXOCMarkerType                 1 */
_PEXDecodeFloat,		/* PEXOCMarkerScale                2 */
_PEXDecodeTableIndex,		/* PEXOCMarkerColorIndex           3 */
_PEXDecodeColor,		/* PEXOCMarkerColor                4 */
_PEXDecodeTableIndex,		/* PEXOCMarkerBundleIndex          5 */
_PEXDecodeTableIndex,		/* PEXOCTextFontIndex              6 */
_PEXDecodeCARD16,		/* PEXOCTextPrecision              7 */
_PEXDecodeFloat,		/* PEXOCCharExpansion              8 */
_PEXDecodeFloat,		/* PEXOCCharSpacing                9 */
_PEXDecodeTableIndex,		/* PEXOCTextColorIndex             10 */
_PEXDecodeColor,		/* PEXOCTextColor                  11 */
_PEXDecodeFloat,		/* PEXOCCharHeight                 12 */
_PEXDecodeVector2D,		/* PEXOCCharUpVector               13 */
_PEXDecodeCARD16,		/* PEXOCTextPath                   14 */
_PEXDecodeTextAlignment,	/* PEXOCTextAlignment              15 */
_PEXDecodeFloat,		/* PEXOCATextHeight                16 */
_PEXDecodeVector2D,		/* PEXOCATextUpVector              17 */
_PEXDecodeCARD16,		/* PEXOCATextPath                  18 */
_PEXDecodeTextAlignment,	/* PEXOCATextAlignment             19 */
_PEXDecodeEnumType,		/* PEXOCATextStyle                 20 */
_PEXDecodeTableIndex,		/* PEXOCTextBundleIndex            21 */
_PEXDecodeEnumType,		/* PEXOCLineType                   22 */
_PEXDecodeFloat,		/* PEXOCLineWidth                  23 */
_PEXDecodeTableIndex,		/* PEXOCLineColorIndex             24 */
_PEXDecodeColor,		/* PEXOCLineColor                  25 */
_PEXDecodeCurveApprox,		/* PEXOCCurveApprox                26 */
_PEXDecodeEnumType,		/* PEXOCPolylineInterpMethod       27 */
_PEXDecodeTableIndex,		/* PEXOCLineBundleIndex            28 */
_PEXDecodeEnumType,		/* PEXOCInteriorStyle              29 */
_PEXDecodeTableIndex,		/* PEXOCInteriorStyleIndex         30 */
_PEXDecodeTableIndex,		/* PEXOCSurfaceColorIndex          31 */
_PEXDecodeColor,		/* PEXOCSurfaceColor               32 */
_PEXDecodeReflectionAttr,	/* PEXOCReflectionAttributes       33 */
_PEXDecodeEnumType,		/* PEXOCReflectionModel            34 */
_PEXDecodeEnumType,		/* PEXOCSurfaceInterpMethod        35 */
_PEXDecodeEnumType,		/* PEXOCBFInteriorStyle            36 */
_PEXDecodeTableIndex,		/* PEXOCBFInteriorStyleIndex       37 */
_PEXDecodeTableIndex,		/* PEXOCBFSurfaceColorIndex        38 */
_PEXDecodeColor,		/* PEXOCBFSurfaceColor             39 */
_PEXDecodeReflectionAttr,	/* PEXOCBFReflectionAttributes     40 */
_PEXDecodeEnumType,		/* PEXOCBFReflectionModel          41 */
_PEXDecodeEnumType,		/* PEXOCBFSurfaceInterpMethod      42 */
_PEXDecodeSurfaceApprox,	/* PEXOCSurfaceApprox              43 */
_PEXDecodeCullMode,		/* PEXOCFacetCullingMode           44 */
_PEXDecodeSwitch,		/* PEXOCFacetDistinguishFlag       45 */
_PEXDecodePatternSize,		/* PEXOCPatternSize                46 */
_PEXDecodePatternAttr2D,	/* PEXOCPatternAttributes2D        47 */
_PEXDecodePatternAttr,		/* PEXOCPatternAttributes          48 */
_PEXDecodeTableIndex,		/* PEXOCInteriorBundleIndex        49 */
_PEXDecodeSwitch,		/* PEXOCSurfaceEdgeFlag            50 */
_PEXDecodeEnumType,		/* PEXOCSurfaceEdgeType            51 */
_PEXDecodeFloat,		/* PEXOCSurfaceEdgeWidth           52 */
_PEXDecodeTableIndex,		/* PEXOCSurfaceEdgeColorIndex      53 */
_PEXDecodeColor,		/* PEXOCSurfaceEdgeColor           54 */
_PEXDecodeTableIndex,		/* PEXOCEdgeBundleIndex            55 */
_PEXDecodeASF,			/* PEXOCIndividualASF              56 */
_PEXDecodeLocalTransform,	/* PEXOCLocalTransform             57 */
_PEXDecodeLocalTransform2D,	/* PEXOCLocalTransform2D           58 */
_PEXDecodeGlobalTransform,	/* PEXOCGlobalTransform            59 */
_PEXDecodeGlobalTransform2D,	/* PEXOCGlobalTransform2D          60 */
_PEXDecodeSwitch,		/* PEXOCModelClipFlag              61 */
_PEXDecodeModelClipVolume,	/* PEXOCModelClipVolume            62 */
_PEXDecodeModelClipVolume2D,	/* PEXOCModelClipVolume2D          63 */
_PEXDecodeRestoreModelClip,	/* PEXOCRestoreModelClipVolume     64 */
_PEXDecodeTableIndex,		/* PEXOCViewIndex                  65 */
_PEXDecodeLightSourceState,	/* PEXOCLightSourceState           66 */
_PEXDecodeTableIndex,		/* PEXOCDepthCueIndex              67 */
_PEXDecodeID,			/* PEXOCPickID                     68 */
_PEXDecodeID,			/* PEXOCHLHSRID                    69 */
_PEXDecodeTableIndex,		/* PEXOCColorApproxIndex           70 */
_PEXDecodeEnumType,		/* PEXOCRenderingColorModel        71 */
_PEXDecodePSC,			/* PEXOCParaSurfCharacteristics    72 */
_PEXDecodeNameSet,		/* PEXOCAddToNameSet               73 */
_PEXDecodeNameSet,		/* PEXOCRemoveFromNameSet          74 */
_PEXDecodeExecuteStructure,	/* PEXOCExecuteStructure           75 */
_PEXDecodeLabel,		/* PEXOCLabel                      76 */
_PEXDecodeApplicationData,	/* PEXOCApplicationData            77 */
_PEXDecodeGSE,			/* PEXOCGSE                        78 */
_PEXDecodeMarkers,		/* PEXOCMarkers                    79 */
_PEXDecodeMarkers2D,		/* PEXOCMarkers2D                  80 */
_PEXDecodeText,			/* PEXOCText                       81 */
_PEXDecodeText2D,		/* PEXOCText2D                     82 */
_PEXDecodeAnnoText,		/* PEXOCAnnotationText             83 */
_PEXDecodeAnnoText2D,		/* PEXOCAnnotationText2D           84 */
_PEXDecodePolyline,		/* PEXOCPolyline                   85 */
_PEXDecodePolyline2D,		/* PEXOCPolyline2D                 86 */
_PEXDecodePolylineSet,		/* PEXOCPolylineSetWithData        87 */
_PEXDecodeNURBCurve,		/* PEXOCNURBCurve                  88 */
_PEXDecodeFillArea,		/* PEXOCFillArea                   89 */
_PEXDecodeFillArea2D,		/* PEXOCFillArea2D                 90 */
_PEXDecodeFillAreaWithData,	/* PEXOCFillAreaWithData           91 */
_PEXDecodeFillAreaSet,		/* PEXOCFillAreaSet                92 */
_PEXDecodeFillAreaSet2D,	/* PEXOCFillAreaSet2D              93 */
_PEXDecodeFillAreaSetWithData,	/* PEXOCFillAreaSetWithData        94 */
_PEXDecodeTriangleStrip,	/* PEXOCTriangleStrip              95 */
_PEXDecodeQuadMesh,		/* PEXOCQuadrilateralMesh          96 */
_PEXDecodeSOFA,			/* PEXOCSetOfFillAreaSets          97 */
_PEXDecodeNURBSurface,		/* PEXOCNURBSurface                98 */
_PEXDecodeCellArray,		/* PEXOCCellArray                  99 */
_PEXDecodeCellArray2D,		/* PEXOCCellArray2D                100 */
_PEXDecodeExtendedCellArray,	/* PEXOCExtendedCellArray          101 */
_PEXDecodeGDP,			/* PEXOCGDP                        102 */
_PEXDecodeGDP2D,		/* PEXOCGDP2D                      103 */
_PEXDecodeNoop			/* PEXOCNoop                       104 */
};

