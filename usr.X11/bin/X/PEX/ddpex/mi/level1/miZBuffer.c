#include "miRender.h"
#include "misc.h"
#include "miscstruct.h"
#include "regionstr.h"
#include "pixmapstr.h"
#include "gcstruct.h"
#include "extnsionst.h"
#include "PEXErr.h"
#include <string.h>

#define ZSCALE	  (1 << 28)
#define ZCLEAR	  (-2 * ZSCALE)
#define ZMIN	  (-2 * ZSCALE)
#define ZMAX	  (3 * ZSCALE)
#define ZLINEBIAS (1 << 12)

static int
zfix(ddFLOAT z) {
	if(z < -2.0) return ZMIN;
	if(z > 3.0) return ZMAX;
	return (int)(z * ZSCALE + (z >= 0.0 ? 0.5 : -0.5));
}

int miZActive(ddRendererPtr pRend, miDDContext* pddc) {
	if(pRend->hlhsrMode != PEXHlhsrZBuffer) return 0;
	if(pRend->render_mode != MI_REND_DRAWING) return 0;
	if(!pddc->Static.misc.zbuf) return 0;
	if(pddc->Static.misc.zbufDrawable != pRend->pDrawable) return 0;
	if(!pRend->pDrawable) return 0;
	if(pddc->Static.misc.zbufW != pRend->pDrawable->width) return 0;
	if(pddc->Static.misc.zbufH != pRend->pDrawable->height) return 0;
	return 1;
}

ddFLOAT*
miZListZ(miDDContext* pddc, int j, int npoints) {
	miDDContextMisc* misc = &pddc->Static.misc;

	if(!misc->zvalid || j < 0 || j >= misc->zlistNum) return NULL;
	if(misc->zlistOff[j + 1] - misc->zlistOff[j] != npoints) return NULL;
	return misc->zvert + misc->zlistOff[j];
}

static ddpex3rtn
zclip_add(miDDContextMisc* misc, BoxRec box) {
	if(box.x2 <= box.x1 || box.y2 <= box.y1) return Success;
	if(misc->zclipNum >= misc->zclipCap) {
		int	cap = misc->zclipCap ? misc->zclipCap * 2 : 8;
		BoxRec* p   = (BoxRec*)Xrealloc((pointer)misc->zclip,
						cap * sizeof(BoxRec));
		if(!p) return BadAlloc;
		misc->zclip    = p;
		misc->zclipCap = cap;
	}
	misc->zclip[misc->zclipNum++] = box;
	return Success;
}

static void
zclip_isect(miDDContextMisc* misc, BoxRec box) {
	int i, n;

	n = 0;
	for(i = 0; i < misc->zclipNum; i++) {
		BoxRec b = misc->zclip[i];
		if(b.x1 < box.x1) b.x1 = box.x1;
		if(b.y1 < box.y1) b.y1 = box.y1;
		if(b.x2 > box.x2) b.x2 = box.x2;
		if(b.y2 > box.y2) b.y2 = box.y2;
		if(b.x2 > b.x1 && b.y2 > b.y1) misc->zclip[n++] = b;
	}
	misc->zclipNum = n;
}

ddpex3rtn
miZBegin(ddRendererPtr pRend, DrawablePtr pDrawable) {
	miDDContext*	 pddc = (miDDContext*)pRend->pDDContext;
	miDDContextMisc* misc = &pddc->Static.misc;
	BoxRec		 box;
	int		 i, fresh;

	misc->zvalid = 0;
	if(pRend->hlhsrMode != PEXHlhsrZBuffer) return Success;
	if(!pDrawable) return Success;

	fresh = 0;
	if(misc->zbufDrawable != pDrawable ||
	   misc->zbufW != pDrawable->width ||
	   misc->zbufH != pDrawable->height) {
		Xfree((pointer)misc->zbuf);
		misc->zbuf	   = NULL;
		misc->zbufDrawable = NULL;
		misc->zbufW = misc->zbufH = 0;
		if(pDrawable->width && pDrawable->height) {
			misc->zbuf = (int*)Xalloc((unsigned long)
						      pDrawable->width *
						  pDrawable->height *
						  sizeof(int));
			if(!misc->zbuf) return BadAlloc;
			misc->zbufDrawable = pDrawable;
			misc->zbufW	   = pDrawable->width;
			misc->zbufH	   = pDrawable->height;
		}
		fresh = 1;
	}
	if(misc->zbuf && (fresh || pRend->clearZ)) {
		int n = misc->zbufW * misc->zbufH;
		for(i = 0; i < n; i++) misc->zbuf[i] = ZCLEAR;
	}

	misc->zclipNum = 0;
	box.x1 = box.y1 = 0;
	box.x2		= pDrawable->width;
	box.y2		= pDrawable->height;
	if(zclip_add(misc, box)) return BadAlloc;
	if(!pRend->viewport.useDrawable) {
		box.x1 = pRend->viewport.minval.x;
		box.x2 = pRend->viewport.maxval.x;
		box.y1 = pDrawable->height - pRend->viewport.maxval.y;
		box.y2 = pDrawable->height - pRend->viewport.minval.y;
		zclip_isect(misc, box);
		if(pRend->clipList && pRend->clipList->numObj > 0) {
			ddDeviceRect* r = (ddDeviceRect*)pRend->clipList->pList;
			BoxRec*	      old;
			int	      nold;

			nold = misc->zclipNum;
			old  = (BoxRec*)Xalloc(nold * sizeof(BoxRec));
			if(!old) return BadAlloc;
			memcpy(old, misc->zclip,
			       nold * sizeof(BoxRec));
			misc->zclipNum = 0;
			for(i = 0; i < pRend->clipList->numObj; i++, r++) {
				int k;
				for(k = 0; k < nold; k++) {
					box = old[k];
					if(box.x1 < r->xmin) box.x1 = r->xmin;
					if(box.x2 > r->xmax + 1)
						box.x2 = r->xmax + 1;
					if(box.y1 < pDrawable->height - r->ymax)
						box.y1 = pDrawable->height - r->ymax;
					if(box.y2 > pDrawable->height - r->ymin)
						box.y2 = pDrawable->height - r->ymin;
					if(zclip_add(misc, box)) {
						Xfree((pointer)old);
						return BadAlloc;
					}
				}
			}
			Xfree((pointer)old);
		}
	}
	return Success;
}

void miZFree(miDDContext* pddc) {
	miDDContextMisc* misc = &pddc->Static.misc;

	Xfree((pointer)misc->zbuf);
	Xfree((pointer)misc->zclip);
	Xfree((pointer)misc->zvert);
	Xfree((pointer)misc->zlistOff);
	Xfree((pointer)misc->zspans);
	Xfree((pointer)misc->zspanWidths);
	Xfree((pointer)misc->zedgeX);
	Xfree((pointer)misc->zedgeSlope);
	Xfree((pointer)misc->zedgeY0);
	Xfree((pointer)misc->zedgeY1);
	Xfree((pointer)misc->zedgeWind);
	Xfree((pointer)misc->zscanX);
	Xfree((pointer)misc->zscanWind);
	misc->zbuf	   = NULL;
	misc->zbufDrawable = NULL;
	misc->zclip	   = NULL;
	misc->zvert	   = NULL;
	misc->zlistOff	   = NULL;
	misc->zspans	   = NULL;
	misc->zspanWidths  = NULL;
	misc->zedgeX	   = NULL;
	misc->zedgeSlope   = NULL;
	misc->zedgeY0	   = NULL;
	misc->zedgeY1	   = NULL;
	misc->zedgeWind	   = NULL;
	misc->zscanX	   = NULL;
	misc->zscanWind	   = NULL;
	misc->zvalid	   = 0;
}

ddpex3rtn
miZStash(ddRendererPtr pRend, miDDContext* pddc, miListHeader* input) {
	miDDContextMisc* misc = &pddc->Static.misc;
	listofddPoint*	 pddlist;
	ddPointUnion	 in_pt;
	int		 i, j, total, point_size;
	ddFLOAT(*m)[4] = pddc->Dynamic->cc_to_dc_xform;

	misc->zvalid = 0;
	if(!miZActive(pRend, pddc)) return Success;
	if(!DD_IsVert4D(input->type)) return Success;

	total = 0;
	for(j = 0, pddlist = input->ddList; j < (int)input->numLists; j++, pddlist++)
		total += pddlist->numPoints;
	if(total > misc->zvertCap) {
		ddFLOAT* p = (ddFLOAT*)Xrealloc((pointer)misc->zvert,
						total * sizeof(ddFLOAT));
		if(!p) return BadAlloc;
		misc->zvert    = p;
		misc->zvertCap = total;
	}
	if((int)input->numLists + 1 > misc->zlistCap) {
		int* p = (int*)Xrealloc((pointer)misc->zlistOff,
					((int)input->numLists + 1) * sizeof(int));
		if(!p) return BadAlloc;
		misc->zlistOff = p;
		misc->zlistCap = (int)input->numLists + 1;
	}
	DD_VertPointSize(input->type, point_size);
	total = 0;
	for(j = 0, pddlist = input->ddList; j < (int)input->numLists; j++, pddlist++) {
		misc->zlistOff[j] = total;
		in_pt		  = pddlist->pts;
		for(i = 0; i < (int)pddlist->numPoints; i++) {
			ddFLOAT z, w;

			z = m[2][0] * in_pt.p4Dpt->x + m[2][1] * in_pt.p4Dpt->y +
			    m[2][2] * in_pt.p4Dpt->z + m[2][3] * in_pt.p4Dpt->w;
			w = m[3][0] * in_pt.p4Dpt->x + m[3][1] * in_pt.p4Dpt->y +
			    m[3][2] * in_pt.p4Dpt->z + m[3][3] * in_pt.p4Dpt->w;
			misc->zvert[total++] = w != 0.0 ? z / w : -2.0;
			in_pt.ptr += point_size;
		}
	}
	misc->zlistOff[j] = total;
	misc->zlistNum	  = (int)input->numLists;
	misc->zvalid	  = 1;
	return Success;
}

static ddpex3rtn
zspan_add(miDDContextMisc* misc, int x, int y, int width) {
	if(misc->zspanNum >= misc->zspanCap) {
		int	     cap = misc->zspanCap ? misc->zspanCap * 2 : 256;
		DDXPointRec* p	 = (DDXPointRec*)Xrealloc((pointer)misc->zspans,
							  cap * sizeof(DDXPointRec));
		int*	     w;

		if(!p) return BadAlloc;
		misc->zspans = p;
		w	     = (int*)Xrealloc((pointer)misc->zspanWidths,
					      cap * sizeof(int));
		if(!w) return BadAlloc;
		misc->zspanWidths = w;
		misc->zspanCap	  = cap;
	}
	misc->zspans[misc->zspanNum].x	  = x;
	misc->zspans[misc->zspanNum].y	  = y;
	misc->zspanWidths[misc->zspanNum] = width;
	misc->zspanNum++;
	return Success;
}

static void
zflush(ddRendererPtr pRend, miDDContext* pddc, GCPtr pGC, int sorted) {
	miDDContextMisc* misc = &pddc->Static.misc;

	if(misc->zspanNum > 0) {
		int i;

		for(i = 0; i < misc->zspanNum; i++) {
			misc->zspans[i].x += pRend->pDrawable->x;
			misc->zspans[i].y += pRend->pDrawable->y;
		}
		(*GetGCValue(pGC, ops->FillSpans))(pRend->pDrawable, pGC,
						   misc->zspanNum, misc->zspans, misc->zspanWidths, sorted);
	}
	misc->zspanNum = 0;
}

static void
zsegment(miDDContext* pddc, int y, int x0, int x1, int z, int dz) {
	miDDContextMisc* misc = &pddc->Static.misc;
	int		 x, run, c;

	for(c = 0; c < misc->zclipNum; c++) {
		BoxRec* b = &misc->zclip[c];
		int	cx0, cx1, zz;
		int*	zrow;

		if(y < b->y1 || y >= b->y2) continue;
		cx0 = x0 < b->x1 ? b->x1 : x0;
		cx1 = x1 > b->x2 ? b->x2 : x1;
		if(cx0 >= cx1) continue;
		zz   = z + dz * (cx0 - x0);
		zrow = misc->zbuf + y * misc->zbufW;
		run  = -1;
		for(x = cx0; x < cx1; x++) {
			int zc = zz < ZMIN ? ZMIN : (zz > ZMAX ? ZMAX : zz);
			if(zc > zrow[x]) {
				zrow[x] = zc;
				if(run < 0) run = x;
			} else if(run >= 0) {
				zspan_add(misc, run, y, x - run);
				run = -1;
			}
			zz += dz;
		}
		if(run >= 0) zspan_add(misc, run, y, cx1 - run);
	}
}

void miZFillPolygon(ddRendererPtr pRend, miDDContext* pddc, GCPtr pGC,
		    ddCoord2DS* pts, ddFLOAT* zs, int n) {
	miDDContextMisc* misc = &pddc->Static.misc;
	ddFLOAT		 cx, cy, cz, nx, ny, nz, dzdx, dzdy;
	int*		 wind;
	int		 i, y, ymin, ymax, dz, ne;

	if(n < 3) return;
	cx = cy = cz = nx = ny = nz = 0.0;
	ymin = ymax = pts[0].y;
	for(i = 0; i < n; i++) {
		int j = i + 1 < n ? i + 1 : 0;
		cx += pts[i].x;
		cy += pts[i].y;
		cz += zs[i];
		nx += (pts[i].y - pts[j].y) * (zs[i] + zs[j]);
		ny += (zs[i] - zs[j]) * (pts[i].x + pts[j].x);
		nz += (pts[i].x - pts[j].x) * (pts[i].y + pts[j].y);
		if(pts[i].y < ymin) ymin = pts[i].y;
		if(pts[i].y > ymax) ymax = pts[i].y;
	}
	cx /= n;
	cy /= n;
	cz /= n;
	dzdx = dzdy = 0.0;
	if(nz != 0.0) {
		dzdx = -nx / nz;
		dzdy = -ny / nz;
		if(dzdx < -4.0 || dzdx > 4.0 || dzdy < -4.0 || dzdy > 4.0)
			dzdx = dzdy = 0.0;
	}
	dz = zfix(dzdx);
	if(ymin < 0) ymin = 0;
	if(ymax > misc->zbufH) ymax = misc->zbufH;
	if(ymin >= ymax) return;

	if(n > misc->zedgeCap) {
		ddFLOAT* fx;
		int*	 ix;

		fx = (ddFLOAT*)Xrealloc((pointer)misc->zedgeX,
					n * sizeof(ddFLOAT));
		if(!fx) return;
		misc->zedgeX = fx;
		fx	     = (ddFLOAT*)Xrealloc((pointer)misc->zedgeSlope,
						  n * sizeof(ddFLOAT));
		if(!fx) return;
		misc->zedgeSlope = fx;
		ix		 = (int*)Xrealloc((pointer)misc->zedgeY0, n * sizeof(int));
		if(!ix) return;
		misc->zedgeY0 = ix;
		ix	      = (int*)Xrealloc((pointer)misc->zedgeY1, n * sizeof(int));
		if(!ix) return;
		misc->zedgeY1 = ix;
		ix	      = (int*)Xrealloc((pointer)misc->zedgeWind, n * sizeof(int));
		if(!ix) return;
		misc->zedgeWind = ix;
		fx		= (ddFLOAT*)Xrealloc((pointer)misc->zscanX,
						     n * sizeof(ddFLOAT));
		if(!fx) return;
		misc->zscanX = fx;
		ix	     = (int*)Xrealloc((pointer)misc->zscanWind, n * sizeof(int));
		if(!ix) return;
		misc->zscanWind = ix;
		misc->zedgeCap	= n;
	}
	ne = 0;
	for(i = 0; i < n; i++) {
		int j  = i + 1 < n ? i + 1 : 0;
		int x0 = pts[i].x, y0 = pts[i].y;
		int x1 = pts[j].x, y1 = pts[j].y;

		if(y0 == y1) continue;
		misc->zedgeWind[ne] = y1 > y0 ? 1 : -1;
		if(y1 < y0) {
			int t;
			t  = x0;
			x0 = x1;
			x1 = t;
			t  = y0;
			y0 = y1;
			y1 = t;
		}
		misc->zedgeSlope[ne] = (ddFLOAT)(x1 - x0) / (y1 - y0);
		misc->zedgeX[ne]     = x0 + (ymin + 0.5 - y0) * misc->zedgeSlope[ne];
		misc->zedgeY0[ne]    = y0;
		misc->zedgeY1[ne]    = y1;
		ne++;
	}
	wind = misc->zedgeWind;
	for(y = ymin; y < ymax; y++) {
		int	 m, winding;
		ddFLOAT* xv = misc->zscanX;
		int*	 wv = misc->zscanWind;

		m = 0;
		for(i = 0; i < ne; i++) {
			if(y >= misc->zedgeY0[i] && y < misc->zedgeY1[i]) {
				xv[m] = misc->zedgeX[i];
				wv[m] = wind[i];
				m++;
			}
			misc->zedgeX[i] += misc->zedgeSlope[i];
		}
		for(i = 1; i < m; i++) {
			ddFLOAT v = xv[i];
			int	w = wv[i], k = i - 1;
			while(k >= 0 && xv[k] > v) {
				xv[k + 1] = xv[k];
				wv[k + 1] = wv[k];
				k--;
			}
			xv[k + 1] = v;
			wv[k + 1] = w;
		}
		winding = 0;
		for(i = 0; i + 1 < m; i++) {
			int x0, x1, inside;

			winding += wv[i];
			inside = pGC->fillRule == WindingRule ? winding != 0 : (i & 1) == 0;
			if(!inside) continue;
			x0 = (int)(xv[i] + 0.5);
			if(x0 - 0.5 < xv[i]) x0++;
			x1 = (int)(xv[i + 1] + 0.5);
			if(x1 - 0.5 < xv[i + 1]) x1++;
			if(x0 >= x1) continue;
			zsegment(pddc, y, x0, x1,
				 zfix(cz + dzdx * (x0 + 0.5 - cx) +
				      dzdy * (y + 0.5 - cy)),
				 dz);
		}
	}
	zflush(pRend, pddc, pGC, misc->zclipNum <= 1);
}

void miZPolyline(ddRendererPtr pRend, miDDContext* pddc, GCPtr pGC,
		 ddCoord2DS* pts, ddFLOAT* zs, int n) {
	miDDContextMisc* misc = &pddc->Static.misc;
	int		 i;

	for(i = 0; i + 1 < n; i++) {
		int x0 = pts[i].x, y0 = pts[i].y;
		int x1 = pts[i + 1].x, y1 = pts[i + 1].y;
		int dx	= x1 > x0 ? x1 - x0 : x0 - x1;
		int dy	= y1 > y0 ? y1 - y0 : y0 - y1;
		int sx	= x0 < x1 ? 1 : -1;
		int sy	= y0 < y1 ? 1 : -1;
		int err = dx - dy, steps, step, z0, dz;
		int x = x0, y = y0;

		steps = dx > dy ? dx : dy;
		z0    = zfix(zs[i]) + ZLINEBIAS;
		dz    = steps ? (zfix(zs[i + 1]) - zfix(zs[i])) / steps : 0;
		for(step = 0;; step++) {
			int c, zc = z0 + dz * step;

			if(zc > ZMAX) zc = ZMAX;
			for(c = 0; c < misc->zclipNum; c++) {
				BoxRec* b = &misc->zclip[c];
				if(x >= b->x1 && x < b->x2 &&
				   y >= b->y1 && y < b->y2 &&
				   zc > misc->zbuf[y * misc->zbufW + x]) {
					misc->zbuf[y * misc->zbufW + x] = zc;
					zspan_add(misc, x, y, 1);
				}
			}
			if(x == x1 && y == y1) break;
			if(2 * err > -dy) {
				err -= dy;
				x += sx;
			}
			if(2 * err < dx) {
				err += dx;
				y += sy;
			}
		}
	}
	zflush(pRend, pddc, pGC, 0);
}
