/* $XConsortium: pl_oc_attr.c,v 1.7 92/08/26 13:06:11 mor Exp $ */

/******************************************************************************
Copyright 1987,1991 by Digital Equipment Corporation, Maynard, Massachusetts
Copyright 1992 by the Massachusetts Institute of Technology

                        All Rights Reserved

Permission to use, copy, modify, distribute, and sell this software and its
documentation for any purpose is hereby granted without fee, provided that
the above copyright notice appear in all copies and that both that copyright
notice and this permission notice appear in supporting documentation, and that
the name of Digital or M.I.T. not be used in advertising or publicity
pertaining to distribution of the software without specific, written prior
permission.  Digital and M.I.T. make no representations about the suitability
of this software for any purpose.  It is provided "as is" without express or
implied warranty.

DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.
******************************************************************************/

#include "PEXlib.h"
#include "PEXlibint.h"
#include "pl_oc_util.h"

extern void _PEXCopyPaddedBytesToOC(Display *display, int numBytes, char *data);


void
PEXSetMarkerType(Display *display, XID resource_id,
	PEXOCRequestType req_type, int type) {
    pexEnumTypeIndex	t = type;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCMarkerType,
	sizeof (pexEnumTypeIndex), &t);
}


void
PEXSetMarkerScale(Display *display, XID resource_id,
	PEXOCRequestType req_type, double scale) {
    float		s = scale;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCMarkerScale,
	sizeof (float), &s);
}


void
PEXSetMarkerColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCMarkerColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetMarkerColor(Display *display, XID resource_id,
	PEXOCRequestType req_type, int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCMarkerColor,
	sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetMarkerBundleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCMarkerBundleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetTextFontIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextFontIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetTextPrecision(Display *display, XID resource_id,
	PEXOCRequestType req_type, int precision) {
    CARD16		p = precision;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextPrecision,
	sizeof (CARD16), &p);
}


void
PEXSetCharExpansion(Display *display, XID resource_id,
	PEXOCRequestType req_type, double expansion) {
    float		e = expansion;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCCharExpansion,
	sizeof (float), &e);
}


void
PEXSetCharSpacing(Display *display, XID resource_id,
	PEXOCRequestType req_type, double spacing) {
    float		s = spacing;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCCharSpacing,
	sizeof (float), &s);
}


void
PEXSetTextColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetTextColor(Display *display, XID resource_id, PEXOCRequestType req_type,
	int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextColor,
	sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetCharHeight(Display *display, XID resource_id,
	PEXOCRequestType req_type, double height) {
    float		h = height;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCCharHeight,
	sizeof (float), &h);
}


void
PEXSetCharUpVector(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXVector2D *vector) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCCharUpVector,
	sizeof (PEXVector2D), vector);
}


void
PEXSetTextPath(Display *display, XID resource_id, PEXOCRequestType req_type,
	int path) {
    CARD16		p = path;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextPath,
	sizeof (CARD16), &p);
}


void
PEXSetTextAlignment(Display *display, XID resource_id,
	PEXOCRequestType req_type, int halignment, int valignment) {
    pexTextAlignmentData	a;

    a.vertical = valignment;
    a.horizontal = halignment;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextAlignment,
	sizeof (pexTextAlignmentData), &a);
}


void
PEXSetATextHeight(Display *display, XID resource_id,
	PEXOCRequestType req_type, double height) {
    float		h = height;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCATextHeight,
	sizeof (float), &h);
}


void
PEXSetATextUpVector(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXVector2D *vector) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCATextUpVector,
	sizeof (PEXVector2D), vector);
}


void
PEXSetATextPath(Display *display, XID resource_id, PEXOCRequestType req_type,
	int path) {
    CARD16		p = path;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCATextPath,
	sizeof (CARD16), &p);
}


void
PEXSetATextAlignment(Display *display, XID resource_id,
	PEXOCRequestType req_type, int halignment, int valignment) {
    pexTextAlignmentData	a;

    a.vertical = valignment;
    a.horizontal = halignment;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCATextAlignment,
	sizeof (pexTextAlignmentData), &a);
}


void
PEXSetATextStyle(Display *display, XID resource_id,
	PEXOCRequestType req_type, int style) {
    pexEnumTypeIndex	s = style;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCATextStyle,
	sizeof (pexEnumTypeIndex), &s);
}


void
PEXSetTextBundleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCTextBundleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetLineType(Display *display, XID resource_id, PEXOCRequestType req_type,
	int type) {
    pexEnumTypeIndex	t = type;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCLineType,
	sizeof (pexEnumTypeIndex), &t);
}


void
PEXSetLineWidth(Display *display, XID resource_id, PEXOCRequestType req_type,
	double width) {
    float		w = width;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCLineWidth,
	sizeof (float), &w);
}


void
PEXSetLineColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCLineColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetLineColor(Display *display, XID resource_id, PEXOCRequestType req_type,
	int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCLineColor,
	sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetCurveApprox(Display *display, XID resource_id,
	PEXOCRequestType req_type, int approxMethod, double tolerance) {
    pexCurveApprox	c;

    c.approxMethod = approxMethod;
    c.tolerance = tolerance;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCCurveApprox,
	sizeof (pexCurveApprox), &c);
}


void
PEXSetPolylineInterpMethod(Display *display, XID resource_id,
	PEXOCRequestType req_type, int method) {
    CARD16		m = method;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCPolylineInterpMethod,
	sizeof (CARD16), &m);
}


void
PEXSetLineBundleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCLineBundleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetInteriorStyle(Display *display, XID resource_id,
	PEXOCRequestType req_type, int style) {
    pexEnumTypeIndex	s = style;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCInteriorStyle,
	sizeof (pexEnumTypeIndex), &s);
}


void
PEXSetInteriorStyleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCInteriorStyleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetSurfaceColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetSurfaceColor(Display *display, XID resource_id,
	PEXOCRequestType req_type, int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceColor,
	sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetReflectionAttributes(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXReflectionAttributes *reflectionAttr) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCReflectionAttributes,
	sizeof (PEXReflectionAttributes) -
	AdjustSizeFromType (reflectionAttr->specular_color.type),
    	reflectionAttr);
}


void
PEXSetReflectionModel(Display *display, XID resource_id,
	PEXOCRequestType req_type, int model) {
    pexEnumTypeIndex	m = model;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCReflectionModel,
	sizeof (pexEnumTypeIndex), &m);
}


void
PEXSetSurfaceInterpMethod(Display *display, XID resource_id,
	PEXOCRequestType req_type, int method) {
    pexEnumTypeIndex	m = method;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceInterpMethod,
	sizeof (pexEnumTypeIndex), &m);
}


void
PEXSetBFInteriorStyle(Display *display, XID resource_id,
	PEXOCRequestType req_type, int style) {
    pexEnumTypeIndex	s = style;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFInteriorStyle,
	sizeof (pexEnumTypeIndex), &s);
}


void
PEXSetBFInteriorStyleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFInteriorStyleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetBFSurfaceColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFSurfaceColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetBFSurfaceColor(Display *display, XID resource_id,
	PEXOCRequestType req_type, int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFSurfaceColor,
        sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetBFReflectionAttributes(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXReflectionAttributes *reflectionAttr) {
    PEXAddSimpleOC (display, resource_id, req_type,
	PEXOCBFReflectionAttributes, sizeof (PEXReflectionAttributes) -
 	AdjustSizeFromType (reflectionAttr->specular_color.type),
     	reflectionAttr);
}


void
PEXSetBFReflectionModel(Display *display, XID resource_id,
	PEXOCRequestType req_type, int model) {
    pexEnumTypeIndex	m = model;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFReflectionModel,
	sizeof (pexEnumTypeIndex), &m);
}


void
PEXSetBFSurfaceInterpMethod(Display *display, XID resource_id,
	PEXOCRequestType req_type, int method) {
    pexEnumTypeIndex	m = method;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCBFSurfaceInterpMethod,
	sizeof (pexEnumTypeIndex), &m);
}


void
PEXSetSurfaceApprox(Display *display, XID resource_id,
	PEXOCRequestType req_type, int approxMethod, double uTolerance,
	double vTolerance) {
    pexSurfaceApprox	a;

    a.approxMethod = approxMethod;
    a.uTolerance = uTolerance;
    a.vTolerance = vTolerance;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceApprox,
	sizeof (pexSurfaceApprox), &a);
}


void
PEXSetFacetCullingMode(Display *display, XID resource_id,
	PEXOCRequestType req_type, int mode) {
    pexCullMode		m = mode;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCFacetCullingMode,
	sizeof (pexCullMode), &m);
}


void
PEXSetFacetDistinguishFlag(Display *display, XID resource_id,
	PEXOCRequestType req_type, int flag) {
    pexSwitch		f = flag;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCFacetDistinguishFlag,
	sizeof (pexSwitch), &f);
}


void
PEXSetPatternSize(Display *display, XID resource_id,
	PEXOCRequestType req_type, double width, double height) {
    pexVector2D		vec;

    vec.x = width;
    vec.y = height;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCPatternSize,
	sizeof (pexVector2D), &vec);
}


void
PEXSetPatternAttributes2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord2D *ref_point) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCPatternAttributes2D,
	sizeof (PEXCoord2D), ref_point);
}


void
PEXSetPatternAttributes(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord *refPt, PEXVector *vec1,
	PEXVector *vec2) {
    pexCoord3D		attr[3];

    attr[0].x = refPt->x;
    attr[0].y = refPt->y;
    attr[0].z = refPt->z;
    attr[1].x = vec1->x;
    attr[1].y = vec1->y;
    attr[1].z = vec1->z;
    attr[2].x = vec2->x;
    attr[2].y = vec2->y;
    attr[2].z = vec2->z;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCPatternAttributes,
	sizeof (attr), attr);
}


void
PEXSetInteriorBundleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCInteriorBundleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetSurfaceEdgeFlag(Display *display, XID resource_id,
	PEXOCRequestType req_type, int flag) {
    pexSwitch		f = flag;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceEdgeFlag,
	sizeof (pexSwitch), &f);
}


void
PEXSetSurfaceEdgeType(Display *display, XID resource_id,
	PEXOCRequestType req_type, int type) {
    pexEnumTypeIndex	t = type;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceEdgeType,
	sizeof (pexEnumTypeIndex), &t);
}


void
PEXSetSurfaceEdgeWidth(Display *display, XID resource_id,
	PEXOCRequestType req_type, double width) {
    float		w = width;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceEdgeWidth,
	sizeof (float), &w);
}


void
PEXSetSurfaceEdgeColorIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceEdgeColorIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetSurfaceEdgeColor(Display *display, XID resource_id,
	PEXOCRequestType req_type, int colorType, PEXColor *color) {
    PEXColorSpecifier	pcs;

    InitializeColorSpecifier (pcs, color, colorType);

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCSurfaceEdgeColor,
	sizeof (PEXColorSpecifier) - AdjustSizeFromType (colorType), &pcs);
}


void
PEXSetEdgeBundleIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCEdgeBundleIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetIndividualASF(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned long attribute, int value) {
    PEXASFData		asf;

    asf.attribute = attribute;
    asf.value = value;
    
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCIndividualASF,
        sizeof (PEXASFData), &asf);
}


void
PEXSetLocalTransform(Display *display, XID resource_id,
	PEXOCRequestType req_type, int compType, PEXMatrix transform) {
    pexLocalTransform	*pReq;

    PEXInitOC (display, resource_id, req_type, PEXOCLocalTransform, 
	LENOF (pexLocalTransform), 0, pexLocalTransform, pReq);

    if (pReq == NULL) return;

    pReq->compType = compType;
    COPY_AREA (transform, pReq->matrix, sizeof (pexMatrix));

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetLocalTransform2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, int compType, PEXMatrix3x3 transform) {
    pexLocalTransform2D	*pReq;

    PEXInitOC (display, resource_id, req_type, PEXOCLocalTransform2D, 
	LENOF (pexLocalTransform2D), 0, pexLocalTransform2D, pReq);

    if (pReq == NULL) return;

    pReq->compType = compType;
    COPY_AREA (transform, pReq->matrix3X3, sizeof (pexMatrix3X3));

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetGlobalTransform(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXMatrix transform) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCGlobalTransform,
	sizeof (PEXMatrix), transform);
}


void
PEXSetGlobalTransform2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXMatrix3x3 transform) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCGlobalTransform2D,
	sizeof (PEXMatrix3x3), transform);
}


void
PEXSetModelClipFlag(Display *display, XID resource_id,
	PEXOCRequestType req_type, int flag) {
    pexSwitch		f = flag;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCModelClipFlag,
	sizeof (pexSwitch), &f);
}


void
PEXSetModelClipVolume(Display *display, XID resource_id,
	PEXOCRequestType req_type, int op, unsigned int numHalfSpaces,
	PEXHalfSpace *halfSpaces) {
    pexModelClipVolume 	*pReq;
    int			lenofData;


    /*
     * Initialize the OC request.
     */

    lenofData = NUMWORDS (numHalfSpaces * sizeof (PEXHalfSpace));

    PEXInitOC (display, resource_id, req_type, PEXOCModelClipVolume, 
	LENOF (pexModelClipVolume), lenofData, pexModelClipVolume, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the request header data. 
     */

    pReq->modelClipOperator = op; 
    pReq->numHalfSpaces = numHalfSpaces;


    /*
     * Copy the oc data.
     */

    PEXCopyWordsToOC (display, lenofData, (char *) halfSpaces);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetModelClipVolume2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, int op, unsigned int numHalfSpaces,
	PEXHalfSpace2D *halfSpaces) {
    pexModelClipVolume2D 	*pReq;
    int				lenofData;


    /*
     * Initialize the OC request.
     */

    lenofData = NUMWORDS (numHalfSpaces * sizeof (PEXHalfSpace2D));

    PEXInitOC (display, resource_id, req_type, PEXOCModelClipVolume2D, 
	LENOF (pexModelClipVolume2D), lenofData, pexModelClipVolume2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the request header data. 
     */

    pReq->modelClipOperator = op; 
    pReq->numHalfSpaces = numHalfSpaces;


    /*
     * Copy the oc data.
     */

    PEXCopyWordsToOC (display, lenofData, (char *) halfSpaces);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXRestoreModelClipVolume(Display *display, XID resource_id,
	PEXOCRequestType req_type) {
    PEXAddSimpleOC (display, resource_id, req_type,
	PEXOCRestoreModelClipVolume, 0, (char *) NULL);
}


void
PEXSetViewIndex(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCViewIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetLightSourceState(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int numEnable, PEXTableIndex *enable,
	unsigned int numDisable, PEXTableIndex *disable) {
    pexLightState	*pReq;
    int			sizofEnableList = numEnable * sizeof (CARD16);
    int			sizofDisableList = numDisable * sizeof (CARD16);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCLightSourceState,
	LENOF (pexLightState),
	NUMWORDS (sizofEnableList) + NUMWORDS (sizofDisableList),
	pexLightState, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the request header data. 
     */

    pReq->numEnable = numEnable;
    pReq->numDisable = numDisable;


    /*
     * Copy the oc data.
     */

    _PEXCopyPaddedBytesToOC (display, sizofEnableList, (char *) enable); 
    _PEXCopyPaddedBytesToOC (display, sizofDisableList, (char *) disable); 

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetDepthCueIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCDepthCueIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetPickID(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned long id) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCPickID,
	sizeof (CARD32), &id);
}


void
PEXSetHLHSRID(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned long id) {
    PEXAddSimpleOC (display, resource_id, req_type, PEXOCHLHSRID,
	sizeof (CARD32), &id);
}


void
PEXSetColorApproxIndex(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int index) {
    pexTableIndex	i = index;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCColorApproxIndex,
	sizeof (pexTableIndex), &i);
}


void
PEXSetParaSurfCharacteristics(Display *display, XID resource_id,
	PEXOCRequestType req_type, int pscType, PEXPSCData *pscData) {
    pexParaSurfCharacteristics 	*pReq;
    int                 	lenofData;


    /*
     * Initialize the OC request.
     */

    lenofData = 0; 
    if (pscType == PEXPSCIsoCurves)
    {
	lenofData = LENOF (PEXPSCIsoparametricCurves);
    }
    else if (pscType == PEXPSCMCLevelCurves || pscType == PEXPSCWCLevelCurves)
    {
	lenofData = NUMWORDS (sizeof (pexPSC_LevelCurves) +
		(pscData->level_curves.count * sizeof (float)));
    }

    PEXInitOC (display, resource_id, req_type, PEXOCParaSurfCharacteristics,
	LENOF (pexParaSurfCharacteristics), lenofData,
	pexParaSurfCharacteristics, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the request header data. 
     */

    pReq->characteristics = pscType;
    pReq->length = NUMBYTES (lenofData);


    /*
     * Copy the oc data.
     */

    if (lenofData > 0)
    {
	if (pscType == PEXPSCIsoCurves)
	{
	    PEXCopyWordsToOC (display, lenofData, (char *) pscData);
	}
	else if (pscType == PEXPSCMCLevelCurves ||
	    pscType == PEXPSCWCLevelCurves)
	{
	    PEXCopyBytesToOC (display,  sizeof (pexPSC_LevelCurves),
		(char *) pscData);

	    PEXCopyBytesToOC (display,
		pscData->level_curves.count * sizeof (float),
		(char *) (pscData->level_curves.parameters));
	}
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetRenderingColorModel(Display *display, XID resource_id,
	PEXOCRequestType req_type, int model) {
    pexEnumTypeIndex	m = model;

    PEXAddSimpleOC (display, resource_id, req_type, PEXOCRenderingColorModel,
	sizeof (pexEnumTypeIndex), &m);
}


void
PEXAddToNameSet(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned long numNames, PEXName *names) {
    PEXAddListOC (display, resource_id, req_type, PEXOCAddToNameSet,
	False /* count needed */,
	numNames, sizeof (PEXName), (char *) names);
}


void
PEXRemoveFromNameSet(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned long numNames, PEXName *names) {
    PEXAddListOC (display, resource_id, req_type, PEXOCRemoveFromNameSet,
	False /* count needed */, 
	numNames, sizeof (PEXName), (char *) names);
}
