/* split from pl_oc_prim.c to avoid pcc ICEs */
#include "PEXlib.h"
#include "PEXlibint.h"
#include "pl_oc_util.h"


void
PEXTriangleStrip(Display *display, XID resource_id,
	PEXOCRequestType req_type, unsigned int facetAttributes,
	unsigned int vertexAttributes, int colorType, PEXArrayOfFacetData facetData,
	unsigned int numVertices, PEXArrayOfVertex vertices) {
    pexTriangleStrip	*pReq;
    int			lenofColor;
    int			lenofFacetDataList;
    int			lenofVertexList;


    /* 
     * Calculate number of words in the list of facet data and the vertex list.
     */

    lenofColor = GetColorLength (colorType);
    lenofFacetDataList = (numVertices - 2) *
	GetFacetDataLength (facetAttributes, lenofColor); 
    lenofVertexList = numVertices *
	GetVertexWithDataLength (vertexAttributes, lenofColor);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCTriangleStrip, 
	LENOF (pexTriangleStrip),
	lenofFacetDataList + lenofVertexList,
	pexTriangleStrip, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the triangle strip request header data. 
     */

    pReq->colorType = colorType;
    pReq->facetAttribs = facetAttributes;
    pReq->vertexAttribs = vertexAttributes;
    pReq->numVertices = numVertices;


    /*
     * Copy the facet data and vertices to the oc.
     */

    if (facetAttributes)
        PEXCopyWordsToOC (display, lenofFacetDataList,
	    (char *) facetData.index);

    PEXCopyWordsToOC (display, lenofVertexList, (char *) vertices.no_data);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXQuadrilateralMesh(Display *display, XID resource_id,
	PEXOCRequestType req_type, int shape, unsigned int facetAttributes,
	unsigned int vertexAttributes, int colorType, PEXArrayOfFacetData facetData,
	unsigned int colCount, unsigned int rowCount, PEXArrayOfVertex vertices) {
    pexQuadrilateralMesh 	*pReq;
    int				lenofColor;
    int				lenofFacetDataList;
    int				lenofVertexList;


    /* 
     * Calculate the number of words in the facet data list and vertex list.
     */

    lenofColor = GetColorLength (colorType);
    lenofFacetDataList = ((rowCount - 1) * (colCount - 1)) *
	GetFacetDataLength (facetAttributes, lenofColor); 
    lenofVertexList = rowCount * colCount *
	GetVertexWithDataLength (vertexAttributes, lenofColor);


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCQuadrilateralMesh, 
	LENOF (pexQuadrilateralMesh),
	lenofFacetDataList + lenofVertexList,
	pexQuadrilateralMesh, pReq);

    if (pReq == NULL) return;


    /* 
     * Store the quad mesh request header data. 
     */

    pReq->colorType = colorType;
    pReq->mPts = colCount;
    pReq->nPts = rowCount;
    pReq->facetAttribs = facetAttributes;
    pReq->vertexAttribs = vertexAttributes;
    pReq->shape = shape;


    /*
     * Copy the facet data and vertices to the oc.
     */

    if (facetAttributes)
        PEXCopyWordsToOC (display, lenofFacetDataList,
            (char *) facetData.index);

    PEXCopyWordsToOC (display, lenofVertexList, (char *) vertices.no_data);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXNURBSurface(Display *display, XID resource_id, PEXOCRequestType req_type,
	int rationality, int uorder, int vorder, float *uknots, float *vknots,
	unsigned int numMPoints, unsigned int numNPoints, PEXArrayOfCoord points,
	unsigned int numTrimLoops, PEXListOfTrimCurve *trimLoops) {
    pexNurbSurface	*pReq;
    pexTrimCurve	*pTCHead;
    PEXTrimCurve	*ptrimCurve;
    PEXListOfTrimCurve	*ptrimLoop;
    CARD32		*pData;
    int			lenofVertexList;
    int			lenofUKnotList;
    int			lenofVKnotList;
    int			lenofTrimData;
    int			thisLength, i;
    int			count = 0;


    /* 
     * Calculate the number of words in the vertex list and the knot lists.
     */

    lenofVertexList = numMPoints * numNPoints *
        ((rationality == PEXRational) ? LENOF (PEXCoord4D) : LENOF (PEXCoord));
    lenofUKnotList = uorder + numMPoints;
    lenofVKnotList = vorder + numNPoints;


    /* 
     * Calculate the number of words in the trim curve data.  Note that the
     * vertices for the trim curve are in parametric space so they are either
     * 3D or 2D.
     */

    lenofTrimData = numTrimLoops * LENOF (CARD32);   /* count per loop */

    for (i = 0, ptrimLoop = trimLoops; i < numTrimLoops; i++, ptrimLoop++)
    {
	ptrimCurve = ptrimLoop->curves;
	count = ptrimLoop->count;
		
	while (count--)
	{
	    lenofTrimData += (LENOF (pexTrimCurve) +
		ptrimCurve->count + ptrimCurve->order +     /* knot list */
		ptrimCurve->count *
		(ptrimCurve->rationality == PEXRational ?
		    LENOF (pexCoord3D) : LENOF (pexCoord2D)));
	    ptrimCurve++;
	}
    }


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCNURBSurface,
	LENOF (pexNurbSurface),
	(lenofUKnotList + lenofVKnotList + lenofVertexList + lenofTrimData), 
	pexNurbSurface, pReq);

    if (pReq == NULL) return;


    /*
     * Store the nurb surface request header data.
     */

    pReq->type = rationality;
    pReq->uOrder = uorder;
    pReq->vOrder = vorder;
    pReq->numUknots = uorder + numMPoints;
    pReq->numVknots = vorder + numNPoints;
    pReq->mPts = numMPoints;
    pReq->nPts = numNPoints;
    pReq->numLists = numTrimLoops;


    /*
     * Now copy the knot lists and the vertex list.
     */

    PEXCopyWordsToOC (display, lenofUKnotList, (char *) uknots);
    PEXCopyWordsToOC (display, lenofVKnotList, (char *) vknots);
    PEXCopyWordsToOC (display, lenofVertexList, (char *) points.point);


    /* 
     * Now add the list of trim curve (LISTofTrimCurve).  A trim curve list
     * consists of a count followed by a list of trim curves. 
     */

    for (i = 0, ptrimLoop = trimLoops; i < numTrimLoops; i++, ptrimLoop++)
    {
	pData = (CARD32 *) PEXGetOCAddr (display, sizeof (CARD32));
	*pData = count = ptrimLoop->count;

	ptrimCurve = ptrimLoop->curves;

	while (count--)
	{
	    /*
	     * Add the trim curve header data.
	     */

	    thisLength = ptrimCurve->order + ptrimCurve->count;

	    pTCHead = (pexTrimCurve *)
		PEXGetOCAddr (display, sizeof (pexTrimCurve));

	    pTCHead->visibility = (pexSwitch) ptrimCurve->visibility;
	    pTCHead->order = (CARD16) ptrimCurve->order;
	    pTCHead->type = (pexCoordType) ptrimCurve->rationality;
	    pTCHead->approxMethod = (INT16) ptrimCurve->approx_method;
	    pTCHead->tolerance = (float) ptrimCurve->tolerance;
	    pTCHead->tMin = (float) ptrimCurve->tmin;
	    pTCHead->tMax = (float) ptrimCurve->tmax;
	    pTCHead->numKnots = thisLength;
	    pTCHead->numCoord = ptrimCurve->count;


	    /*
	     * Add the trim curve knot list and vertex list.
	     */

    	    PEXCopyWordsToOC (display, thisLength,
		(char *) ptrimCurve->knots.floats);

	    thisLength = ptrimCurve->count *
		((ptrimCurve->rationality == PEXRational) ?
		LENOF (PEXCoord) : LENOF (PEXCoord2D));

    	    PEXCopyWordsToOC (display, thisLength,
		(char *) ptrimCurve->control_points.point);

	    ptrimCurve++;
	}
    }

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXCellArray(Display *display, XID resource_id, PEXOCRequestType req_type,
	PEXCoord *pt1, PEXCoord *pt2, PEXCoord *pt3, unsigned int dx,
	unsigned int dy, PEXTableIndex *icolors) {
    pexCellArray	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCCellArray,
	LENOF (pexCellArray),
	NUMWORDS (dx * dy * sizeof (pexTableIndex)),
        pexCellArray, pReq);

    if (pReq == NULL) return;


    /*
     * Store the cell array header data.
     */

    pReq->point1 = *(pexCoord3D *) pt1;
    pReq->point2 = *(pexCoord3D *) pt2;
    pReq->point3 = *(pexCoord3D *) pt3;
    pReq->dx = dx;
    pReq->dy = dy;


    /*
     * Copy the color data to the oc.
     */

    _PEXCopyPaddedBytesToOC (display, dx * dy * sizeof (pexTableIndex),
	(char *) icolors);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXCellArray2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	PEXCoord2D *pt1, PEXCoord2D *pt2, unsigned int dx, unsigned int dy,
	PEXTableIndex *icolors) {
    pexCellArray2D	*pReq;


    /*
     * Initialize the OC request.
     */

    PEXInitOC (display, resource_id, req_type, PEXOCCellArray2D,
	LENOF (pexCellArray2D), 
	NUMWORDS (dx * dy * sizeof (pexTableIndex)),
	pexCellArray2D,	pReq);

    if (pReq == NULL) return;


    /*
     * Store the cell array header data.
     */

    pReq->point1 = *(pexCoord2D *) pt1;
    pReq->point2 = *(pexCoord2D *) pt2;
    pReq->dx = dx;
    pReq->dy = dy;


    /*
     * Copy the color data to the oc.
     */

    _PEXCopyPaddedBytesToOC (display, dx * dy * sizeof (pexTableIndex),
	(char *) icolors);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXExtendedCellArray(Display *display, XID resource_id,
	PEXOCRequestType req_type, PEXCoord *pt1, PEXCoord *pt2, PEXCoord *pt3,
	unsigned int dx, unsigned int dy, int colorType, PEXArrayOfColor colors) {
    pexExtCellArray 	*pReq;
    int			lenofColorList;


    /*
     * Initialize the OC request.
     */

    lenofColorList = dx * dy * GetColorLength (colorType);

    PEXInitOC (display, resource_id, req_type, PEXOCExtendedCellArray,
	LENOF (pexExtCellArray), lenofColorList, pexExtCellArray, pReq);

    if (pReq == NULL) return;


    /*
     * Store the cell array header data.
     */

    pReq->colorType = colorType;
    pReq->point1 = *(pexCoord3D *) pt1;
    pReq->point2 = *(pexCoord3D *) pt2;
    pReq->point3 = *(pexCoord3D *) pt3;
    pReq->dx = dx;
    pReq->dy = dy;


    /*
     * Copy the color data to the oc.
     */

    PEXCopyWordsToOC (display, lenofColorList, (char *) colors.indexed);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXGDP(Display *display, XID resource_id, PEXOCRequestType req_type,
	long id, unsigned int numPoints, PEXCoord *points,
	unsigned long numBytes, char *data) {
    pexGdp	*pReq;
    int		lenofVertexList;


    /*
     * Initialize the OC request.
     */

    lenofVertexList = numPoints * LENOF (PEXCoord);

    PEXInitOC (display, resource_id, req_type, PEXOCGDP, LENOF (pexGdp), 
	lenofVertexList + NUMWORDS (numBytes), pexGdp, pReq);

    if (pReq == NULL) return;


    /*
     * Store the gdp header data.
     */

    pReq->gdpId = id; 
    pReq->numPoints = numPoints; 
    pReq->numBytes = numBytes;


    /*
     * Copy the vertices and GDP data to the oc.
     */

    PEXCopyWordsToOC (display, lenofVertexList, (char *) points);

    _PEXCopyPaddedBytesToOC (display, numBytes, (char *) data);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}


void
PEXGDP2D(Display *display, XID resource_id, PEXOCRequestType req_type,
	long id, unsigned int numPoints, PEXCoord2D *points,
	unsigned long numBytes, char *data) {
    pexGdp2D	*pReq;
    int		lenofVertexList;


    /*
     * Initialize the OC request.
     */

    lenofVertexList = numPoints * LENOF (PEXCoord2D);

    PEXInitOC (display, resource_id, req_type, PEXOCGDP2D, LENOF (pexGdp2D), 
	lenofVertexList + NUMWORDS (numBytes), pexGdp2D, pReq);

    if (pReq == NULL) return;


    /*
     * Store the gdp header data.
     */

    pReq->gdpId = id; 
    pReq->numPoints = numPoints; 
    pReq->numBytes = numBytes;


    /*
     * Copy the vertices and GDP data to the oc.
     */

    PEXCopyWordsToOC (display, lenofVertexList, (char *) points);

    _PEXCopyPaddedBytesToOC (display, numBytes, (char *) data);

    PEXFinishOC (display);
    PEXSyncHandle (display);
}
