/* $XConsortium: miOCs.c,v 5.4 91/07/22 19:58:56 hersh Exp $ */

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
#include "miLUT.h"
#include "misc.h"
#include "miscstruct.h"
#include "PEXErr.h"
#include "PEXprotost.h"
#include "ddpex2.h"
#include "miRender.h"
#include "miStruct.h"
#include "extnsionst.h"
#include "gcstruct.h"
#include "miLight.h"
#include "pexUtils.h"

/* Level II Output Command Attributes */

ddpex2rtn
miMarkerType(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*   pddc = (miDDContext*)(pRend->pDDContext);
	pexMarkerType* pMT  = (pexMarkerType*)(pOC + 1);

	pddc->Dynamic->pPCAttr->markerType = pMT->markerType;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXMarkerTypeAsf) != PEXBundled)
		pddc->Static.attrs->markerType = pMT->markerType;

	return (Success);
}

ddpex2rtn
miMarkerScale(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	pexMarkerScale* pMS  = (pexMarkerScale*)(pOC + 1);

	pddc->Dynamic->pPCAttr->markerScale = pMS->scale;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXMarkerScaleAsf) != PEXBundled)
		pddc->Static.attrs->markerScale = pMS->scale;

	return (Success);
}

ddpex2rtn
miMarkerBundleIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	      pddc = (miDDContext*)(pRend->pDDContext);
	pexMarkerBundleIndex* pMBI = (pexMarkerBundleIndex*)(pOC + 1);
	ddBitmask	      tables, namesets, attrs;

	if(pddc->Dynamic->pPCAttr->markerIndex != pMBI->index) {
		pddc->Dynamic->pPCAttr->markerIndex = pMBI->index;

		namesets = attrs = 0;
		tables		 = PEXDynMarkerBundle;
		ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);
	}
	return (Success);
}

ddpex2rtn
miTextFontIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		 = (miDDContext*)(pRend->pDDContext);
	pexTextFontIndex* pMBI		 = (pexTextFontIndex*)(pOC + 1);
	pddc->Dynamic->pPCAttr->textFont = pMBI->index;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXTextFontIndexAsf) != PEXBundled)
		pddc->Static.attrs->textFont = pMBI->index;
	return (Success);
}

ddpex2rtn
miTextPrecision(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		      = (miDDContext*)(pRend->pDDContext);
	pexTextPrecision* pMBI		      = (pexTextPrecision*)(pOC + 1);
	pddc->Dynamic->pPCAttr->textPrecision = pMBI->precision;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXTextPrecAsf) != PEXBundled)
		pddc->Static.attrs->textPrecision = pMBI->precision;
	return (Success);
}

ddpex2rtn
miCharExpansion(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		      = (miDDContext*)(pRend->pDDContext);
	pexCharExpansion* pMBI		      = (pexCharExpansion*)(pOC + 1);
	pddc->Dynamic->pPCAttr->charExpansion = pMBI->expansion;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXCharExpansionAsf) != PEXBundled)
		pddc->Static.attrs->charExpansion = pMBI->expansion;
	return (Success);
}

ddpex2rtn
miCharSpacing(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	pddc		    = (miDDContext*)(pRend->pDDContext);
	pexCharSpacing* pMBI		    = (pexCharSpacing*)(pOC + 1);
	pddc->Dynamic->pPCAttr->charSpacing = pMBI->spacing;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXCharSpacingAsf) != PEXBundled)
		pddc->Static.attrs->charSpacing = pMBI->spacing;
	return (Success);
}

ddpex2rtn
miCharHeight(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*   pddc		   = (miDDContext*)(pRend->pDDContext);
	pexCharHeight* pMBI		   = (pexCharHeight*)(pOC + 1);
	pddc->Dynamic->pPCAttr->charHeight = pMBI->height;
	pddc->Static.attrs->charHeight	   = pMBI->height;
	return (Success);
}

ddpex2rtn
miCharUpVector(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	 pddc		 = (miDDContext*)(pRend->pDDContext);
	pexCharUpVector* pMBI		 = (pexCharUpVector*)(pOC + 1);
	pddc->Dynamic->pPCAttr->charUp.x = pMBI->up.x;
	pddc->Dynamic->pPCAttr->charUp.y = pMBI->up.y;
	pddc->Static.attrs->charUp	 = pddc->Dynamic->pPCAttr->charUp;
	return (Success);
}

ddpex2rtn
miTextPath(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext* pddc		 = (miDDContext*)(pRend->pDDContext);
	pexTextPath* pMBI		 = (pexTextPath*)(pOC + 1);
	pddc->Dynamic->pPCAttr->textPath = pMBI->path;
	pddc->Static.attrs->textPath	 = pMBI->path;
	return (Success);
}

ddpex2rtn
miTextAlignment(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc = (miDDContext*)(pRend->pDDContext);
	pexTextAlignment* pMBI = (pexTextAlignment*)(pOC + 1);
	pddc->Dynamic->pPCAttr->textAlignment.vertical =
	    (ddUSHORT)pMBI->alignment.vertical;
	pddc->Dynamic->pPCAttr->textAlignment.horizontal =
	    (ddUSHORT)pMBI->alignment.horizontal;
	pddc->Static.attrs->textAlignment =
	    pddc->Dynamic->pPCAttr->textAlignment;

	return (Success);
}

ddpex2rtn
miAtextHeight(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	pddc		    = (miDDContext*)(pRend->pDDContext);
	pexAtextHeight* pMBI		    = (pexAtextHeight*)(pOC + 1);
	pddc->Dynamic->pPCAttr->atextHeight = pMBI->height;
	pddc->Static.attrs->atextHeight	    = pMBI->height;
	return (Success);
}

ddpex2rtn
miAtextUpVector(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		  = (miDDContext*)(pRend->pDDContext);
	pexAtextUpVector* pMBI		  = (pexAtextUpVector*)(pOC + 1);
	pddc->Dynamic->pPCAttr->atextUp.x = pMBI->up.x;
	pddc->Dynamic->pPCAttr->atextUp.y = pMBI->up.y;
	pddc->Static.attrs->atextUp	  = pddc->Dynamic->pPCAttr->atextUp;
	return (Success);
}

ddpex2rtn
miAtextPath(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*  pddc		  = (miDDContext*)(pRend->pDDContext);
	pexAtextPath* pMBI		  = (pexAtextPath*)(pOC + 1);
	pddc->Dynamic->pPCAttr->atextPath = pMBI->path;
	pddc->Static.attrs->atextPath	  = pMBI->path;
	return (Success);
}

ddpex2rtn
miAtextAlignment(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	   pddc = (miDDContext*)(pRend->pDDContext);
	pexAtextAlignment* pMBI = (pexAtextAlignment*)(pOC + 1);
	pddc->Dynamic->pPCAttr->atextAlignment.vertical =
	    (ddUSHORT)pMBI->alignment.vertical;
	pddc->Dynamic->pPCAttr->atextAlignment.horizontal =
	    (ddUSHORT)pMBI->alignment.horizontal;
	pddc->Static.attrs->atextAlignment =
	    pddc->Dynamic->pPCAttr->atextAlignment;
	return (Success);
}

ddpex2rtn
miAtextStyle(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*   pddc		   = (miDDContext*)(pRend->pDDContext);
	pexAtextStyle* pMT		   = (pexAtextStyle*)(pOC + 1);
	pddc->Dynamic->pPCAttr->atextStyle = pMT->style;
	pddc->Static.attrs->atextStyle	   = pMT->style;
	return (Success);
}

ddpex2rtn
miTextBundleIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	pexTextBundleIndex* pTBI = (pexTextBundleIndex*)(pOC + 1);
	ddBitmask	    tables, namesets, attrs;

	if(pddc->Dynamic->pPCAttr->textIndex != pTBI->index) {
		pddc->Dynamic->pPCAttr->textIndex = pTBI->index;

		namesets = attrs = 0;
		tables		 = PEXDynTextBundle;
		ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);
	}
	return (Success);
}

ddpex2rtn
miLineType(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext* pddc		 = (miDDContext*)(pRend->pDDContext);
	pexLineType* pLT		 = (pexLineType*)(pOC + 1);
	pddc->Dynamic->pPCAttr->lineType = pLT->lineType;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXLineTypeAsf) != PEXBundled) {
		pddc->Static.attrs->lineType = pLT->lineType;
		pddc->Static.misc.flags |= POLYLINEGCFLAG;
	}
	return (Success);
}

ddpex2rtn
miLineWidth(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*  pddc		  = (miDDContext*)(pRend->pDDContext);
	pexLineWidth* pLW		  = (pexLineWidth*)(pOC + 1);
	pddc->Dynamic->pPCAttr->lineWidth = pLW->width;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXLineWidthAsf) != PEXBundled) {
		pddc->Static.attrs->lineWidth = pLW->width;
		pddc->Static.misc.flags |= POLYLINEGCFLAG;
	}
	return (Success);
}

ddpex2rtn
miLineBundleIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	pexLineBundleIndex* pLBI = (pexLineBundleIndex*)(pOC + 1);
	ddBitmask	    tables, namesets, attrs;

	if(pddc->Dynamic->pPCAttr->lineIndex != pLBI->index) {
		pddc->Dynamic->pPCAttr->lineIndex = pLBI->index;

		namesets = attrs = 0;
		tables		 = PEXDynLineBundle;
		ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);
	}
	return (Success);
}

ddpex2rtn
miCurveApproximation(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	       pddc			 = (miDDContext*)(pRend->pDDContext);
	pexCurveApproximation* pCA			 = (pexCurveApproximation*)(pOC + 1);
	pddc->Dynamic->pPCAttr->curveApprox.approxMethod = pCA->approx.approxMethod;
	pddc->Dynamic->pPCAttr->curveApprox.tolerance	 = pCA->approx.tolerance;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXLineWidthAsf) != PEXBundled)
		pddc->Static.attrs->curveApprox = pddc->Dynamic->pPCAttr->curveApprox;

	return (Success);
}

ddpex2rtn
miInteriorStyle(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		 = (miDDContext*)(pRend->pDDContext);
	pexInteriorStyle* pIS		 = (pexInteriorStyle*)(pOC + 1);
	pddc->Dynamic->pPCAttr->intStyle = pIS->interiorStyle;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXInteriorStyleAsf) != PEXBundled) {
		pddc->Static.attrs->intStyle = pIS->interiorStyle;
		pddc->Static.misc.flags |= FILLAREAGCFLAG;
	}
	return (Success);
}

ddpex2rtn
miDepthCueIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc = (miDDContext*)(pRend->pDDContext);
	pexDepthCueIndex* pDCI = (pexDepthCueIndex*)(pOC + 1);
	ddBitmask	  tables, namesets, attrs;

	pddc->Dynamic->pPCAttr->depthCueIndex = pDCI->index;

	/* Mark as invalid cc version of depth cue entry in dd context */
	pddc->Static.misc.flags |= CC_DCUEVERSION;

	namesets = attrs = 0;
	tables		 = PEXDynDepthCueTableContents;
	ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);

	return (Success);
}

ddpex2rtn
miInteriorBundleIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*		pddc = (miDDContext*)(pRend->pDDContext);
	pexInteriorBundleIndex* pIBI = (pexInteriorBundleIndex*)(pOC + 1);
	ddBitmask		tables, namesets, attrs;

	if(pddc->Dynamic->pPCAttr->intIndex != pIBI->index) {
		pddc->Dynamic->pPCAttr->intIndex = pIBI->index;

		namesets = attrs = 0;
		tables		 = PEXDynInteriorBundle;
		ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);
	}
	return (Success);
}

ddpex2rtn
miSurfaceReflAttr(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	pexSurfaceReflAttr* pSRA = (pexSurfaceReflAttr*)(pOC + 1);
	ddColourSpecifier*  pSC =
	    (ddColourSpecifier*)&pSRA->reflectionAttr.specularColour;

	pddc->Dynamic->pPCAttr->reflAttr.ambient =
	    (ddFLOAT)pSRA->reflectionAttr.ambient;
	pddc->Dynamic->pPCAttr->reflAttr.diffuse =
	    (ddFLOAT)pSRA->reflectionAttr.diffuse;
	pddc->Dynamic->pPCAttr->reflAttr.specular =
	    (ddFLOAT)pSRA->reflectionAttr.specular;
	pddc->Dynamic->pPCAttr->reflAttr.specularConc =
	    (ddFLOAT)pSRA->reflectionAttr.specularConc;
	pddc->Dynamic->pPCAttr->reflAttr.transmission =
	    (ddFLOAT)pSRA->reflectionAttr.transmission;

	switch(pddc->Dynamic->pPCAttr->reflAttr.specularColour.colourType =
		   pSC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->reflAttr.specularColour.colour.indexed =
		    pSC->colour.indexed;
		break;
	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->reflAttr.specularColour.colour.rgbFloat =
		    pSC->colour.rgbFloat;
		break;
	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->reflAttr.specularColour.colour.rgb8 =
		    pSC->colour.rgb8;
		break;
	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->reflAttr.specularColour.colour.rgb16 =
		    pSC->colour.rgb16;
		break;
	}

	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXReflectionAttrAsf) != PEXBundled)
		pddc->Static.attrs->reflAttr = pddc->Dynamic->pPCAttr->reflAttr;

	return (Success);
}
ddpex2rtn
miSurfaceReflModel(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	     pddc	  = (miDDContext*)(pRend->pDDContext);
	pexSurfaceReflModel* pSRM	  = (pexSurfaceReflModel*)(pOC + 1);
	pddc->Dynamic->pPCAttr->reflModel = pSRM->reflectionModel;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXReflectionModelAsf) != PEXBundled)
		pddc->Static.attrs->reflModel = pSRM->reflectionModel;
	return (Success);
}

ddpex2rtn
miSurfaceInterp(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	  pddc		   = (miDDContext*)(pRend->pDDContext);
	pexSurfaceInterp* pSI		   = (pexSurfaceInterp*)(pOC + 1);
	pddc->Dynamic->pPCAttr->surfInterp = pSI->surfaceInterp;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceInterpAsf) != PEXBundled)
		pddc->Static.attrs->surfInterp = pSI->surfaceInterp;
	return (Success);
}

ddpex2rtn
miSurfaceApproximation(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*		 pddc			= (miDDContext*)(pRend->pDDContext);
	pexSurfaceApproximation* pSA			= (pexSurfaceApproximation*)(pOC + 1);
	pddc->Dynamic->pPCAttr->surfApprox.approxMethod = pSA->approx.approxMethod;
	pddc->Dynamic->pPCAttr->surfApprox.uTolerance	= pSA->approx.uTolerance;
	pddc->Dynamic->pPCAttr->surfApprox.vTolerance	= pSA->approx.vTolerance;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceApproxAsf) != PEXBundled)
		pddc->Static.attrs->surfApprox = pddc->Dynamic->pPCAttr->surfApprox;
	return (Success);
}

ddpex2rtn
miCullingMode(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	pddc		 = (miDDContext*)(pRend->pDDContext);
	pexCullingMode* pCM		 = (pexCullingMode*)(pOC + 1);
	pddc->Dynamic->pPCAttr->cullMode = pCM->cullMode;
	return (Success);
}

ddpex2rtn
miSurfaceEdgeFlag(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc      = (miDDContext*)(pRend->pDDContext);
	pexSurfaceEdgeFlag* pSEF      = (pexSurfaceEdgeFlag*)(pOC + 1);
	pddc->Dynamic->pPCAttr->edges = pSEF->onoff;
	/*set the dd context edge visibility flag if not a bundled attribute*/
	if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceEdgesAsf) != PEXBundled) {
		pddc->Static.attrs->edges = pSEF->onoff;
		pddc->Static.misc.flags |= EDGEGCFLAG;
	}
	return (Success);
}
ddpex2rtn
miSurfaceEdgeType(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc	 = (miDDContext*)(pRend->pDDContext);
	pexSurfaceEdgeType* pSET	 = (pexSurfaceEdgeType*)(pOC + 1);
	pddc->Dynamic->pPCAttr->edgeType = pSET->edgeType;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceEdgeTypeAsf) != PEXBundled) {
		pddc->Static.attrs->edgeType = pSET->edgeType;
		pddc->Static.misc.flags |= EDGEGCFLAG;
	}
	return (Success);
}

ddpex2rtn
miSurfaceEdgeWidth(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	     pddc	  = (miDDContext*)(pRend->pDDContext);
	pexSurfaceEdgeWidth* pSEW	  = (pexSurfaceEdgeWidth*)(pOC + 1);
	pddc->Dynamic->pPCAttr->edgeWidth = pSEW->width;
	/* Update DDC rendering attributes if not bundled */
	if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceEdgeWidthAsf) != PEXBundled) {
		pddc->Static.attrs->edgeWidth = pSEW->width;
		pddc->Static.misc.flags |= EDGEGCFLAG;
	}
	return (Success);
}
ddpex2rtn
miEdgeBundleIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	pexEdgeBundleIndex* pEBI = (pexEdgeBundleIndex*)(pOC + 1);
	ddBitmask	    tables, namesets, attrs;

	if(pddc->Dynamic->pPCAttr->edgeIndex != pEBI->index) {
		pddc->Dynamic->pPCAttr->edgeIndex = pEBI->index;

		namesets = attrs = 0;
		tables		 = PEXDynEdgeBundle;
		ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);
	}
	return (Success);
}

ddpex2rtn
miSetAsfValues(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	 pddc = (miDDContext*)(pRend->pDDContext);
	pexSetAsfValues* pSAV = (pexSetAsfValues*)(pOC + 1);
	ddBitmask	 tables, namesets, attrs;

	if(pSAV->source == PEXBundled) { /* Note that PEXBundled == 0 */
		pddc->Dynamic->pPCAttr->asfs &= ~(pSAV->attribute);

	} else {
		pddc->Dynamic->pPCAttr->asfs |= pSAV->attribute;
	}

	/* changing the table behaves the same as changing
	 * the asf, so use that for ValidateDDContext
	 */
	tables = namesets = attrs = 0;
	if(pSAV->attribute & (PEXMarkerTypeAsf |
			      PEXMarkerScaleAsf |
			      PEXMarkerColourAsf))
		tables |= PEXDynMarkerBundle;
	if(pSAV->attribute & (PEXTextFontIndexAsf |
			      PEXTextPrecAsf |
			      PEXCharExpansionAsf |
			      PEXCharSpacingAsf |
			      PEXTextColourAsf))
		tables |= PEXDynTextBundle;
	if(pSAV->attribute & (PEXLineTypeAsf |
			      PEXLineWidthAsf |
			      PEXLineColourAsf |
			      PEXCurveApproxAsf |
			      PEXPolylineInterpAsf))
		tables |= PEXDynLineBundle;
	if(pSAV->attribute & (PEXInteriorStyleAsf |
			      PEXInteriorStyleIndexAsf |
			      PEXSurfaceColourAsf |
			      PEXSurfaceInterpAsf |
			      PEXReflectionModelAsf |
			      PEXReflectionAttrAsf |
			      PEXBfInteriorStyleAsf |
			      PEXBfInteriorStyleIndexAsf |
			      PEXBfSurfaceColourAsf |
			      PEXBfSurfaceInterpAsf |
			      PEXBfReflectionModelAsf |
			      PEXBfReflectionAttrAsf |
			      PEXSurfaceApproxAsf))
		tables |= PEXDynInteriorBundle;
	if(pSAV->attribute & (PEXSurfaceEdgeTypeAsf |
			      PEXSurfaceEdgeWidthAsf |
			      PEXSurfaceEdgeColourAsf |
			      PEXSurfaceEdgesAsf))
		tables |= PEXDynEdgeBundle;

	/* Re-initialize the dd context rendering attributes */
	ValidateDDContextAttrs(pRend, pddc, tables, namesets, attrs);

	return (Success);
}

ddpex2rtn
miLocalTransform(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	   pddc = (miDDContext*)(pRend->pDDContext);
	pexLocalTransform* pLT	= (pexLocalTransform*)(pOC + 1);

	switch(pLT->compType) {
	case PEXPreConcatenate:
		miMatMult(pddc->Dynamic->pPCAttr->localMat,
			  pLT->matrix, pddc->Dynamic->pPCAttr->localMat);
		break;
	case PEXPostConcatenate:
		miMatMult(pddc->Dynamic->pPCAttr->localMat,
			  pddc->Dynamic->pPCAttr->localMat, pLT->matrix);
		break;
	case PEXReplace:
		bcopy((char*)(pLT->matrix),
		      (char*)(pddc->Dynamic->pPCAttr->localMat),
		      16 * sizeof(ddFLOAT));
		break;
	}

	/* Update composite transforms */
	/* First, composite [CMM] */
	miMatMult(pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->pPCAttr->localMat,
		  pddc->Dynamic->pPCAttr->globalMat);

	/* Next, composite [VCM] next */
	miMatMult(pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->wc_to_cc_xform);

	/* Lastly, Compute the composite mc -> dc transform */
	miMatMult(pddc->Dynamic->mc_to_dc_xform,
		  pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->cc_to_dc_xform);

	/* Mark as invalid appropriate inverse transforms in dd context */
	pddc->Static.misc.flags |= (INVTRMCTOWCXFRMFLAG | INVTRWCTOCCXFRMFLAG);

	return (Success);
}

ddpex2rtn
miLocalTransform2D(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	     pddc = (miDDContext*)(pRend->pDDContext);
	pexLocalTransform2D* pLT  = (pexLocalTransform2D*)(pOC + 1);
	ddFLOAT *	     s, *d;
	ddFLOAT		     temp[4][4];

	/*
	 * 2D -> 3D transform as follows:
	 *
	 *    a d g	 a d 0 g
	 *    b e h	 b e 0 h
	 *    c f i	 0 0 1 0
	 *		 c f 0 i
	 *
	 */
	s = (ddFLOAT*)pLT->matrix3X3;
	d = (ddFLOAT*)temp;

	*d++ = *s++; /* [0][0] */
	*d++ = *s++; /* [0][1] */
	*d++ = 0.0;  /* [0][2] */
	*d++ = *s++; /* [0][3] */
	*d++ = *s++; /* [1][0] */
	*d++ = *s++; /* [1][1] */
	*d++ = 0.0;  /* [1][2] */
	*d++ = *s++; /* [1][3] */
	*d++ = 0.0;  /* [2][0] */
	*d++ = 0.0;  /* [2][1] */
	*d++ = 1.0;  /* [2][2] */
	*d++ = 0.0;  /* [2][3] */
	*d++ = *s++; /* [3][0] */
	*d++ = *s++; /* [3][0] */
	*d++ = 0.0;  /* [3][0] */
	*d++ = *s++; /* [3][0] */

	switch(pLT->compType) {
	case PEXPreConcatenate:
		miMatMult(pddc->Dynamic->pPCAttr->localMat,
			  temp, pddc->Dynamic->pPCAttr->localMat);
		break;
	case PEXPostConcatenate:
		miMatMult(pddc->Dynamic->pPCAttr->localMat,
			  pddc->Dynamic->pPCAttr->localMat, temp);
		break;
	case PEXReplace:
		bcopy((char*)temp, (char*)(pddc->Dynamic->pPCAttr->localMat),
		      16 * sizeof(ddFLOAT));
		break;
	}

	/* Update composite transforms */
	/* First, composite [CMM] */
	miMatMult(pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->pPCAttr->localMat,
		  pddc->Dynamic->pPCAttr->globalMat);

	/* Next, composite [VCM] next */
	miMatMult(pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->wc_to_cc_xform);

	/* Lastly, Compute the composite mc -> dc transform */
	miMatMult(pddc->Dynamic->mc_to_dc_xform,
		  pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->cc_to_dc_xform);

	/* Mark as invalid appropriate inverse transforms in dd context */
	pddc->Static.misc.flags |= (INVTRMCTOWCXFRMFLAG | INVTRWCTOCCXFRMFLAG);

	return (Success);
}

ddpex2rtn
miGlobalTransform(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	pexGlobalTransform* pGT	 = (pexGlobalTransform*)(pOC + 1);

	bcopy((char*)(pGT->matrix), (char*)(pddc->Dynamic->pPCAttr->globalMat),
	      16 * sizeof(ddFLOAT));

	/* Update composite transforms */
	/* First, composite [CMM] */
	miMatMult(pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->pPCAttr->localMat,
		  pddc->Dynamic->pPCAttr->globalMat);

	/* Next, composite [VCM] next */
	miMatMult(pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->wc_to_cc_xform);

	/* Lastly, Compute the composite mc -> dc transform */
	miMatMult(pddc->Dynamic->mc_to_dc_xform,
		  pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->cc_to_dc_xform);

	/* Mark as invalid appropriate inverse transforms in dd context */
	pddc->Static.misc.flags |= (INVTRMCTOWCXFRMFLAG | INVTRWCTOCCXFRMFLAG);

	return (Success);
}

ddpex2rtn
miGlobalTransform2D(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	      pddc = (miDDContext*)(pRend->pDDContext);
	pexGlobalTransform2D* pGT  = (pexGlobalTransform2D*)(pOC + 1);
	ddFLOAT *	      s, *d;

	/*
	 * 2D -> 3D transform as follows:
	 *
	 *    a d g	 a d 0 g
	 *    b e h	 b e 0 h
	 *    c f i	 0 0 1 0
	 *		 c f 0 i
	 *
	 */
	s = (ddFLOAT*)pGT->matrix3X3;
	d = (ddFLOAT*)pddc->Dynamic->pPCAttr->globalMat;

	*d++ = *s++; /* [0][0] */
	*d++ = *s++; /* [0][1] */
	*d++ = 0.0;  /* [0][2] */
	*d++ = *s++; /* [0][3] */
	*d++ = *s++; /* [1][0] */
	*d++ = *s++; /* [1][1] */
	*d++ = 0.0;  /* [1][2] */
	*d++ = *s++; /* [1][3] */
	*d++ = 0.0;  /* [2][0] */
	*d++ = 0.0;  /* [2][1] */
	*d++ = 1.0;  /* [2][2] */
	*d++ = 0.0;  /* [2][3] */
	*d++ = *s++; /* [3][0] */
	*d++ = *s++; /* [3][0] */
	*d++ = 0.0;  /* [3][0] */
	*d++ = *s++; /* [3][0] */

	/* Update composite transforms */
	/* First, composite [CMM] */
	miMatMult(pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->pPCAttr->localMat,
		  pddc->Dynamic->pPCAttr->globalMat);

	/* Next, composite [VCM] next */
	miMatMult(pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->mc_to_wc_xform,
		  pddc->Dynamic->wc_to_cc_xform);

	/* Lastly, Compute the composite mc -> dc transform */
	miMatMult(pddc->Dynamic->mc_to_dc_xform,
		  pddc->Dynamic->mc_to_cc_xform,
		  pddc->Dynamic->cc_to_dc_xform);

	/* Mark as invalid appropriate inverse transforms in dd context */
	pddc->Static.misc.flags |= (INVTRMCTOWCXFRMFLAG | INVTRWCTOCCXFRMFLAG);

	return (Success);
}

ddpex2rtn
miModelClip(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*  pddc		  = (miDDContext*)(pRend->pDDContext);
	pexModelClip* pMC		  = (pexModelClip*)(pOC + 1);
	pddc->Dynamic->pPCAttr->modelClip = pMC->onoff;

	return (Success);
}

ddpex2rtn
miViewIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*  pddc = (miDDContext*)(pRend->pDDContext);
	pexViewIndex* pVI  = (pexViewIndex*)(pOC + 1);

	/* first, make sure this is a new index */
	if(pddc->Dynamic->pPCAttr->viewIndex == pVI->index) return (Success);

	/* Copy new index into ddContext */
	pddc->Dynamic->pPCAttr->viewIndex = pVI->index;

	/* Now, update internal transform cache to reflect new index */
	miBldCC_xform(pRend, pddc);

	return (Success);
}

ddpex2rtn
miPickId(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext* pddc = (miDDContext*)(pRend->pDDContext);
	pexPickId*   pPI  = (pexPickId*)(pOC + 1);

	pddc->Dynamic->pPCAttr->pickId = pPI->pickId;
	return (Success);
}

ddpex2rtn
miColourApproxIndex(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	      pddc		  = (miDDContext*)(pRend->pDDContext);
	pexColourApproxIndex* pCAI		  = (pexColourApproxIndex*)(pOC + 1);
	pddc->Dynamic->pPCAttr->colourApproxIndex = pCAI->index;
	return (Success);
}

ddpex2rtn
miRenderingColourModel(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*		 pddc	       = (miDDContext*)(pRend->pDDContext);
	pexRenderingColourModel* pRCM	       = (pexRenderingColourModel*)(pOC + 1);
	pddc->Dynamic->pPCAttr->rdrColourModel = pRCM->model;
	return (Success);
}

ddpex2rtn
miParaSurfCharacteristics(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	       pddc = (miDDContext*)(pRend->pDDContext);
	miPSurfaceCharsStruct* pPSC = (miPSurfaceCharsStruct*)(pOC + 1);
	switch(pddc->Dynamic->pPCAttr->psc.type = pPSC->type) {
	case PEXPSCNone:
	case PEXPSCImpDep:
		break;
	case PEXPSCIsoCurves:
		pddc->Dynamic->pPCAttr->psc.data.isoCurves = *pPSC->data.pIsoCurves;
		break;
	case PEXPSCMcLevelCurves:
		/* Note that level curves are not implemented */
		pddc->Dynamic->pPCAttr->psc.data.mcLevelCurves =
		    *pPSC->data.pMcLevelCurves;
		break;
	case PEXPSCWcLevelCurves:
		/* Note that level curves are not implemented */
		pddc->Dynamic->pPCAttr->psc.data.wcLevelCurves =
		    *pPSC->data.pWcLevelCurves;
		break;
	default:
		break;
	}
	return (Success);
}

ddpex2rtn
miAddToNameSet(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	 pddc	    = (miDDContext*)(pRend->pDDContext);
	pexAddToNameSet* pANS	    = (pexAddToNameSet*)(pOC + 1);
	ddULONG*	 pName	    = (ddULONG*)(pANS + 1);
	int		 num	    = (pANS->head.length) - 1;
	ddUSHORT	 save_flags = pddc->Dynamic->filter_flags;
	ddBitmask	 namesets;
	extern void	 ValidateFilters(ddRendererPtr pRend, miDDContext * pddc, ddBitmask namesets);

	for(; num > 0; num--, pName++)
		/* ignore values that are out of range */
		if(MINS_VALID_NAME(*pName)) {
			if(pANS->head.elementType == PEXOCAddToNameSet) {
				MINS_ADD_TO_NAMESET(*pName, pddc->Dynamic->currentNames);
			} else {
				MINS_REMOVE_FROM_NAMESET(*pName, pddc->Dynamic->currentNames);
			}
		}

	/* changing current namesset, so update all filters */
	namesets = PEXDynHighlightNameset |
		   PEXDynInvisibilityNameset |
		   PEXDynHighlightNamesetContents |
		   PEXDynInvisibilityNamesetContents;

	ValidateFilters(pRend, pddc, namesets);

	return (Success);
}

ddpex2rtn
miExecuteStructure(ddRendererPtr pRend, miGenericStr* pOC) {
	extern void execute_structure_OC(ddRendererPtr pRend, pexExecuteStructure * pOC);

	execute_structure_OC(pRend, (pexExecuteStructure*)(pOC + 1));
	return (Success);
}

ddpex2rtn
miNoop(ddRendererPtr pRend, miGenericStr* pOC) {
	return (Success);
}

ddpex2rtn
miUndefined(ddRendererPtr pRend, miGenericStr* pOC) {
#ifdef PR_INFO
	ErrorF("Attribute is not implemented\n");
#endif
	return (PEXNYI);
}

ddpex2rtn
miLightStateOC(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	    pddc = (miDDContext*)(pRend->pDDContext);
	miLightStateStruct* pLS	 = (miLightStateStruct*)(pOC + 1);
	ddUSHORT*	    ptr;
	int		    i;

	/*
	 * Merge in a new set of light source indices
	 */
	if(pLS->enableList->numObj > 0)
		puMergeLists(pddc->Dynamic->pPCAttr->lightState, pLS->enableList,
			     pddc->Dynamic->pPCAttr->lightState);

	if(pLS->disableList->numObj > 0)
		for(i = pLS->disableList->numObj,
		ptr   = (ddUSHORT*)pLS->disableList->pList;
		    i > 0;
		    --i, ptr++)
			puRemoveFromList((ddPointer)ptr, pddc->Dynamic->pPCAttr->lightState);

	return (Success);
}

ddpex2rtn
miSetMCVolume(ddRendererPtr pRend, miGenericStr* pOC) {
	miDDContext*	   pddc	  = (miDDContext*)(pRend->pDDContext);
	miMCVolume_Struct* OC_MCV = (miMCVolume_Struct*)(pOC + 1);
	listofObj*	   pc_MCV;
	ddHalfSpace *	   OC_HS, tmp_HS;
	int		   i, count;
	ddFLOAT		   length;

	static ddFLOAT vect_xform[4][4];

	pc_MCV = pddc->Dynamic->pPCAttr->modelClipVolume;
	if(!(OC_MCV->operator== PEXModelClipIntersection)) pc_MCV->numObj = 0;
	/* invalidate flag */
	pddc->Static.misc.flags |= MCVOLUMEFLAG;

	/* overwrite list */
	OC_HS = (ddHalfSpace*)(OC_MCV->halfspaces->pList);
	count = OC_MCV->halfspaces->numObj;
	for(i = 0; i < count; i++) {

		/* transform ref point and vector to world coords */
		/* transform ref point */

		miTransformPoint(&OC_HS->orig_point, pddc->Dynamic->mc_to_wc_xform,
				 &tmp_HS.point);

		/* transform ref vector
		 * Vectors are transformed using the inverse transpose
		 */

		miMatCopy(pddc->Dynamic->mc_to_wc_xform,
			  vect_xform);

		miMatInverse(vect_xform);

		miMatTranspose(vect_xform);

		miTransformVector(&OC_HS->orig_vector, vect_xform,
				  &tmp_HS.vector);

		puAddToList((ddPointer)&tmp_HS, 1, pc_MCV);
		OC_HS++;
	}

	return (Success);
}

ddpex2rtn
miRestoreMCV(ddRendererPtr pRend, miGenericStr* pOC) {

	miDDContext*	    thispddc = (miDDContext*)(pRend->pDDContext);
	miDynamicDDContext* parentpddc =
	    (miDynamicDDContext*)(thispddc->Dynamic->next);

	if(!(thispddc->Dynamic->next)) /* First structure */
		thispddc->Dynamic->pPCAttr->modelClipVolume->numObj = 0;
	else {
		/* invalidate flag */
		thispddc->Static.misc.flags |= MCVOLUMEFLAG;
		if(puCopyList(parentpddc->pPCAttr->modelClipVolume,
			      thispddc->Dynamic->pPCAttr->modelClipVolume))

			return (BadAlloc);
	}

	return (Success);
}

ddpex2rtn
miMarkerColourOC(ddRendererPtr pRend, miGenericStr* pOC) {
	ddpex3rtn miConvertColor(ddRendererPtr pRend, ddColourSpecifier * cinput, ddSHORT rdrColourModel, ddColourSpecifier * coutput);

	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	miColourStruct* pMC  = (miColourStruct*)(pOC + 1);

	switch(pddc->Dynamic->pPCAttr->markerColour.colourType = pMC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->markerColour.colour.indexed =
		    *pMC->colour.pIndex;
		break;

	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->markerColour.colour.rgbFloat =
		    *pMC->colour.pRgbFloat;
		break;

	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->markerColour.colour.rgb8 =
		    *pMC->colour.pRgb8;
		break;

	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->markerColour.colour.rgb16 =
		    *pMC->colour.pRgb16;
		break;
	}

	if(!(MI_DDC_IS_HIGHLIGHT(pddc))) {
		if((pddc->Dynamic->pPCAttr->asfs & PEXMarkerColourAsf) != PEXBundled) {
			miConvertColor(pRend,
				       &pddc->Dynamic->pPCAttr->markerColour,
				       pddc->Dynamic->pPCAttr->rdrColourModel,
				       &pddc->Static.attrs->markerColour);
			pddc->Static.misc.flags |= MARKERGCFLAG;
		}
	}
	return (Success);
}

ddpex2rtn
miTextColourOC(ddRendererPtr pRend, miGenericStr* pOC) {
	ddpex3rtn	miConvertColor(ddRendererPtr pRend, ddColourSpecifier * cinput, ddSHORT rdrColourModel, ddColourSpecifier * coutput);
	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	miColourStruct* pTC  = (miColourStruct*)(pOC + 1);

	switch(pddc->Dynamic->pPCAttr->textColour.colourType = pTC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->textColour.colour.indexed =
		    *pTC->colour.pIndex;
		break;

	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->textColour.colour.rgbFloat =
		    *pTC->colour.pRgbFloat;
		break;

	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->textColour.colour.rgb8 =
		    *pTC->colour.pRgb8;
		break;
	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->textColour.colour.rgb16 =
		    *pTC->colour.pRgb16;
		break;
	}

	if(!(MI_DDC_IS_HIGHLIGHT(pddc))) {
		if((pddc->Dynamic->pPCAttr->asfs & PEXTextColourAsf) != PEXBundled) {
			miConvertColor(pRend,
				       &pddc->Dynamic->pPCAttr->textColour,
				       pddc->Dynamic->pPCAttr->rdrColourModel,
				       &pddc->Static.attrs->textColour);
			pddc->Static.misc.flags |= TEXTGCFLAG;
		}
	}
	return (Success);
}

ddpex2rtn
miLineColourOC(ddRendererPtr pRend, miGenericStr* pOC) {
	ddpex3rtn	miConvertColor(ddRendererPtr pRend, ddColourSpecifier * cinput, ddSHORT rdrColourModel, ddColourSpecifier * coutput);
	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	miColourStruct* pLC  = (miColourStruct*)(pOC + 1);

	switch(pddc->Dynamic->pPCAttr->lineColour.colourType = pLC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->lineColour.colour.indexed =
		    *pLC->colour.pIndex;
		break;

	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->lineColour.colour.rgbFloat =
		    *pLC->colour.pRgbFloat;
		break;

	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->lineColour.colour.rgb8 = *pLC->colour.pRgb8;
		break;

	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->lineColour.colour.rgb16 =
		    *pLC->colour.pRgb16;
		break;
	}

	if(!(MI_DDC_IS_HIGHLIGHT(pddc))) {
		if((pddc->Dynamic->pPCAttr->asfs & PEXLineColourAsf) != PEXBundled) {
			miConvertColor(pRend,
				       &pddc->Dynamic->pPCAttr->lineColour,
				       pddc->Dynamic->pPCAttr->rdrColourModel,
				       &pddc->Static.attrs->lineColour);
			pddc->Static.misc.flags |= POLYLINEGCFLAG;
		}
	}
	return (Success);
}

ddpex2rtn
miSurfaceColourOC(ddRendererPtr pRend, miGenericStr* pOC) {
	ddpex3rtn	miConvertColor(ddRendererPtr pRend, ddColourSpecifier * cinput, ddSHORT rdrColourModel, ddColourSpecifier * coutput);
	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	miColourStruct* pSC  = (miColourStruct*)(pOC + 1);

	switch(pddc->Dynamic->pPCAttr->surfaceColour.colourType = pSC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->surfaceColour.colour.indexed =
		    *pSC->colour.pIndex;
		break;

	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->surfaceColour.colour.rgbFloat =
		    *pSC->colour.pRgbFloat;
		break;
	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->surfaceColour.colour.rgb8 =
		    *pSC->colour.pRgb8;
		break;

	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->surfaceColour.colour.rgb16 =
		    *pSC->colour.pRgb16;
		break;
	}

	if(!(MI_DDC_IS_HIGHLIGHT(pddc))) {
		if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceColourAsf) != PEXBundled) {
			miConvertColor(pRend,
				       &pddc->Dynamic->pPCAttr->surfaceColour,
				       pddc->Dynamic->pPCAttr->rdrColourModel,
				       &pddc->Static.attrs->surfaceColour);
			pddc->Static.misc.flags |= FILLAREAGCFLAG;
		}
	}
	return (Success);
}

ddpex2rtn
miEdgeColourOC(ddRendererPtr pRend, miGenericStr* pOC) {
	ddpex3rtn	miConvertColor(ddRendererPtr pRend, ddColourSpecifier * cinput, ddSHORT rdrColourModel, ddColourSpecifier * coutput);
	miDDContext*	pddc = (miDDContext*)(pRend->pDDContext);
	miColourStruct* pSEC = (miColourStruct*)(pOC + 1);

	switch(pddc->Dynamic->pPCAttr->edgeColour.colourType = pSEC->colourType) {
	case PEXIndexedColour:
		pddc->Dynamic->pPCAttr->edgeColour.colour.indexed =
		    *pSEC->colour.pIndex;
		break;

	case PEXRgbFloatColour:
	case PEXCieFloatColour:
	case PEXHsvFloatColour:
	case PEXHlsFloatColour:
		pddc->Dynamic->pPCAttr->edgeColour.colour.rgbFloat =
		    *pSEC->colour.pRgbFloat;
		break;

	case PEXRgb8Colour:
		pddc->Dynamic->pPCAttr->edgeColour.colour.rgb8 = *pSEC->colour.pRgb8;
		break;
	case PEXRgb16Colour:
		pddc->Dynamic->pPCAttr->edgeColour.colour.rgb16 =
		    *pSEC->colour.pRgb16;
		break;
	}

	if(!(MI_DDC_IS_HIGHLIGHT(pddc))) {
		if((pddc->Dynamic->pPCAttr->asfs & PEXSurfaceEdgeColourAsf) != PEXBundled) {
			miConvertColor(pRend,
				       &pddc->Dynamic->pPCAttr->edgeColour,
				       pddc->Dynamic->pPCAttr->rdrColourModel,
				       &pddc->Static.attrs->edgeColour);
			pddc->Static.misc.flags |= EDGEGCFLAG;
		}
	}
	return (Success);
}
