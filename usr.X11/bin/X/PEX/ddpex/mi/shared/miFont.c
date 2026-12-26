/* $XConsortium: miFont.c,v 5.4 92/12/30 13:40:40 mor Exp $ */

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

#include <X11/Xos.h>
#include "miFont.h"
#include "miLUT.h"
#include "miWks.h"
#include "PEX.h"
#include "PEXErr.h"
#include "pexExtract.h"
#include "pexUtils.h"

extern void	 CopyISOLatin1Lowered(unsigned char* dest, unsigned char* source, int length);
extern ErrorCode LoadPEXFontFile(unsigned length, char* fontname, diFontHandle pFont);
extern int	 pex_get_matching_names(ddUSHORT patLen, ddUCHAR* pPattern, ddUSHORT maxNames, ddULONG* numNames, char*** names);

extern diFontHandle defaultPEXFont;

/*  Level 4/3 Shared Resources  */
/*  PEX Font Procedures  */

int get_lowered_truncated_entry(char* before, char* after) {
	char* suffix_ptr;

	suffix_ptr = before + strlen(before) - strlen(".phont");
	if(strncmp(suffix_ptr, ".phont", strlen(".phont")) != 0)
		return 0;

	CopyISOLatin1Lowered((unsigned char*)after, (unsigned char*)before, strlen(before) - strlen(".phont"));

	return 1;
}

ddpex43rtn
OpenPEXFont(ddULONG strLen, ddUCHAR* pName, diFontHandle pFont) {
	miFontHeader*	 font;
	int		 i;
	Ch_stroke_data** ch_data;
	ddpex43rtn	 err = Success;

	font = (miFontHeader*)Xalloc((unsigned long)(sizeof(miFontHeader)));
	if(font == NULL) return (BadAlloc);
	pFont->deviceData	 = (ddPointer)font;
	font->lutRefCount	 = 0;
	font->freeFlag		 = MI_FALSE;
	font->properties	 = 0;
	font->font_info.numProps = 0;
	font->ch_data		 = 0;
	font->num_ch		 = 0;
	font->top		 = 0.0;
	font->bottom		 = 0.0;
	font->max_width		 = 0.0;

	err = LoadPEXFontFile(strLen, (char*)pName, pFont);
	if(err != Success) {
		Xfree((pointer)font);
		return (err);
	}

	/*
	 * Now, make a pass from the first glyph to the last glyph, seeing if
	 * all are defined.
	 */
	font->font_info.allExist = 1;
	ch_data			 = font->ch_data + font->font_info.firstGlyph;
	for(i = font->font_info.firstGlyph;
	    i < font->num_ch && font->font_info.allExist;
	    i++, ch_data++)
		if(*ch_data == NULL || (*ch_data)->strokes.numLists <= 0) {
			font->font_info.allExist = 0;
			break;
		}

	/*	For now, let the default glyph be an asterisk */
	font->font_info.defaultGlyph = (CARD16)'*';

	/* It's a stroke font */
	font->font_info.strokeFont = 1;

	return (Success);

} /* OpenPEXFont */

static void
really_free_font(diFontHandle pFont) {
	miFontHeader*	 font = (miFontHeader*)pFont->deviceData;
	Ch_stroke_data **ch_data, *firstChar = 0;
	int		 j;

	if(font->properties)
		Xfree((pointer)font->properties);

	if(font->ch_data) {
		for(j = 0, ch_data = font->ch_data; j < font->num_ch; j++, ch_data++) {
			if(*ch_data != NULL) {
				MI_FREELISTHEADER(&((*ch_data)->strokes));
				if(!firstChar) firstChar = *ch_data;
			}
		}

		Xfree((pointer)(firstChar));
		Xfree((pointer)(font->ch_data));
	}

	Xfree((pointer)font);
	Xfree((pointer)pFont);
}

ddpex43rtn
FreePEXFont(diFontHandle pFont, ddResourceId Fid) {
	miFontHeader* font = (miFontHeader*)pFont->deviceData;

	if(pFont == defaultPEXFont) return (Success);

	font->freeFlag = MI_TRUE;
	pFont->id      = PEXAlreadyFreed;

	if(font->lutRefCount == 0)
		really_free_font(pFont);

	return (Success);
}

ddpex43rtn
QueryPEXFont(diFontHandle pFont, ddBufferPtr pBuffer) {
	miFontHeader* font = (miFontHeader*)pFont->deviceData;
	ddPointer     pbuf;
	ddULONG	      data_size;

	data_size = sizeof(pexFontInfo) +
		    font->font_info.numProps * sizeof(pexFontProp);

	PU_CHECK_BUFFER_SIZE(pBuffer, data_size);
	pbuf = pBuffer->pBuf;

	/* copy actual font info into buffer */
	bcopy((char*)&(font->font_info), (char*)pbuf, sizeof(pexFontInfo));
	pbuf += sizeof(pexFontInfo);

	/* copy property info into buffer */
	if(font->font_info.numProps > 0)
		PACK_LISTOF_STRUCT(font->font_info.numProps, pexFontProp,
				   font->properties, pbuf);

	pBuffer->dataSize = data_size;

	return (Success);

} /* QueryPEXFont */

ddpex43rtn
ListPEXFonts(ddUSHORT patLen, ddUCHAR* pPattern, ddUSHORT maxNames,
	     ddULONG* pNumNames, ddBufferPtr pBuffer) {

	ddPointer pbuf;
	ddULONG	  total_space, n;
	char**	  names; /* a list of strings */
	CARD16*	  valCARD16;
	int	  i;

	if(!pex_get_matching_names(patLen, pPattern, maxNames, &n, &names))
		return (BadAlloc);

	/* figure out how much space is needed by these strings */
	total_space = 0;
	for(i = 0; i < n; i++) {
		total_space += 2 + strlen(names[i]) + PADDING(2 + strlen(names[i]));
	}

	PU_CHECK_BUFFER_SIZE(pBuffer, total_space);

	pbuf = pBuffer->pBuf;
	for(i = 0; i < n; i++) {
		valCARD16  = (CARD16*)pbuf;
		*valCARD16 = strlen(names[i]);
		pbuf += sizeof(CARD16);
		bcopy(names[i], (char*)pbuf, (int)(strlen(names[i])));
		pbuf += strlen(names[i]) + PADDING(2 + strlen(names[i]));
		Xfree((pointer)names[i]);
	}
	Xfree((pointer)names);

	*pNumNames	  = n;
	pBuffer->dataSize = total_space;
	return (Success);
}

/*++
 |
 |  Function Name:	ListPEXFontsPlus
 |
 |  Function Description:
 |	 Handles the PEXListFontsWithInfo request.
 |
 --*/

/* we don't ever expect to have more than this number of properties per font
   but let's not create any bugs we don't have to, so this is just a
   guestimate, not an enforced maximum
*/
#define EST_MAX_FONT_PROPS 10

ddpex43rtn
ListPEXFontsPlus(ddUSHORT patLen, ddUCHAR* pPattern, ddUSHORT maxNames,
		 ddULONG* pNumNames, ddBufferPtr pBuffer) {

	ddPointer	 pBuf;
	ddULONG		 guess_size = 0, n;
	char**		 names; /* a list of strings */
	int		 i, j, len;
	ddpex43rtn	 err = Success;
	ddFontResource	 ddFont;
	miFontHeader	 fontData;
	Ch_stroke_data** ch_data;

	/* lookup names */
	if(!pex_get_matching_names(patLen, pPattern, maxNames, &n, &names))
		return (BadAlloc);

	/* guess at a large number of bytes for the reply, and make sure
	   we have this many (can always realloc later) */
	for(i = 0; i < n; i++)
		guess_size += (strlen(names[i]) + 4);
	guess_size += (sizeof(CARD32) + (n * sizeof(pexFontInfo)));
	guess_size += (n * EST_MAX_FONT_PROPS * sizeof(pexFontProp));
	if(PU_BUF_TOO_SMALL(pBuffer, guess_size))
		if(puBuffRealloc(pBuffer, guess_size) != Success) goto free_names;

	/* write names into reply buffer */
	pBuf		  = pBuffer->pBuf;
	pBuffer->dataSize = 0;
	for(i = 0; i < n; i++) {
		len = strlen(names[i]);
		PACK_CARD16(len, pBuf);
		PACK_LISTOF_STRUCT(len, CARD8, names[i], pBuf);
		SKIP_PADDING(pBuf, PADDING(sizeof(CARD16) + len));
		pBuffer->dataSize += sizeof(CARD16) + len +
				     PADDING(sizeof(CARD16) + len);
	}

	/* read in the font info, write it into the reply buffer */
	ddFont.deviceData   = (ddPointer) & (fontData);
	fontData.properties = 0;
	PACK_CARD32(n, pBuf);
	pBuffer->dataSize += sizeof(CARD32);
	for(i = 0; i < n; i++) {

		err = LoadPEXFontFile((ddULONG)(strlen(names[i])),
				      names[i],
				      (diFontHandle)&ddFont);
		if(err) goto free_names;

		pBuffer->dataSize += sizeof(pexFontInfo) + sizeof(pexFontProp) * fontData.font_info.numProps;
		if(PU_BUF_TOO_SMALL(pBuffer, pBuffer->dataSize))
			if(puBuffRealloc(pBuffer, pBuffer->dataSize) != Success)
				goto free_names;

		/*
		 * Now, make a pass from the first glyph to the last glyph, seeing if
		 * all are defined.
		 */
		fontData.font_info.allExist = 1;
		ch_data			    = fontData.ch_data + fontData.font_info.firstGlyph;
		for(j = fontData.font_info.firstGlyph;
		    j < fontData.num_ch && fontData.font_info.allExist;
		    j++, ch_data++)
			if(*ch_data == NULL || (*ch_data)->strokes.numLists <= 0) {
				fontData.font_info.allExist = 0;
				break;
			}

		/* For now, let the default glyph be an asterisk */
		fontData.font_info.defaultGlyph = (CARD16)'*';

		/* It's a stroke font */
		fontData.font_info.strokeFont = 1;

		PACK_STRUCT(pexFontInfo, &(fontData.font_info), pBuf);
		if(fontData.font_info.numProps > 0) {
			PACK_LISTOF_STRUCT(fontData.font_info.numProps, pexFontProp,
					   fontData.properties, pBuf);
			Xfree((pointer)(fontData.properties));
			fontData.properties = 0;
		}

		if(fontData.ch_data) {
			for(j = 0, ch_data = fontData.ch_data;
			    j < fontData.num_ch;
			    j++, ch_data++) {
				if(*ch_data) {
					MI_FREELISTHEADER(&((*ch_data)->strokes));
					Xfree((pointer)((char*)(*ch_data)));
				}
			}
			Xfree((pointer)(fontData.ch_data));
		}

		Xfree((pointer)names[i]);
	}

	Xfree((pointer)(names));

	*pNumNames    = n;
	pBuffer->pBuf = pBuf;
	return (Success);

free_names:
	for(i = 0; i < n; i++) Xfree((pointer)names[i]);
	Xfree((pointer)names);
	pBuffer->dataSize = 0;
	if(err) return (err);
	return (BadAlloc);
} /* ListPEXFontsPlus */

void micalc_cpt_and_align(Meta_font* meta_font, float* extent_xmin,
			  float* extent_xmax, float* extent_ymin, float* extent_ymax, ddUSHORT path,
			  ddFLOAT exp, ddTextAlignmentData* pAlignment, pexCoord2D* cpt,
			  pexCoord2D* align) {

	float xmin = *extent_xmin,
	      xmax = *extent_xmax,
	      ymin = *extent_ymin,
	      ymax = *extent_ymax;
	pexCoord2D temp;

	/* some of the necessary info may not be calculated yet */
	switch(path) {
	case PEXPathRight:
		if(xmin < 0) {
			temp.x = xmax;
			xmax   = xmin;
			xmin   = temp.x;
		}
		cpt->x = xmax;
		ymin   = meta_font->bottom;
		ymax   = meta_font->top;
		break;

	case PEXPathLeft:
		if(xmax <= 0.0)
			cpt->x = xmin;
		else
			cpt->x = xmax;
		ymin = meta_font->bottom;
		ymax = meta_font->top;
		break;

	case PEXPathUp:
		if(ymin < 0.0) {
			temp.y = ymax;
			ymax   = ymin + meta_font->bottom;
			ymin   = temp.y + meta_font->bottom;
		} else {
			ymin = meta_font->bottom;
			ymax += meta_font->bottom;
		}
		cpt->y = ymax;
		xmax   = meta_font->width * 0.5 * exp;
		xmin   = -xmax;
		break;

	case PEXPathDown:
		if(ymax > 0.0) {
			temp.y = ymax;
			ymax   = ymin;
			ymin   = temp.y;
		} else {
			ymin += meta_font->top;
			ymax = meta_font->top;
		}
		cpt->y = ymin;
		xmax   = meta_font->width * 0.5 * exp;
		xmin   = -xmax;
		break;
	}

	/* now do the vertical stuff */
	switch(path) {

	case PEXPathRight:
	case PEXPathLeft:

		switch(pAlignment->vertical) {
		case PEXValignNormal:
		case PEXValignBase:
			cpt->y	 = 0.0;
			align->y = ymin - meta_font->bottom;
			break;
		case PEXValignBottom:
			cpt->y = align->y = ymin;
			break;
		case PEXValignTop:
			cpt->y = align->y = ymax;
			break;
		case PEXValignCap:
			cpt->y	 = FONT_COORD_CAP;
			align->y = ymax - (meta_font->top - FONT_COORD_CAP);
			break;
		case PEXValignHalf:
			cpt->y = align->y = FONT_COORD_HALF;
			break;
		}

		break;

	case PEXPathUp:
	case PEXPathDown:
		switch(pAlignment->vertical) {

		case PEXValignBase:
			align->y = ymin - meta_font->bottom;
			break;
		case PEXValignBottom:
			align->y = ymin;
			break;
		case PEXValignTop:
			align->y = ymax;
			break;
		case PEXValignCap:
			align->y = ymax - (meta_font->top - FONT_COORD_CAP);
			break;
		case PEXValignHalf:
			align->y = FONT_COORD_HALF + 0.5 * (ymin - meta_font->bottom);
			break;

		case PEXValignNormal:
			if(path == PEXPathUp) {
				/* for PathUp, NORMAL == BASE */
				align->y = ymin - meta_font->bottom;
			} else { /* path == PEXPathDown */
				align->y = ymax;
			}
			break;
		}

		break;
	}

	/* now do the horizontal stuff */
	switch(path) {

	case PEXPathRight:

		switch(pAlignment->horizontal) {
		case PEXHalignNormal:
		case PEXHalignLeft:
			align->x = xmin;
			break;
		case PEXHalignCenter:
			align->x = 0.5 * (xmin + xmax);
			break;
		case PEXHalignRight:
			align->x = xmax;
			break;
		}
		break;

	case PEXPathLeft:

		switch(pAlignment->horizontal) {
		case PEXHalignLeft:
			if(xmax <= 0.0)
				align->x = xmin;
			else
				align->x = xmax + xmin;
			break;

		case PEXHalignCenter:
			align->x = 0.5 * (xmin + xmax);
			break;

		case PEXHalignNormal:
		case PEXHalignRight:
			align->x = (xmax > 0.0 ? 0.0 : xmax);
			break;
		}
		break;

	case PEXPathUp:
	case PEXPathDown:

		switch(pAlignment->horizontal) {
		case PEXHalignLeft:
			align->x = cpt->x = xmin;
			break;
		case PEXHalignNormal:
		case PEXHalignCenter:
			align->x = cpt->x = 0.5 * (xmin + xmax);
			break;
		case PEXHalignRight:
			align->x = cpt->x = xmax;
			break;
		}
		break;
	}

	*extent_xmin = xmin;
	*extent_xmax = xmax;
	*extent_ymin = ymin;
	*extent_ymax = ymax;
}

ddpex43rtn
QueryPEXTextExtents(ddPointer resource, ddResourceType resourceType,
		    ddUSHORT fontIndex, ddUSHORT path, ddFLOAT expansion, ddFLOAT spacing,
		    ddFLOAT height, ddTextAlignmentData* pAlignment, ddULONG numStrings,
		    ddPointer pStrings, ddBufferPtr pBuffer) {
	diLUTHandle	     fontTable;
	ddPointer	     ptr;
	pexMonoEncoding*     mono_enc;
	int		     i, fragnum, charnum, some_characters, signum;
	CARD32		     numFragments, charval;
	diFontHandle	     font_handle;
	miFontHeader*	     font;
	pexExtentInfo*	     extent;
	Ch_stroke_data*	     char_data;
	ddFLOAT		     sp = spacing * FONT_COORD_HEIGHT;
	Meta_font	     meta_font;
	pexCoord2D	     cur, end, cpt, align;
	float		     xmin, xmax, ymin, ymax;
	float		     ht_scale = height / FONT_COORD_HEIGHT;
	extern unsigned long PEXFontType;
	miTextFontEntry*     miFontTable;
	ddTextFontEntry*     fontEntry;
	ddpex43rtn	     err;
	ddUSHORT	     status;

	switch(resourceType) {
	case WORKSTATION_RESOURCE:
	{
		miWksPtr pwks = (miWksPtr)(((diWKSHandle)resource)->deviceData);
		fontTable     = pwks->pRend->lut[PEXTextFontLUT];
		break;

	case LOOKUP_TABLE_RESOURCE:
		fontTable = (diLUTHandle)resource;
		if(fontTable->lutType != PEXTextFontLUT) return (BadMatch);
		break;

	case RENDERER_RESOURCE:
		fontTable = ((ddRendererPtr)resource)->lut[PEXTextFontLUT];
		break;

	default:
		return (BadValue);
	}
	}

	/* get ddTextFontEntry member */
	err = InquireLUTEntryAddress(PEXTextFontLUT, fontTable, fontIndex,
				     &status, (ddPointer*)(&miFontTable));
	if(err != Success) return (err);
	fontEntry = &miFontTable->entry;

	PU_CHECK_BUFFER_SIZE(pBuffer, numStrings * sizeof(pexExtentInfo));
	pBuffer->dataSize = numStrings * sizeof(pexExtentInfo);

	/* signum is used later on to encapsulate addition vs. subtraction */
	if(path == PEXPathRight || path == PEXPathUp)
		signum = 1;
	else
		signum = -1;

	ptr    = pStrings;
	extent = (pexExtentInfo*)pBuffer->pBuf;

	/* for each ISTRING */
	for(i = 0; i < numStrings; i++, extent++) {

		meta_font.top	 = -1.0e20;
		meta_font.bottom = 1.0e20;
		meta_font.width	 = 1.0e-20;

		xmin = xmax = ymin = ymax = 0.0;
		cpt.x = cpt.y = 0.0;
		cur.x = end.x = cur.y = end.y = 0.0;

		some_characters = 0; /* make TRUE when a valid character is found */

		numFragments = *(CARD32*)ptr;
		ptr += sizeof(CARD32);

		/* for each MONO_ENCODING fragment within the ISTRING */
		for(fragnum = 0; fragnum < numFragments; fragnum++) {

			mono_enc = (pexMonoEncoding*)ptr;
			ptr += sizeof(pexMonoEncoding);

			if(mono_enc->characterSet < 1 ||
			   mono_enc->characterSet > fontEntry->numFonts)
				mono_enc->characterSet = 1;

			font_handle = fontEntry->fonts[mono_enc->characterSet - 1];

			/* this is the font that this MONO_ENCODING would be rendered
			 * with, thus we use it to base our extents on */
			font = (miFontHeader*)(font_handle->deviceData);

			/* bump up ISTRINGS extremes if appropriate */
			if(font->top > meta_font.top)
				meta_font.top = font->top;
			if(font->bottom < meta_font.bottom)
				meta_font.bottom = font->bottom;
			if(font->max_width > meta_font.width)
				meta_font.width = font->max_width;

			/* for each character within the MONO_ENCODING */
			for(charnum = 0; charnum < mono_enc->numChars; charnum++) {

				switch(mono_enc->characterSetWidth) {
				case PEXCSByte:
					charval = (CARD32)(*(CARD8*)ptr);
					ptr += sizeof(CARD8);
					break;
				case PEXCSShort:
					charval = (CARD32)(*(CARD16*)ptr);
					ptr += sizeof(CARD16);
					break;
				case PEXCSLong:
					charval = *(CARD32*)ptr;
					ptr += sizeof(CARD32);
					break;
				}

				if((charval < font->font_info.firstGlyph) || (charval > font->font_info.lastGlyph) || !(font->ch_data[(int)charval])) /* undefined char */
					if(font->font_info.defaultGlyph == 0 &&
					   font->font_info.firstGlyph > 0) /* no default */
						/* no extent info is calculated for undefined indices
						 * in charsets where there is no default glyph */
						continue;
					else
						charval = font->font_info.defaultGlyph;

				some_characters = 1;
				char_data	= font->ch_data[(int)charval];

				switch(path) {

				case PEXPathRight:
				case PEXPathLeft:
					end.x = cur.x + signum * char_data->right * expansion;
					if(cur.x > xmax) xmax = cur.x;
					if(cur.x < xmin) xmin = cur.x;
					if(end.x > xmax) xmax = end.x;
					if(end.x < xmin) xmin = end.x;
					cur.x = end.x + signum * sp;
					break;

				case PEXPathUp:
				case PEXPathDown:
					end.y = cur.y + signum * (meta_font.top -
								  meta_font.bottom);
					if(cur.y > ymax) ymax = cur.y;
					if(cur.y < ymin) ymin = cur.y;
					if(end.y > ymax) ymax = end.y;
					if(end.y < ymin) ymin = end.y;
					cur.y = end.y + signum * sp;
					break;
				}
			}

			ptr += PADDING(mono_enc->numChars *
				       ((mono_enc->characterSetWidth == PEXCSByte)
					    ? sizeof(CARD8)
					    : ((mono_enc->characterSetWidth == PEXCSShort)
						   ? sizeof(CARD16)
						   : sizeof(CARD32))));

		} /* for each MONO_ENCODING */

		if(some_characters) {

			micalc_cpt_and_align(&meta_font, &xmin, &xmax, &ymin, &ymax,
					     path, expansion, pAlignment, &cpt, &align);

		} else {
			/* no valid characters */
			xmin = xmax = ymin = ymax = 0.0;
			cpt.x = cpt.y = align.x = align.y = 0.0;
		}

		extent->lowerLeft.x   = ht_scale * (xmin - align.x);
		extent->lowerLeft.y   = ht_scale * (ymin - align.y);
		extent->upperRight.x  = ht_scale * (xmax - align.x);
		extent->upperRight.y  = ht_scale * (ymax - align.y);
		extent->concatpoint.x = ht_scale * (cpt.x - align.x);
		extent->concatpoint.y = ht_scale * (cpt.y - align.y);

	} /* for each ISTRING */

	return (Success);
} /* QueryPEXTextExtents */

ddpex43rtn
UpdateFontRefs(diFontHandle pFont, diLUTHandle pResource, ddAction action) {

	miFontHeader* font = (miFontHeader*)pFont->deviceData;

	if(action == ADD) font->lutRefCount++;
	else
		font->lutRefCount--;

	if((font->freeFlag == MI_TRUE) && (font->lutRefCount == 0))
		really_free_font(pFont);

	return (Success);
} /* UpdateFontRefs */
