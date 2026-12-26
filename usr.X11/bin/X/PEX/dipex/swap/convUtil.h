/* $XConsortium: convUtil.h,v 5.1 91/02/16 09:57:13 rws Exp $ */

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
SwapElementRange(pexSwap* swapPtr, pexElementRange* pe),
    SwapLocaltransform3ddata(pexSwap* swapPtr, pexLocalTransform3DData* pg),
    SwapLocalTransform2DData(pexSwap* swapPtr, pexLocalTransform2DData* pg),
    SwapNpcSubvolume(pexSwap* swapPtr, pexNpcSubvolume* ps),
    SwapTextAlignmentData(pexSwap* swapPtr, pexTextAlignmentData* ptr),
    SwapViewport(pexSwap* swapPtr, pexViewport* ptr),
    SwapViewEntry(pexSwap* swapPtr, pexViewEntry* ptr),
    SwapViewRep(pexSwap* swapPtr, pexViewRep* ptr),
    SwapDeviceRects(pexSwap* swapPtr, CARD32 num, pexDeviceRect* ptr),
    SwapExtentInfo(pexSwap* swapPtr, CARD32 num, pexExtentInfo* pe);

LOCAL_FLAG unsigned char* SwapFontProp(pexSwap* swapPtr, pexFontProp* pfp);

LOCAL_FLAG void SwapListOfOutputCommands(pexContext* cntxtPtr, CARD32 num,
					 CARD32* oc);
