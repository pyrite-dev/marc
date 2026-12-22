/* $XConsortium: UNDEFINED.c,v 1.5 91/07/25 01:10:56 rws Exp $" */

/*
 * Code and supporting documentation (c) Copyright 1990 1991 Tektronix, Inc.
 * 	All Rights Reserved
 * 
 * This file is a component of an X Window System-specific implementation
 * of Xcms based on the TekColor Color Management System.  Permission is
 * hereby granted to use, copy, modify, sell, and otherwise distribute this
 * software and its documentation for any purpose and without fee, provided
 * that this copyright, permission, and disclaimer notice is reproduced in
 * all copies of this software and in supporting documentation.  TekColor
 * is a trademark of Tektronix, Inc.
 * 
 * Tektronix makes no representation about the suitability of this software
 * for any purpose.  It is provided "as is" and with all faults.
 * 
 * TEKTRONIX DISCLAIMS ALL WARRANTIES APPLICABLE TO THIS SOFTWARE,
 * INCLUDING THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE.  IN NO EVENT SHALL TEKTRONIX BE LIABLE FOR ANY
 * SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER
 * RESULTING FROM LOSS OF USE, DATA, OR PROFITS, WHETHER IN AN ACTION OF
 * CONTRACT, NEGLIGENCE, OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR THE PERFORMANCE OF THIS SOFTWARE.
 *
 *
 *
 *	NAME
 *		UNDEFINED.c
 *
 *	DESCRIPTION
 *		UNDEFINED Color Space
 *
 *
 */

#include "Xlibint.h"
#include "Xcmsint.h"

/*
 *      FORWARD DECLARATIONS
 */
static int ParseReturnZero(char *color_string, XcmsColor *pColor);
static Status ConvertReturnZero(XcmsCCC ccc, XcmsColor *pWhitePt,
				XcmsColor *pColors_in_out, unsigned int nColors);


/*
 *      LOCALS VARIABLES
 */

static XcmsDIConversionProc Fl_ReturnZero[] = {
    ConvertReturnZero,
    NULL
};




/*
 *      GLOBALS
 *              Variables declared in this package that are allowed
 *		to be used globally.
 */
    /*
     * UNDEFINED Color Space
     */
XcmsColorSpace	XcmsUNDEFINEDColorSpace =
    {
	"undefined",		/* prefix */
	XcmsUndefinedFormat,	/* id */
	ParseReturnZero,	/* parseString */
	(XcmsFuncListPtr)Fl_ReturnZero,		/* to_CIEXYZ */
	(XcmsFuncListPtr)Fl_ReturnZero,		/* from_CIEXYZ */
	0			/* inverse_flag */
    };



/************************************************************************
 *									*
 *			PRIVATE ROUTINES				*
 *									*
 ************************************************************************/

/* ARGSUSED */
static int ParseReturnZero(char *color_string, XcmsColor *pColor)
{
    (void)color_string;
    (void)pColor;
    return(0);
}

/* ARGSUSED */
static Status ConvertReturnZero(XcmsCCC ccc, XcmsColor *pWhitePt,
				XcmsColor *pColors_in_out, unsigned int nColors)
{
    (void)ccc;
    (void)pWhitePt;
    (void)pColors_in_out;
    (void)nColors;
    return(0);
}
