/* $XConsortium: pl_oc_prim.c,v 1.11 92/11/10 11:45:32 mor Exp $ */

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
PEXMarkers(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned int numPoints, PEXCoord *points) {
    PEXAddListOC (display, resource_id, req_type, PEXOCMarkers,
    	False /* count needed */,
	numPoints, sizeof (PEXCoord), (char *) points);
}


void
PEXMarkers2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned int numPoints, PEXCoord2D *points) {
    PEXAddListOC (display, resource_id, req_type, PEXOCMarkers2D,
	False /* count needed */,
	numPoints, sizeof (PEXCoord2D), (char *) points);
}


void
PEXText(Display *display, XID resource_id, PEXOCRequestType req_type,
	PEXCoord *origin, PEXVector *vec1, PEXVector *vec2, int count,
	char *string) {
    pexText	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCText,
	LENOF (pexText), 
	LENOF (pexMonoEncoding) + NUMWORDS (count),
	pexText, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the text request header data. 
     */

    pReq->origin = *(pexCoord3D *) origin;
    pReq->vector1 = *(pexVector3D *) vec1;
    pReq->vector2 = *(pexVector3D *) vec2;
    pReq->numEncodings = (CARD16) 1;


    /*
     * Store the mono-encoded string.
     */

    StoreDefaultMonoString (display, count, string);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXText2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	PEXCoord2D *origin, int count, char *string) {
    pexText2D	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCText2D,
	LENOF (pexText2D), 
	LENOF (pexMonoEncoding) + NUMWORDS (count),
	pexText2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the text header request data. 
     */

    pReq->origin = *(pexCoord2D *) origin;
    pReq->numEncodings = (CARD16) 1;


    /*
     * Store the mono-encoded string.
     */

    StoreDefaultMonoString (display, count, string);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXAnnotationText(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord *origin, PEXCoord *offset, int count,
	char *string) {
    pexAnnotationText	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCAnnotationText,
	LENOF (pexAnnotationText),
	LENOF (pexMonoEncoding) + NUMWORDS (count),
	pexAnnotationText, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the atext request header data. 
     */

    pReq->origin = *(pexCoord3D *) origin;
    pReq->offset = *(pexCoord3D *) offset;
    pReq->numEncodings = (CARD16) 1;


    /*
     * Store the mono-encoded string.
     */

    StoreDefaultMonoString (display, count, string);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXAnnotationText2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord2D *origin, PEXCoord2D *offset,
	int count, char *string) {
    pexAnnotationText2D	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCAnnotationText2D,
	LENOF (pexAnnotationText2D), 
	LENOF (pexMonoEncoding) + NUMWORDS (count),
	pexAnnotationText2D, pReq);

    if (pReq == NULL) return;


    /*
     * Store the atext request header data. 
     */

    pReq->origin = *(pexCoord2D *) origin;
    pReq->offset = *(pexCoord2D *) offset;
    pReq->numEncodings = (CARD16) 1;


    /*
     * Store the mono-encoded string.
     */

    StoreDefaultMonoString (display, count, string);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXEncodedText(Display *display, XID resource_id, PEXOCRequestType req_type,
	PEXCoord *origin, PEXVector *vec1, PEXVector *vec2,
	unsigned int numEncodings, PEXEncodedTextData *encodedTextList) {
    pexText		*pReq;
    int 		lenofStrings, i;
    PEXEncodedTextData  *nextString;


    /*
     * Get length of mono-encoded strings. 
     */

    GetStringsLength (numEncodings, encodedTextList, lenofStrings);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCText,
	LENOF (pexText), lenofStrings, pexText, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the text request header data. 
     */

    pReq->origin = *(pexCoord3D *) origin;
    pReq->vector1 = *(pexVector3D *) vec1;
    pReq->vector2 = *(pexVector3D *) vec2;
    pReq->numEncodings = (CARD16) numEncodings;


    /*
     * Store the mono-encoded string.
     */

    StoreMonoStrings (display, numEncodings, encodedTextList);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXEncodedText2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord2D *origin, unsigned int numEncodings,
	PEXEncodedTextData *encodedTextList) {
    pexText2D		*pReq;
    PEXEncodedTextData	*nextString;
    int 		lenofStrings, i;


    /*
     * Get length of mono-encoded strings. 
     */

    GetStringsLength (numEncodings, encodedTextList, lenofStrings);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCText2D,
	LENOF (pexText2D), lenofStrings, pexText2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the text header request data. 
     */

    pReq->origin = *(pexCoord2D *) origin;
    pReq->numEncodings = (CARD16) numEncodings;


    /*
     * Store the mono-encoded string.
     */

    StoreMonoStrings (display, numEncodings, encodedTextList);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXEncodedAnnoText(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord *origin, PEXCoord *offset,
	unsigned int numEncodings, PEXEncodedTextData *encodedTextList) {
    pexAnnotationText	*pReq;
    PEXEncodedTextData	*nextString;
    int 		lenofStrings, i;


    /*
     * Get length of mono-encoded strings. 
     */

    GetStringsLength (numEncodings, encodedTextList, lenofStrings);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCAnnotationText,
	LENOF (pexAnnotationText), lenofStrings, pexAnnotationText, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the atext request header data. 
     */

    pReq->origin = *(pexCoord3D *) origin;
    pReq->offset = *(pexCoord3D *) offset;
    pReq->numEncodings = (CARD16) numEncodings;


    /*
     * Store the mono-encoded string.
     */

    StoreMonoStrings (display, numEncodings, encodedTextList);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXEncodedAnnoText2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord2D *origin, PEXCoord2D *offset,
	unsigned int numEncodings, PEXEncodedTextData *encodedTextList) {
    pexAnnotationText2D	*pReq;
    PEXEncodedTextData	*nextString;
    int 		lenofStrings, i;


    /*
     * Get length of mono-encoded strings. 
     */

    GetStringsLength (numEncodings, encodedTextList, lenofStrings);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCAnnotationText2D,
	LENOF (pexAnnotationText2D), lenofStrings, pexAnnotationText2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the atext request header data. 
     */

    pReq->origin = *(pexCoord2D *) origin;
    pReq->offset = *(pexCoord2D *) offset;
    pReq->numEncodings = (CARD16) numEncodings;


    /*
     * Store the mono-encoded string.
     */

    StoreMonoStrings (display, numEncodings, encodedTextList);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXPolyline(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned int numVertices, PEXCoord *vertices) {
    PEXAddListOC (display, resource_id, req_type, PEXOCPolyline,
	False /* count needed */,
	numVertices, sizeof (PEXCoord), (char *) vertices);
}


void
PEXPolyline2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	unsigned int numVertices, PEXCoord2D *vertices) {
    PEXAddListOC (display, resource_id, req_type, PEXOCPolyline2D,
	False /* count needed */,
	numVertices, sizeof (PEXCoord2D), (char *) vertices);
}


void
PEXPolylineSetWithData(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int vertexAttributes, int colorType,
	unsigned int numPolylines, PEXListOfVertex *polylines) {
    pexPolylineSet	*pReq;
    CARD32 		*pData;
    int			numPoints, i;
    int			lenofVertex;


    /* 
     * Calculate the total number of vertices.
     */

    for (i = 0, numPoints = 0; i < numPolylines; i++)
	numPoints += polylines[i].count;


    /* 
     * Calculate how big each vertex is.
     */

    lenofVertex = LENOF (PEXCoord) +
	((vertexAttributes & PEXGAColor) ? GetColorLength (colorType) : 0); 


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCPolylineSetWithData, 
	LENOF (pexPolylineSet), 
	numPolylines + (numPoints * lenofVertex),
	pexPolylineSet, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the polyline request header data. 
     */

    pReq->colorType = colorType;
    pReq->vertexAttribs = vertexAttributes;
    pReq->numLists = numPolylines;


    /* 
     * For each polyline store a count and then the list of vertices. 
     * Note that the vertices are padded to end on a word boundary
     */

    for (i = 0; i < numPolylines; i++)
    {
	pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
	*pData = polylines[i].count;  

	PEXCopyWordsToOC (display, polylines[i].count * lenofVertex, 
	    (char *) polylines[i].vertices.no_data);
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXNURBCurve(Display *display, XID resource_id, PEXOCRequestType req_type,
	int rationality, int order, float *knots, unsigned int numPoints,
	PEXArrayOfCoord points, double tmin, double tmax) {
    pexNurbCurve 	*pReq;
    int			lenofVertexList;
    int			lenofKnotList;


    /* 
     * Calculate the number of words in the vertex list and knot list.  The 
     * number of knots = order + number of points.
     */

    lenofVertexList = numPoints * ((rationality == PEXRational) ?
	LENOF (PEXCoord4D) : LENOF (PEXCoord));
    lenofKnotList = order + numPoints;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCNURBCurve,
	LENOF (pexNurbCurve),
	lenofKnotList + lenofVertexList,
	pexNurbCurve, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the nurb request header data. 
     */

    pReq->curveOrder = order;
    pReq->coordType = rationality;
    pReq->tmin = tmin;
    pReq->tmax = tmax;
    pReq->numKnots = order + numPoints;
    pReq->numPoints = numPoints;


    /*
     * Store the knot list and the vertex list.
     */

    PEXCopyWordsToOC (display, lenofKnotList, (char *) knots);
    PEXCopyWordsToOC (display, lenofVertexList, (char *) points.point);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillArea(Display *display, XID resource_id, PEXOCRequestType req_type,
	int shape, int ignoreEdges, unsigned int numPoints, PEXCoord *points) {
    pexFillArea		*pReq;
    int			lenofVertexList;


    /*
     * Initialize the OC request.
     */

    lenofVertexList = numPoints * LENOF (PEXCoord);

    PEXInitOC (display, resource_id, req_type, PEXOCFillArea,
	LENOF (pexFillArea), lenofVertexList, pexFillArea, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area request data. 
     */

    pReq->shape = shape;
    pReq->ignoreEdges = ignoreEdges;


    /*
     * Copy the vertex data to the oc.
     */

    PEXCopyWordsToOC (display, lenofVertexList, (char *) points);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillArea2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	int shape, int ignoreEdges, unsigned int numPoints, PEXCoord2D *points) {
    pexFillArea2D	*pReq;
    int			lenofVertexList;


    /*
     * Initialize the OC request.
     */

    lenofVertexList = numPoints * LENOF (PEXCoord2D);

    PEXInitOC (display, resource_id, req_type, PEXOCFillArea2D,
        LENOF (pexFillArea2D), lenofVertexList, pexFillArea2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area request data. 
     */

    pReq->shape = shape;
    pReq->ignoreEdges = ignoreEdges;


    /*
     * Copy the vertex data to the oc.
     */

    PEXCopyWordsToOC (display, lenofVertexList, (char *) points);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillAreaWithData(Display *display, XID resource_id,
	PEXOCRequestType req_type, int shape, int ignoreEdges,
	unsigned int facetAttributes, unsigned int vertexAttributes, int colorType,
	PEXFacetData *facetData, unsigned int numVertices,
	PEXArrayOfVertex vertices) {
    pexExtFillArea 	*pReq;
    CARD32		*pData;
    int			lenofFacetData;
    int			lenofVertex;
    int			lenofColor;


    /* 
     * Calculate the number of words in the optional facet data and the
     * number of words per vertex.
     */

    lenofColor = GetColorLength (colorType);
    lenofFacetData = GetFacetDataLength (facetAttributes, lenofColor); 
    lenofVertex = GetVertexWithDataLength (vertexAttributes, lenofColor);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCFillAreaWithData,
	LENOF (pexExtFillArea),
	lenofFacetData + 1 /* count */ + numVertices * lenofVertex,
        pexExtFillArea, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area request header data. 
     */

    pReq->shape = shape;
    pReq->ignoreEdges = ignoreEdges;
    pReq->colorType = colorType;
    pReq->facetAttribs = facetAttributes;
    pReq->vertexAttribs = vertexAttributes;


    /*
     * Copy the facet data and vertices to the oc.
     */

    if (facetAttributes)
        PEXCopyWordsToOC (display, lenofFacetData, (char *) facetData);

    pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
    *pData = numVertices;

    PEXCopyWordsToOC (display, lenofVertex * numVertices,
	(char *) vertices.no_data);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillAreaSet(Display *display, XID resource_id, PEXOCRequestType req_type,
	int shape, int ignoreEdges, int contourHint, unsigned int numFillAreas,
	PEXListOfCoord *vertices) {
    pexFillAreaSet	*pReq;
    CARD32		*pData;
    int			numPoints, i;


    /* 
     * Calculate the total number of vertices 
     */

    for (i = 0, numPoints = 0; i < numFillAreas; i++)
	numPoints += vertices[i].count;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCFillAreaSet,
	LENOF (pexFillAreaSet),
	numFillAreas /* counts */ + (numPoints * LENOF (PEXCoord)),
	pexFillAreaSet, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area set request header data. 
     */

    pReq->shape = shape; 
    pReq->ignoreEdges = ignoreEdges;
    pReq->contourHint = contourHint;
    pReq->numLists = numFillAreas;


    /*
     * Now store the fill area set.  Each fill area in the set consists of
     * a vertex count followed a polygon.
     */

    for (i = 0; i < numFillAreas; i++)
    {
	pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
	*pData = vertices[i].count;

	PEXCopyWordsToOC (display, vertices[i].count * LENOF (PEXCoord), 
	    (char *) vertices[i].points);
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillAreaSet2D(Display *display, XID resource_id,
	PEXOCRequestType req_type, int shape, int ignoreEdges, int contourHint,
	unsigned int numFillAreas, PEXListOfCoord2D *vertices) {
    pexFillAreaSet2D	*pReq;
    CARD32		*pData;
    int			numPoints, i;


    /* 
     * Calculate the total number of vertices 
     */

    for (i = 0, numPoints = 0; i < numFillAreas; i++)
	numPoints += vertices[i].count;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCFillAreaSet2D,
	LENOF (pexFillAreaSet2D),
	numFillAreas /* counts */ + (numPoints * LENOF (PEXCoord2D)), 
	pexFillAreaSet2D, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area set request header data. 
     */

    pReq->shape = shape;
    pReq->ignoreEdges = ignoreEdges;
    pReq->contourHint = contourHint;
    pReq->numLists = numFillAreas;


    /*
     * Now store the fill area set.  Each fill area in the set consists of
     * a vertex count followed a polygon.
     */

    for (i = 0; i < numFillAreas; i++)
    {
	pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
	*pData = vertices[i].count;  

	PEXCopyWordsToOC (display, vertices[i].count * LENOF (PEXCoord2D), 
	   (char *) vertices[i].points);
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXFillAreaSetWithData(Display *display, XID resource_id,
	PEXOCRequestType req_type, int shape, int ignoreEdges, int contourHint,
	unsigned int facetAttributes, unsigned int vertexAttributes, int colorType,
	unsigned int numFillAreas, PEXFacetData *facetData,
	PEXListOfVertex *vertices) {
    pexExtFillAreaSet		*pReq;
    CARD32			*pData;
    int				lenofColor;
    int				lenofFacetData;
    int				lenofVertex;
    int				numVertices, j;


    /* 
     * Calculate the size of the facet data and vertex data.
     */

    lenofColor = GetColorLength (colorType);
    lenofFacetData = GetFacetDataLength (facetAttributes, lenofColor); 
    lenofVertex = GetVertexWithDataLength (vertexAttributes, lenofColor);

    if (vertexAttributes & PEXGAEdges)
	lenofVertex++; 			/* edge switch is CARD32 */

    for (j = 0, numVertices = 0; j < numFillAreas; j++)
	numVertices += vertices[j].count;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCFillAreaSetWithData, 
	LENOF (pexExtFillAreaSet), 
	lenofFacetData + numFillAreas + numVertices * lenofVertex,
	pexExtFillAreaSet, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the fill area set request header data. 
     */

    pReq->shape = shape;
    pReq->ignoreEdges = ignoreEdges;
    pReq->contourHint = contourHint;
    pReq->colorType = colorType;
    pReq->facetAttribs = facetAttributes;
    pReq->vertexAttribs = vertexAttributes;
    pReq->numLists = numFillAreas;


    /*
     * Copy the facet data
     */

    if (facetAttributes)
	PEXCopyWordsToOC (display, lenofFacetData, (char *) facetData);


    /*
     * Copy the polygon vertices, preceded by a count.
     * Note that the vertices are padded to end on a word boundary.
     */

    for (j = 0; j < numFillAreas; j++)
    {
	pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
	*pData = vertices[j].count; 

	PEXCopyWordsToOC (display, vertices[j].count * lenofVertex,
	    (char *) vertices[j].vertices.no_data);
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXSetOfFillAreaSets(Display *display, XID resource_id,
	PEXOCRequestType req_type, int shape, unsigned int facetAttributes,
	unsigned int vertexAttributes, unsigned int edgeAttributes, int contourHint,
	int contoursAllOne, int colorType, unsigned int numFillAreaSets,
	PEXArrayOfFacetData facetData, unsigned int numVertices,
	PEXArrayOfVertex vertices, unsigned int numIndices, PEXSwitch *edgeFlags,
	PEXConnectivityData *connectivity) {
    pexSOFAS		*pReq;
    PEXConnectivityData *pConnectivity;
    PEXListOfUShort 	*pList;
    int 		lenofColor;
    int 		lenofFacet;
    int 		lenofVertex;
    int 		sizeofEdge;
    int			totLength;
    int 		numContours;
    int 		count = 0;
    int			i, j, cbytes;
    CARD16		*pData;


    /* 
     * Calculate the total number of contours.
     */

    numContours = 0;
    pConnectivity = connectivity;
    for (i = 0; i < numFillAreaSets; i++, pConnectivity++)
	numContours += pConnectivity->count;


    /* 
     * Calculate the size of the facet data and vertex data
     */

    lenofColor = GetColorLength (colorType);
    lenofFacet = GetFacetDataLength (facetAttributes, lenofColor); 
    lenofVertex = GetVertexWithDataLength (vertexAttributes, lenofColor);
    sizeofEdge = edgeAttributes ? sizeof (CARD8) : 0;

    cbytes = sizeof (CARD16) * (numFillAreaSets + numContours + numIndices);

    totLength = (lenofFacet * numFillAreaSets) + (lenofVertex * numVertices) + 
	NUMWORDS (sizeofEdge * numIndices) + NUMWORDS (cbytes);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCSetOfFillAreaSets,
	LENOF (pexSOFAS), totLength, pexSOFAS, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the SOFA request header data. 
     */

    pReq->shape = shape;
    pReq->colorType = colorType;
    pReq->FAS_Attributes = facetAttributes;
    pReq->vertexAttributes = vertexAttributes;
    pReq->edgeAttributes = edgeAttributes ? PEXOn : PEXOff;
    pReq->contourHint = contourHint;
    pReq->contourCountsFlag = contoursAllOne;
    pReq->numFAS = numFillAreaSets;
    pReq->numVertices = numVertices;
    pReq->numEdges = numIndices;
    pReq->numContours = numContours;


    /*
     * Copy the facet and vertex data to the oc.
     */

    if (facetAttributes )
	PEXCopyWordsToOC (display, lenofFacet * numFillAreaSets,
            (char *) facetData.index);

    PEXCopyWordsToOC (display, lenofVertex * numVertices,
            (char *) vertices.no_data);

    if (edgeAttributes)
	_PEXCopyPaddedBytesToOC (display, numIndices * sizeof (CARD8),
	    (char *) edgeFlags);


    /*
     * Now add the connectivity data.
     */

    pConnectivity = connectivity;

    for (i = 0 ; i < numFillAreaSets; i++)
    {
	pData = (CARD16 *) PEXGetOCAddr (display, sizeof (CARD16));
	*pData = count = pConnectivity->count;

	for (j = 0, pList = pConnectivity->lists; j < count; j++, pList++)
	{
	    pData = (CARD16 *) PEXGetOCAddr (display, sizeof (CARD16));
	    *pData = pList->count;

	    PEXCopyBytesToOC (display, pList->count * sizeof (CARD16),
		(char *) pList->shorts);
	}

	pConnectivity++;
    }

    if (PAD (cbytes))
	PEXGetOCAddr (display, PAD (cbytes));

    PEXFinishOC (display);
    PEXSyncHandle (display);
}

