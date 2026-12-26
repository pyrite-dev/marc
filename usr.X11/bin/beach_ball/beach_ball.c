/* $XConsortium: beach_ball.c,v 5.6 91/07/12 18:04:11 hersh Exp $ */
/***********************************************************
Copyright 1989,1990, 1991 by Sun Microsystems, Inc. and the X Consortium.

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

/*
 * Copyright (c) 1989,1990, 1991 by M.I.T. and Sun Microsystems, Inc.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/PEX5/PEXlib.h>

extern int	facet_sphere(float radius, int num_lat, int num_long,
			     PEXCoord** facetlist);
extern void	init_window(void);
extern void	clock_reset(void);
extern void	clock_tick(void);
extern Display* appl_display;
extern Window	appl_window;
extern int	appl_depth;
extern Visual*	appl_visual;
extern Colormap appl_cmap;

#define MAX_SPHERES 100
#define WC_MIN	    -5.0
#define WC_MAX	    5.0
#define TIME_INC    1.0
#define VELOCITY    0.2

static float facet_color[6][3] = {
    {0.99, 0.00, 0.00}, /* red */
    {0.00, 0.99, 0.00}, /* green */
    {0.00, 0.00, 0.99}, /* blue */
    {0.99, 0.99, 0.00}, /* yellow */
    {0.99, 0.00, 0.99}, /* magenta */
    {0.00, 0.99, 0.99}	/* cyan */
};

typedef struct {
	PEXVector velocity;
	PEXCoord  position;
} Sphere_data;

static Sphere_data sphere_data[MAX_SPHERES];
static int	   sphere_count = 0;
static int	   num_spheres	= 1;
static double	   radius	= 1.0;
static PEXCoord*   facets;
static int	   num_facets;
static PEXRenderer renderer;

static void
random_velocity(PEXVector* v) {
	int    Xr, Yr;
	double Xv, Yv, Zv, XYv, V2;

	Xv = Yv = Zv = 0.0;
	V2	     = VELOCITY * VELOCITY;
	Xr	     = rand();
	/* 1/sqrt(3); pcc miscompiles VELOCITY / sqrt(3.0) */
	Xv = ((double)Xr / (double)RAND_MAX) * VELOCITY * 0.577350269;
	if(Xr % 2)
		Xv = -Xv;
	Yr = rand();
	Yv = ((double)Yr / (double)RAND_MAX) * sqrt(V2 - Xv * Xv);
	if(Yr % 2)
		Yv = -Yv;
	XYv = sqrt(Xv * Xv + Yv * Yv);
	if(XYv < VELOCITY) {
		Zv = sqrt(V2 - XYv * XYv);
		if(rand() % 2)
			Zv = -Zv;
	}
	v->x = Xv;
	v->y = Yv;
	v->z = Zv;
}

static void
add_sphere(void) {
	Sphere_data* data;

	if(sphere_count >= MAX_SPHERES)
		return;
	data		 = &sphere_data[sphere_count++];
	data->position.x = data->position.y = data->position.z = 0.0;
	random_velocity(&data->velocity);
}

#define NEW_RI(_v, _dt, _r) \
	{ \
		(_r) += (_v) * (_dt); \
		if((_r) >= WC_MAX) { \
			(_r) = 2.0 * WC_MAX - (_r); \
			(_v) = -(_v); \
		} else if((_r) <= WC_MIN) { \
			(_r) = 2.0 * WC_MIN - (_r); \
			(_v) = -(_v); \
		} \
	}

static void
move_spheres(void) {
	Sphere_data* data;
	int	     i;

	for(i = 0; i < sphere_count; i++) {
		data = &sphere_data[i];
		NEW_RI(data->velocity.x, TIME_INC, data->position.x)
		NEW_RI(data->velocity.y, TIME_INC, data->position.y)
		NEW_RI(data->velocity.z, TIME_INC, data->position.z)
	}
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
				"beach_ball: cannot allocate colour cube\n");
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
	PEXViewEntry   view;
	PEXCoord       from, to;
	PEXVector      up;

	memset(&view, 0, sizeof(view));
	view.clip_flags		   = PEXClippingAll;
	view.clip_limits.min.x	   = view.clip_limits.min.y =
	    view.clip_limits.min.z = 0.0;
	view.clip_limits.max.x	   = view.clip_limits.max.y =
	    view.clip_limits.max.z = 1.0;
	from.x			   = 0.680;
	from.y			   = -1.0;
	from.z			   = 0.260;
	to.x = to.y = to.z = 0.0;
	up.x		   = 0.0;
	up.y		   = 0.0;
	up.z		   = 1.0;
	if(PEXLookAtViewMatrix(&from, &to, &up, view.orientation)) {
		fprintf(stderr, "beach_ball: bad view vectors\n");
		exit(1);
	}
	if(PEXPerspProjMatrix(2.0 * atan(5.0 / 18.0), 30.0, 1.0,
			      10.0, -10.0, view.mapping)) {
		fprintf(stderr, "beach_ball: bad projection\n");
		exit(1);
	}
	table = PEXCreateLookupTable(appl_display, appl_window,
				     PEXLUTView);
	PEXSetTableEntries(appl_display, table, 1, 1, PEXLUTView,
			   (PEXPointer)&view);
	return table;
}

static void
init_pex(void) {
	PEXExtensionInfo*     info;
	PEXRendererAttributes attrs;
	char		      err[PEXErrorStringLength];
	int		      i;

	if(PEXInitialize(appl_display, &info, sizeof(err), err)) {
		fprintf(stderr, "beach_ball: PEXInitialize failed: %s\n",
			err);
		exit(1);
	}
	num_facets = facet_sphere(radius, 6, 8, &facets);
	if(num_facets <= 0) {
		fprintf(stderr, "beach_ball: facet_sphere failed\n");
		exit(1);
	}
	printf("numfacets = %d \n", num_facets);
	fflush(stdout);
	memset(&attrs, 0, sizeof(attrs));
	attrs.color_approx_table	       = make_color_approx();
	attrs.view_table		       = make_view_table();
	attrs.background_color.type	       = PEXColorTypeRGB;
	attrs.background_color.value.rgb.red   = 0.0;
	attrs.background_color.value.rgb.green = 0.0;
	attrs.background_color.value.rgb.blue  = 0.0;
	attrs.clear_image		       = True;
	attrs.hlhsr_mode		       = PEXHLHSRZBuffer;
	renderer			       = PEXCreateRenderer(appl_display, appl_window,
								   PEXRAColorApproxTable | PEXRAViewTable |
								       PEXRABackgroundColor | PEXRAClearImage | PEXRAHLHSRMode,
								   &attrs);
	if(renderer == 0) {
		fprintf(stderr, "beach_ball: PEXCreateRenderer failed\n");
		exit(1);
	}
	for(i = 0; i < num_spheres; i++)
		add_sphere();
}

static void
draw_frame(void) {
	PEXMatrix mat;
	PEXColor  color;
	int	  i, j;

	PEXBeginRendering(appl_display, appl_window, renderer);
	PEXSetViewIndex(appl_display, renderer, PEXOCRender, 1);
	PEXSetInteriorStyle(appl_display, renderer, PEXOCRender,
			    PEXInteriorStyleSolid);
	for(i = 0; i < sphere_count; i++) {
		memset(mat, 0, sizeof(mat));
		mat[0][0] = mat[1][1] = mat[2][2] = mat[3][3] = 1.0;
		mat[0][3]				      = sphere_data[i].position.x;
		mat[1][3]				      = sphere_data[i].position.y;
		mat[2][3]				      = sphere_data[i].position.z;
		PEXSetLocalTransform(appl_display, renderer,
				     PEXOCRender, PEXReplace, mat);
		for(j = 0; j < num_facets; j++) {
			color.rgb.red	= facet_color[j % 6][0];
			color.rgb.green = facet_color[j % 6][1];
			color.rgb.blue	= facet_color[j % 6][2];
			PEXSetSurfaceColor(appl_display, renderer,
					   PEXOCRender, PEXColorTypeRGB, &color);
			PEXFillArea(appl_display, renderer, PEXOCRender,
				    PEXShapeConvex, 1, 3, &facets[j * 3]);
		}
		XFlush(appl_display);
	}
	PEXEndRendering(appl_display, renderer, 1);
	XFlush(appl_display);
}

static void
draw_image(void) {
	XEvent event;

	clock_reset();
	for(;;) {
		while(XPending(appl_display)) {
			XNextEvent(appl_display, &event);
			if(event.type == KeyPress ||
			   event.type == ButtonPress)
				return;
		}
		move_spheres();
		draw_frame();
		clock_tick();
		usleep(30000);
	}
}

static void
handle_args(int argc, char* argv[]) {
	if(argc > 1)
		num_spheres = atoi(argv[1]);
	if(!num_spheres) {
		printf("%s: can't display 0 beach_balls\n", argv[0]);
		exit(1);
	}
	if(num_spheres > MAX_SPHERES)
		num_spheres = MAX_SPHERES;
}

int main(int argc, char* argv[]) {
	handle_args(argc, argv);
	init_window();
	init_pex();
	draw_image();
	PEXFreeRenderer(appl_display, renderer);
	XCloseDisplay(appl_display);
	return 0;
}
