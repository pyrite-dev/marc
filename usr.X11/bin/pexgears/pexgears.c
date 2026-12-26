#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/time.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/PEX5/PEXlib.h>

#define WIN_W	   300
#define WIN_H	   300
#define MAX_TEETH  20
#define MAX_FACETS 320
#define NUM_GEARS  3
#define PI	   3.14159265358979
#define DEG	   (PI / 180.0)

typedef struct {
	PEXCoord v[4];
} Facet;

typedef struct {
	double inner; /* hole radius */
	double outer; /* pitch radius */
	double width;
	int    teeth;
	double depth; /* tooth depth */
	double x, y;  /* centre */
	double ratio; /* rotation vs gear 1 */
	double phase; /* degrees */
	float  color[3];
} Gear;

static Facet gear_facets[NUM_GEARS][MAX_FACETS];
static int   gear_nfacets[NUM_GEARS];

static Gear gears[NUM_GEARS] = {
    {1.0, 4.0, 1.0, 20, 0.7, -3.0, -2.0, 1.0, 0.0, {0.8, 0.1, 0.0}},
    {0.5, 2.0, 2.0, 10, 0.7, 3.1, -2.0, -2.0, -9.0, {0.0, 0.8, 0.2}},
    {1.3, 2.0, 0.5, 10, 0.7, -3.1, 4.2, -2.0, -25.0, {0.2, 0.2, 1.0}}};

static Display*	      display;
static Window	      window;
static Pixmap	      pixmap;
static GC	      gc;
static int	      depth;
static Visual*	      visual;
static Colormap	      cmap;
static int	      win_w = WIN_W;
static int	      win_h = WIN_H;
static PEXRenderer    renderer;
static PEXLookupTable view_table;
static double	      view_rotx = 20.0;
static double	      view_roty = 30.0;
static double	      view_rotz = 0.0;

static void
die(const char* msg) {
	fprintf(stderr, "pexgears: %s\n", msg);
	exit(1);
}

static double
now_sec(void) {
	struct timeval tv;

	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec * 0.000001;
}

static void
add_facet(Facet* facets, int* count, PEXCoord* a, PEXCoord* b,
	  PEXCoord* c, PEXCoord* d) {
	Facet* f;

	if(*count >= MAX_FACETS)
		die("too many facets");
	f = &facets[(*count)++];
	memcpy(&f->v[0], a, sizeof(PEXCoord));
	memcpy(&f->v[1], b, sizeof(PEXCoord));
	memcpy(&f->v[2], c, sizeof(PEXCoord));
	memcpy(&f->v[3], d, sizeof(PEXCoord));
}

static void
polar(PEXCoord* p, double r, double angle, double z) {
	p->x = r * cos(angle);
	p->y = r * sin(angle);
	p->z = z;
}

static void
build_gear(Gear* g, Facet* facets, int* count) {
	PEXCoord prof[MAX_TEETH * 4];
	PEXCoord hole[MAX_TEETH * 4];
	double	 r1, r2, pitch, angle, zf, zb;
	int	 i, j, n, seg;

	r1    = g->outer - g->depth * 0.5;
	r2    = g->outer + g->depth * 0.5;
	pitch = 2.0 * PI / g->teeth;
	zf    = g->width * 0.5;
	zb    = -zf;
	n     = g->teeth * 4;
	for(i = 0; i < g->teeth; i++) {
		angle = i * pitch;
		polar(&prof[i * 4 + 0], r1, angle, 0.0);
		polar(&prof[i * 4 + 1], r2, angle + pitch * 0.25, 0.0);
		polar(&prof[i * 4 + 2], r2, angle + pitch * 0.5, 0.0);
		polar(&prof[i * 4 + 3], r1, angle + pitch * 0.75, 0.0);
	}
	for(i = 0; i < n; i++) {
		angle = atan2(prof[i].y, prof[i].x);
		polar(&hole[i], g->inner, angle, 0.0);
	}
	for(i = 0; i < n; i++) {
		PEXCoord a, b, c, d;

		j = (i + 1) % n;
		/* front annulus */
		memcpy(&a, &hole[i], sizeof(PEXCoord));
		a.z = zf;
		memcpy(&b, &prof[i], sizeof(PEXCoord));
		b.z = zf;
		memcpy(&c, &prof[j], sizeof(PEXCoord));
		c.z = zf;
		memcpy(&d, &hole[j], sizeof(PEXCoord));
		d.z = zf;
		add_facet(facets, count, &a, &b, &c, &d);
		/* back annulus */
		memcpy(&a, &hole[i], sizeof(PEXCoord));
		a.z = zb;
		memcpy(&b, &hole[j], sizeof(PEXCoord));
		b.z = zb;
		memcpy(&c, &prof[j], sizeof(PEXCoord));
		c.z = zb;
		memcpy(&d, &prof[i], sizeof(PEXCoord));
		d.z = zb;
		add_facet(facets, count, &a, &b, &c, &d);
		/* outer tooth face */
		memcpy(&a, &prof[i], sizeof(PEXCoord));
		a.z = zb;
		memcpy(&b, &prof[j], sizeof(PEXCoord));
		b.z = zb;
		memcpy(&c, &prof[j], sizeof(PEXCoord));
		c.z = zf;
		memcpy(&d, &prof[i], sizeof(PEXCoord));
		d.z = zf;
		add_facet(facets, count, &a, &b, &c, &d);
	}
	/* hole wall */
	seg = g->teeth * 2;
	for(i = 0; i < seg; i++) {
		PEXCoord a, b, c, d;
		double	 a0, a1;

		a0 = i * 2.0 * PI / seg;
		a1 = (i + 1) * 2.0 * PI / seg;
		polar(&a, g->inner, a0, zf);
		polar(&b, g->inner, a1, zf);
		polar(&c, g->inner, a1, zb);
		polar(&d, g->inner, a0, zb);
		add_facet(facets, count, &a, &b, &c, &d);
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
	if(visual->class == TrueColor || visual->class == DirectColor) {
		int	      rb, gb, bb;
		unsigned long rm, gm, bm;

		rb		 = mask_bits(visual->red_mask, &rm);
		gb		 = mask_bits(visual->green_mask, &gm);
		bb		 = mask_bits(visual->blue_mask, &bm);
		entry.max1	 = (1 << rb) - 1;
		entry.max2	 = (1 << gb) - 1;
		entry.max3	 = (1 << bb) - 1;
		entry.mult1	 = rm;
		entry.mult2	 = gm;
		entry.mult3	 = bm;
		entry.base_pixel = 0;
	} else if(depth == 1) {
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

		if(!XAllocColorCells(display, cmap, False, NULL, 0,
				     pixels, 216))
			die("cannot allocate colour cube");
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
		XStoreColors(display, cmap, colors, 216);
		entry.max1 = entry.max2 = entry.max3 = 5;
		entry.mult1			     = 1;
		entry.mult2			     = 6;
		entry.mult3			     = 36;
		entry.base_pixel		     = pixels[0];
	}
	table = PEXCreateLookupTable(display, window, PEXLUTColorApprox);
	PEXSetTableEntries(display, table, 0, 1, PEXLUTColorApprox,
			   (PEXPointer)&entry);
	return table;
}

static void
update_view(void) {
	PEXViewEntry view;
	PEXCoord     from, to;
	PEXVector    up;
	double	     aspect;

	memset(&view, 0, sizeof(view));
	view.clip_flags		   = PEXClippingAll;
	view.clip_limits.min.x	   = view.clip_limits.min.y =
	    view.clip_limits.min.z = 0.0;
	view.clip_limits.max.x	   = view.clip_limits.max.y =
	    view.clip_limits.max.z = 1.0;
	from.x			   = 0.0;
	from.y			   = 0.0;
	from.z			   = 1.0;
	to.x = to.y = to.z = 0.0;
	up.x		   = 0.0;
	up.y		   = 1.0;
	up.z		   = 0.0;
	if(PEXLookAtViewMatrix(&from, &to, &up, view.orientation))
		die("bad view vectors");
	aspect = (double)win_w / (double)win_h;
	if(PEXPerspProjMatrix(2.0 * atan(0.185), 40.0, aspect,
			      10.0, -10.0, view.mapping))
		die("bad projection");
	PEXSetTableEntries(display, view_table, 1, 1, PEXLUTView,
			   (PEXPointer)&view);
}

static PEXLookupTable
make_light_table(void) {
	PEXLookupTable table;
	PEXLightEntry  entry[2];

	memset(entry, 0, sizeof(entry));
	entry[0].type		       = PEXLightAmbient;
	entry[0].color.type	       = PEXColorTypeRGB;
	entry[0].color.value.rgb.red   = 0.35;
	entry[0].color.value.rgb.green = 0.35;
	entry[0].color.value.rgb.blue  = 0.35;
	entry[1].type		       = PEXLightWCVector;
	entry[1].direction.x	       = -0.408;
	entry[1].direction.y	       = -0.408;
	entry[1].direction.z	       = -0.816;
	entry[1].color.type	       = PEXColorTypeRGB;
	entry[1].color.value.rgb.red   = 0.9;
	entry[1].color.value.rgb.green = 0.9;
	entry[1].color.value.rgb.blue  = 0.9;
	table			       = PEXCreateLookupTable(display, window, PEXLUTLight);
	PEXSetTableEntries(display, table, 1, 2, PEXLUTLight,
			   (PEXPointer)entry);
	return table;
}

static void
make_pixmap(void) {
	if(pixmap)
		XFreePixmap(display, pixmap);
	pixmap = XCreatePixmap(display, window, win_w, win_h, depth);
	if(!pixmap)
		die("cannot create pixmap");
}

static void
init_window(void) {
	XSetWindowAttributes xswa;
	int		     screen;

	display = XOpenDisplay(NULL);
	if(display == NULL)
		die("cannot open display");
	screen		   = DefaultScreen(display);
	depth		   = DefaultDepth(display, screen);
	visual		   = DefaultVisual(display, screen);
	cmap		   = DefaultColormap(display, screen);
	xswa.backing_store = NotUseful;
	xswa.event_mask	   = ExposureMask | StructureNotifyMask |
			  KeyPressMask | ButtonPressMask;
	xswa.background_pixel = BlackPixel(display, screen);
	xswa.border_pixel     = WhitePixel(display, screen);
	window		      = XCreateWindow(display, RootWindow(display, screen),
					      200, 200, WIN_W, WIN_H, 1, depth, InputOutput, visual,
					      CWEventMask | CWBackingStore | CWBorderPixel | CWBackPixel,
					      &xswa);
	XStoreName(display, window, "pexgears");
	XMapWindow(display, window);
	gc = XCreateGC(display, window, 0, NULL);
	make_pixmap();
	XFlush(display);
}

static void
init_pex(void) {
	PEXExtensionInfo*     info;
	PEXRendererAttributes attrs;
	char		      err[PEXErrorStringLength];
	int		      i;

	if(PEXInitialize(display, &info, sizeof(err), err)) {
		fprintf(stderr, "pexgears: PEXInitialize failed: %s\n",
			err);
		exit(1);
	}
	for(i = 0; i < NUM_GEARS; i++)
		build_gear(&gears[i], gear_facets[i], &gear_nfacets[i]);
	view_table = PEXCreateLookupTable(display, window, PEXLUTView);
	update_view();
	memset(&attrs, 0, sizeof(attrs));
	attrs.color_approx_table	       = make_color_approx();
	attrs.view_table		       = view_table;
	attrs.light_table		       = make_light_table();
	attrs.background_color.type	       = PEXColorTypeRGB;
	attrs.background_color.value.rgb.red   = 0.0;
	attrs.background_color.value.rgb.green = 0.0;
	attrs.background_color.value.rgb.blue  = 0.0;
	attrs.clear_image		       = True;
	attrs.clear_z			       = True;
	attrs.hlhsr_mode		       = PEXHLHSRZBuffer;
	renderer			       = PEXCreateRenderer(display, window,
								   PEXRAColorApproxTable | PEXRAViewTable | PEXRALightTable |
								       PEXRABackgroundColor | PEXRAClearImage | PEXRAClearZ |
								       PEXRAHLHSRMode,
								   &attrs);
	if(renderer == 0)
		die("PEXCreateRenderer failed");
}

static void
identity(PEXMatrix m) {
	memset(m, 0, sizeof(PEXMatrix));
	m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0;
}

static void
multiply(PEXMatrix out, PEXMatrix a, PEXMatrix b) {
	PEXMatrix t;
	int	  i, j, k;

	for(i = 0; i < 4; i++)
		for(j = 0; j < 4; j++) {
			t[i][j] = 0.0;
			for(k = 0; k < 4; k++)
				t[i][j] += a[i][k] * b[k][j];
		}
	memcpy(out, t, sizeof(PEXMatrix));
}

static void
rot_x(PEXMatrix m, double deg) {
	double c, s;

	c = cos(deg * DEG);
	s = sin(deg * DEG);
	identity(m);
	m[1][1] = c;
	m[1][2] = -s;
	m[2][1] = s;
	m[2][2] = c;
}

static void
rot_y(PEXMatrix m, double deg) {
	double c, s;

	c = cos(deg * DEG);
	s = sin(deg * DEG);
	identity(m);
	m[0][0] = c;
	m[0][2] = s;
	m[2][0] = -s;
	m[2][2] = c;
}

static void
rot_z(PEXMatrix m, double deg) {
	double c, s;

	c = cos(deg * DEG);
	s = sin(deg * DEG);
	identity(m);
	m[0][0] = c;
	m[0][1] = -s;
	m[1][0] = s;
	m[1][1] = c;
}

static void
draw_frame(double angle) {
	PEXMatrix		global, tmp, local;
	PEXReflectionAttributes refl;
	PEXTableIndex		lights[2];
	PEXColor		color;
	Gear*			g;
	int			i, j;

	PEXBeginRendering(display, pixmap, renderer);
	PEXSetViewIndex(display, renderer, PEXOCRender, 1);
	PEXSetInteriorStyle(display, renderer, PEXOCRender,
			    PEXInteriorStyleSolid);
	PEXSetFacetCullingMode(display, renderer, PEXOCRender,
			       PEXBackFaces);
	PEXSetReflectionModel(display, renderer, PEXOCRender,
			      PEXReflectionSpecular);
	PEXSetSurfaceInterpMethod(display, renderer, PEXOCRender,
				  PEXSurfaceInterpNone);
	memset(&refl, 0, sizeof(refl));
	refl.ambient			    = 1.0;
	refl.diffuse			    = 0.9;
	refl.specular			    = 0.3;
	refl.specular_conc		    = 12.0;
	refl.specular_color.type	    = PEXColorTypeRGB;
	refl.specular_color.value.rgb.red   = 1.0;
	refl.specular_color.value.rgb.green = 1.0;
	refl.specular_color.value.rgb.blue  = 1.0;
	PEXSetReflectionAttributes(display, renderer, PEXOCRender,
				   &refl);
	lights[0] = 1;
	lights[1] = 2;
	PEXSetLightSourceState(display, renderer, PEXOCRender,
			       2, lights, 0, NULL);
	rot_x(global, view_rotx);
	rot_y(tmp, view_roty);
	multiply(global, global, tmp);
	rot_z(tmp, view_rotz);
	multiply(global, global, tmp);
	PEXSetGlobalTransform(display, renderer, PEXOCRender, global);
	for(i = 0; i < NUM_GEARS; i++) {
		g = &gears[i];
		identity(local);
		local[0][3] = g->x;
		local[1][3] = g->y;
		rot_z(tmp, g->ratio * angle + g->phase);
		multiply(local, local, tmp);
		PEXSetLocalTransform(display, renderer, PEXOCRender,
				     PEXReplace, local);
		color.rgb.red	= g->color[0];
		color.rgb.green = g->color[1];
		color.rgb.blue	= g->color[2];
		PEXSetSurfaceColor(display, renderer, PEXOCRender,
				   PEXColorTypeRGB, &color);
		for(j = 0; j < gear_nfacets[i]; j++)
			PEXFillArea(display, renderer, PEXOCRender,
				    PEXShapeConvex, 1, 4, gear_facets[i][j].v);
	}
	PEXEndRendering(display, renderer, 1);
	XCopyArea(display, pixmap, window, gc, 0, 0, win_w, win_h,
		  0, 0);
	XFlush(display);
}

static int
handle_events(void) {
	XEvent event;
	KeySym key;

	while(XPending(display)) {
		XNextEvent(display, &event);
		if(event.type == ButtonPress)
			return 0;
		if(event.type == ConfigureNotify) {
			if(event.xconfigure.width != win_w ||
			   event.xconfigure.height != win_h) {
				win_w = event.xconfigure.width;
				win_h = event.xconfigure.height;
				make_pixmap();
				update_view();
			}
		} else if(event.type == Expose) {
			XCopyArea(display, pixmap, window, gc, 0, 0,
				  win_w, win_h, 0, 0);
			XFlush(display);
		} else if(event.type == KeyPress) {
			key = XLookupKeysym(&event.xkey, 0);
			if(key == XK_Escape || key == XK_q)
				return 0;
			if(key == XK_Up)
				view_rotx += 5.0;
			else if(key == XK_Down)
				view_rotx -= 5.0;
			else if(key == XK_Left)
				view_roty += 5.0;
			else if(key == XK_Right)
				view_roty -= 5.0;
			else if(key == XK_z)
				view_rotz += 5.0;
			else if(key == XK_Z)
				view_rotz -= 5.0;
		}
	}
	return 1;
}

int main(int argc, char* argv[]) {
	double start, last, t;
	long   frames;

	if(argc > 1) {
		fprintf(stderr, "usage: %s\n", argv[0]);
		return 1;
	}
	init_window();
	init_pex();
	start = last = now_sec();
	frames	     = 0;
	for(;;) {
		if(!handle_events())
			break;
		t = now_sec();
		draw_frame((t - start) * 90.0);
		frames++;
		if(t - last >= 5.0) {
			printf("%ld frames in %.3f seconds = %.3f FPS\n",
			       frames, t - last, frames / (t - last));
			fflush(stdout);
			frames = 0;
			last   = t;
		}
	}
	PEXFreeRenderer(display, renderer);
	XCloseDisplay(display);
	return 0;
}
