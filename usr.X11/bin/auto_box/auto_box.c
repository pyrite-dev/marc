/* $XConsortium: auto_box.c,v 5.4 91/07/12 18:04:33 hersh Exp $ */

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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/PEX5/PEXlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif /* M_PI */

extern void	init_window(void);
extern Display* appl_display;
extern Window	appl_window;
extern int	appl_depth;
extern Visual*	appl_visual;
extern Colormap appl_cmap;

#define BLACK	0
#define WHITE	1
#define RED	2
#define GREEN	3
#define BLUE	4
#define YELLOW	5
#define CYAN	6
#define MAGENTA 7

static float index_color[8][3] = {
    {0.00, 0.00, 0.00}, /* black */
    {0.99, 0.99, 0.99}, /* white */
    {0.99, 0.00, 0.00}, /* red */
    {0.00, 0.99, 0.00}, /* green */
    {0.00, 0.00, 0.99}, /* blue */
    {0.99, 0.99, 0.00}, /* yellow */
    {0.00, 0.99, 0.99}, /* cyan */
    {0.99, 0.00, 0.99}	/* magenta */
};

static PEXRenderer renderer;
static int	   quit_flag	  = 0;
static int	   interior_style = PEXInteriorStyleSolid;

static PEXCoord	 pt;
static PEXVector shift;
static float	 x_ang, y_ang, z_ang;
static PEXVector scale_vec;
static PEXMatrix bldmat[4];

struct face {
	PEXCoord  fixed;
	PEXVector shift;
	float	  xang, yang, zang;
	int	  color;
};

static PEXMatrix face_mat[6];

static struct face faces[6] = {
    /* front */
    {{0, 0, 0}, {0, 0, 10}, 0.0, 0.0, 0.0, RED},
    /* back */
    {{5, 10, 5}, {0, 0, 0}, 3.14, 0.0, 0.0, CYAN},
    /* right */
    {{5, 5, 5}, {0, 0, 0}, 0.0, 3.14 * 1.5, 0.0, GREEN},
    /* left */
    {{15, 5, 5}, {0, 0, 0}, 0.0, -3.14 * 1.5, 0.0, BLUE},
    /* bottom */
    {{5, 5, 5}, {0, 0, 0}, -1.5 * 3.14, 0.0, 0.0, YELLOW},
    /* top */
    {{5, 15, 5}, {0, 0, 0}, 1.5 * 3.14, 0.0, 0.0, MAGENTA}};

static PEXCoord square[4] = {
    {5, 5, 5}, {15, 5, 5}, {15, 15, 5}, {5, 15, 5}};

struct label {
	float x, y;
	char* text;
};

static struct label labels[6] = {
    {0.0, 0.52, " X Rotation"},
    {0.5, 0.58, " Y Rotation"},
    {0.5, 0.52, " Backfaces Culled"},
    {0.0, 0.02, " Z Rotation"},
    {0.5, 0.08, " XYZ Rotation"},
    {0.5, 0.02, " Frontfaces Culled"}};
static int num_labels = 6;

static float quad_origin[4][2] = {
    {0.0, 0.5}, {0.5, 0.5}, {0.0, 0.0}, {0.5, 0.0}};
static int quad_cull[4] = {
    PEXNone, PEXBackFaces, PEXNone, PEXFrontFaces};

static void
set_color(int which, int index) {
	PEXColor color;

	color.rgb.red	= index_color[index][0];
	color.rgb.green = index_color[index][1];
	color.rgb.blue	= index_color[index][2];
	if(which == 0)
		PEXSetSurfaceColor(appl_display, renderer, PEXOCRender,
				   PEXColorTypeRGB, &color);
	else if(which == 1)
		PEXSetLineColor(appl_display, renderer, PEXOCRender,
				PEXColorTypeRGB, &color);
	else
		PEXSetTextColor(appl_display, renderer, PEXOCRender,
				PEXColorTypeRGB, &color);
}

static void
identity(PEXMatrix mat) {
	memset(mat, 0, sizeof(PEXMatrix));
	mat[0][0] = mat[1][1] = mat[2][2] = mat[3][3] = 1.0;
}

static void
load_box(void) {
	PEXVector one;
	int	  i;

	one.x = one.y = one.z = 1.0;
	for(i = 0; i < 6; i++)
		PEXBuildTransform(&faces[i].fixed, &faces[i].shift,
				  faces[i].xang, faces[i].yang, faces[i].zang, &one,
				  face_mat[i]);
}

static void
draw_overlay(void) {
	PEXMatrix mat;
	PEXCoord  line[2];
	PEXCoord  origin;
	PEXVector v1, v2;
	int	  i;

	PEXSetViewIndex(appl_display, renderer, PEXOCRender, 0);
	identity(mat);
	PEXSetGlobalTransform(appl_display, renderer, PEXOCRender, mat);
	PEXSetLocalTransform(appl_display, renderer, PEXOCRender,
			     PEXReplace, mat);
	PEXSetFacetCullingMode(appl_display, renderer, PEXOCRender,
			       PEXNone);
	PEXSetLineWidth(appl_display, renderer, PEXOCRender, 3.0);
	set_color(1, WHITE);
	line[0].x = 0.5;
	line[0].y = 0.0;
	line[0].z = 0.99;
	line[1].x = 0.5;
	line[1].y = 1.0;
	line[1].z = 0.99;
	PEXPolyline(appl_display, renderer, PEXOCRender, 2, line);
	line[0].x = 0.0;
	line[0].y = 0.5;
	line[1].x = 1.0;
	line[1].y = 0.5;
	PEXPolyline(appl_display, renderer, PEXOCRender, 2, line);
	PEXSetLineWidth(appl_display, renderer, PEXOCRender, 1.0);
	set_color(2, YELLOW);
	PEXSetTextFontIndex(appl_display, renderer, PEXOCRender, 1);
	PEXSetCharHeight(appl_display, renderer, PEXOCRender, 0.025);
	v1.x = 1.0;
	v1.y = 0.0;
	v1.z = 0.0;
	v2.x = 0.0;
	v2.y = 1.0;
	v2.z = 0.0;
	for(i = 0; i < num_labels; i++) {
		origin.x = labels[i].x;
		origin.y = labels[i].y;
		origin.z = 0.99;
		PEXText(appl_display, renderer, PEXOCRender, &origin,
			&v1, &v2, strlen(labels[i].text), labels[i].text);
	}
}

static void
draw_frame(void) {
	int i, j;

	PEXBeginRendering(appl_display, appl_window, renderer);
	draw_overlay();
	for(i = 0; i < 4; i++) {
		PEXSetViewIndex(appl_display, renderer, PEXOCRender,
				i + 1);
		PEXSetFacetCullingMode(appl_display, renderer,
				       PEXOCRender, quad_cull[i]);
		PEXSetInteriorStyle(appl_display, renderer, PEXOCRender,
				    interior_style);
		PEXSetGlobalTransform(appl_display, renderer,
				      PEXOCRender, bldmat[i]);
		for(j = 0; j < 6; j++) {
			PEXSetLocalTransform(appl_display, renderer,
					     PEXOCRender, PEXReplace, face_mat[j]);
			set_color(0, faces[j].color);
			PEXFillArea(appl_display, renderer, PEXOCRender,
				    PEXShapeConvex, 1, 4, square);
		}
	}
	PEXEndRendering(appl_display, renderer, 1);
	XFlush(appl_display);
}

static void
check_events(void) {
	XEvent event;

	while(XPending(appl_display)) {
		XNextEvent(appl_display, &event);
		if(event.type == KeyPress || event.type == ButtonPress)
			quit_flag = 1;
	}
}

static void
frame(void) {
	draw_frame();
	usleep(30000);
	check_events();
}

static void
rotate_views(void) {
	float theta;
	int   i;

	pt.x	    = 10.;
	pt.y	    = 10.;
	pt.z	    = 10.;
	shift.x	    = 0;
	shift.y	    = 0;
	shift.z	    = 0;
	scale_vec.x = 1.0;
	scale_vec.y = 1.0;
	scale_vec.z = 1.0;
	for(i = 0; i < 4; i++)
		identity(bldmat[i]);

	for(theta = 0; theta < 4 * M_PI && !quit_flag; theta += .4) {
		x_ang = theta;
		y_ang = 0;
		z_ang = 0;
		PEXBuildTransform(&pt, &shift, x_ang, y_ang, z_ang,
				  &scale_vec, bldmat[0]);
		x_ang = 0;
		y_ang = theta;
		PEXBuildTransform(&pt, &shift, x_ang, y_ang, z_ang,
				  &scale_vec, bldmat[1]);
		y_ang = 0;
		z_ang = theta;
		PEXBuildTransform(&pt, &shift, x_ang, y_ang, z_ang,
				  &scale_vec, bldmat[2]);
		x_ang = theta;
		y_ang = theta;
		z_ang = theta;
		PEXBuildTransform(&pt, &shift, x_ang, y_ang, z_ang,
				  &scale_vec, bldmat[3]);
		frame();
	}
}

static void
scale_views(float scale_factor) {
	float i;
	int   j;

	for(i = 1; i < 4 && !quit_flag; i += .2) {
		scale_vec.x = scale_vec.x * scale_factor;
		scale_vec.y = scale_vec.y * scale_factor;
		scale_vec.z = scale_vec.z * scale_factor;
		for(j = 0; j < 4; j++)
			PEXBuildTransform(&pt, &shift, x_ang, y_ang,
					  z_ang, &scale_vec, bldmat[j]);
		frame();
	}
}

static void
relabel_quadrants(void) {
	labels[0].x    = 0;
	labels[0].y    = .52;
	labels[0].text = " Zooming ";
	labels[1].x    = .5;
	labels[1].y    = .52;
	labels[1].text = " Zooming ";
	labels[2].x    = 0;
	labels[2].y    = .02;
	labels[2].text = " Zooming ";
	labels[3].x    = .5;
	labels[3].y    = .02;
	labels[3].text = " Zooming ";
	num_labels     = 4;
}

static int
mask_bits(unsigned long mask, unsigned long* mult) {
	int bits = 0;

	*mult = 1;
	while(mask && !(mask & 1)) {
		mask >>= 1;
		*mult <<= 1;
	}
	while(mask & 1) {
		mask >>= 1;
		bits++;
	}
	return bits;
}

static PEXLookupTable
make_color_approx(void) {
	PEXLookupTable	    table;
	PEXColorApproxEntry entry;

	memset(&entry, 0, sizeof(entry));
	entry.type    = PEXColorSpace;
	entry.model   = PEXColorApproxRGB;
	entry.weight1 = entry.weight2 = entry.weight3 = 1.0;
	if(appl_visual->class == TrueColor ||
	   appl_visual->class == DirectColor) {
		int	      rb, gb, bb;
		unsigned long rm, gm, bm;

		rb		 = mask_bits(appl_visual->red_mask, &rm);
		gb		 = mask_bits(appl_visual->green_mask, &gm);
		bb		 = mask_bits(appl_visual->blue_mask, &bm);
		entry.max1	 = (1 << rb) - 1;
		entry.max2	 = (1 << gb) - 1;
		entry.max3	 = (1 << bb) - 1;
		entry.mult1	 = rm;
		entry.mult2	 = gm;
		entry.mult3	 = bm;
		entry.base_pixel = 0;
	} else if(appl_depth == 1) {
		entry.type	 = PEXColorRange;
		entry.max1	 = 1;
		entry.mult1	 = 2;
		entry.weight1	 = 0.299;
		entry.weight2	 = 0.587;
		entry.weight3	 = 0.114;
		entry.base_pixel = 0;
	} else {
		unsigned long pixels[216];
		XColor	      colors[216];
		int	      r, g, b, i;

		if(!XAllocColorCells(appl_display, appl_cmap, False,
				     NULL, 0, pixels, 216)) {
			fprintf(stderr,
				"auto_box: cannot allocate colour cube\n");
			exit(1);
		}
		i = 0;
		for(b = 0; b < 6; b++)
			for(g = 0; g < 6; g++)
				for(r = 0; r < 6; r++) {
					colors[i].pixel = pixels[0] + i;
					colors[i].red	= r * 65535 / 5;
					colors[i].green = g * 65535 / 5;
					colors[i].blue	= b * 65535 / 5;
					colors[i].flags =
					    DoRed | DoGreen | DoBlue;
					i++;
				}
		XStoreColors(appl_display, appl_cmap, colors, 216);
		entry.max1 = entry.max2 = entry.max3 = 5;
		entry.mult1			     = 1;
		entry.mult2			     = 6;
		entry.mult3			     = 36;
		entry.base_pixel		     = pixels[0];
	}
	table = PEXCreateLookupTable(appl_display, appl_window,
				     PEXLUTColorApprox);
	PEXSetTableEntries(appl_display, table, 0, 1, PEXLUTColorApprox,
			   (PEXPointer)&entry);
	return table;
}

static PEXLookupTable
make_view_table(void) {
	PEXLookupTable table;
	PEXViewEntry   view[4];
	PEXCoord       from, to;
	PEXVector      up;
	int	       i, j;

	from.x = 1.0;
	from.y = 1.0;
	from.z = 1.0;
	to.x = to.y = to.z = 0.0;
	up.x		   = 0.0;
	up.y		   = 1.0;
	up.z		   = 0.0;
	for(i = 0; i < 4; i++) {
		memset(&view[i], 0, sizeof(view[i]));
		view[i].clip_flags	  = PEXClippingAll;
		view[i].clip_limits.min.x = quad_origin[i][0];
		view[i].clip_limits.min.y = quad_origin[i][1];
		view[i].clip_limits.min.z = 0.0;
		view[i].clip_limits.max.x = quad_origin[i][0] + 0.5;
		view[i].clip_limits.max.y = quad_origin[i][1] + 0.5;
		view[i].clip_limits.max.z = 1.0;
		if(PEXLookAtViewMatrix(&from, &to, &up,
				       view[i].orientation)) {
			fprintf(stderr, "auto_box: bad view vectors\n");
			exit(1);
		}
		if(PEXPerspProjMatrix(2.0 * atan(20.0 / 1000.0), 1000.0,
				      1.0, 40.0, -40.0, view[i].mapping)) {
			fprintf(stderr, "auto_box: bad projection\n");
			exit(1);
		}
		for(j = 0; j < 4; j++) {
			view[i].mapping[0][j] = 0.5 * view[i].mapping[0][j] + quad_origin[i][0] * view[i].mapping[3][j];
			view[i].mapping[1][j] = 0.5 * view[i].mapping[1][j] + quad_origin[i][1] * view[i].mapping[3][j];
		}
	}
	table = PEXCreateLookupTable(appl_display, appl_window,
				     PEXLUTView);
	PEXSetTableEntries(appl_display, table, 1, 4, PEXLUTView,
			   (PEXPointer)view);
	return table;
}

static PEXLookupTable
make_font_table(void) {
	PEXLookupTable	 table;
	PEXTextFontEntry entry;
	PEXFont		 fonts[1];
	PEXFont		 font;

	font = PEXLoadFont(appl_display, "Roman");
	if(!font)
		return 0;
	fonts[0] = font;
	memset(&entry, 0, sizeof(entry));
	entry.count = 1;
	entry.fonts = fonts;
	table	    = PEXCreateLookupTable(appl_display, appl_window,
					   PEXLUTTextFont);
	PEXSetTableEntries(appl_display, table, 1, 1, PEXLUTTextFont,
			   (PEXPointer)&entry);
	return table;
}

static void
init_pex(void) {
	PEXExtensionInfo*     info;
	PEXRendererAttributes attrs;
	PEXLookupTable	      font_table;
	char		      err[PEXErrorStringLength];
	int		      i;

	if(PEXInitialize(appl_display, &info, sizeof(err), err)) {
		fprintf(stderr, "auto_box: PEXInitialize failed: %s\n",
			err);
		exit(1);
	}
	memset(&attrs, 0, sizeof(attrs));
	attrs.color_approx_table	       = make_color_approx();
	attrs.view_table		       = make_view_table();
	font_table			       = make_font_table();
	attrs.text_font_table		       = font_table;
	attrs.background_color.type	       = PEXColorTypeRGB;
	attrs.background_color.value.rgb.red   = 0.0;
	attrs.background_color.value.rgb.green = 0.0;
	attrs.background_color.value.rgb.blue  = 0.0;
	attrs.clear_image		       = True;
	attrs.hlhsr_mode		       = PEXHLHSRZBuffer;
	renderer			       = PEXCreateRenderer(appl_display, appl_window,
								   PEXRAColorApproxTable | PEXRAViewTable |
								       PEXRATextFontTable | PEXRABackgroundColor |
								       PEXRAClearImage | PEXRAHLHSRMode,
								   &attrs);
	if(renderer == 0) {
		fprintf(stderr, "auto_box: PEXCreateRenderer failed\n");
		exit(1);
	}
	for(i = 0; i < 4; i++)
		identity(bldmat[i]);
	load_box();
}

static void
draw_image(void) {
	printf("auto_box: rotating (solid)\n");
	fflush(stdout);
	rotate_views();
	if(quit_flag)
		return;
	interior_style = PEXInteriorStyleHollow;
	printf("auto_box: rotating (hollow)\n");
	fflush(stdout);
	rotate_views();
	if(quit_flag)
		return;
	relabel_quadrants();
	printf("auto_box: zooming\n");
	fflush(stdout);
	scale_views(.5);
	if(quit_flag)
		return;
	scale_views(2.0);
	if(quit_flag)
		return;
	draw_frame();
}

int main(void) {
	init_window();
	init_pex();
	draw_image();
	if(!quit_flag)
		sleep(5);
	PEXFreeRenderer(appl_display, renderer);
	XCloseDisplay(appl_display);
	return 0;
}
