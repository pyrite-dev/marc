#include <sys/fb.h>
#include <sys/ioctl.h>
#include <sys/fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

int fd;
struct fb_info fi;
unsigned char* px;

#define DO_TRANSLATE(b, out, x) \
	if(bytes == b){ \
		out |= ((int)x * ((1 << fi.x ## _mask_size) - 1) / 255) << fi.x ## _mask_pos;\
	}

#define COLOR_TO_PIXEL(x) \
	DO_TRANSLATE(2, p16, x) \
	DO_TRANSLATE(4, p32, x)

int gimme_bytes(void){
	if(fi.bpp == 15 || fi.bpp == 16){
		return 2;
	}else if(fi.bpp == 24 || fi.bpp == 32){
		return 4;
	}
	return 0;
}

typedef struct RGBColor {
	int r;
	int g;
	int b;
} RGBColor;

void hsv2rgb(RGBColor* color, float H, float S, float V) {
	float r, g, b;

	float h = H / 360;
	float s = S / 100;
	float v = V / 100;

	int i = (int)(h * 6);
	float f = h * 6 - i;
	float p = v * (1 - s);
	float q = v * (1 - f * s);
	float t = v * (1 - (1 - f) * s);

	switch (i % 6) {
		case 0: r = v, g = t, b = p; break;
		case 1: r = q, g = v, b = p; break;
		case 2: r = p, g = v, b = t; break;
		case 3: r = p, g = q, b = v; break;
		case 4: r = t, g = p, b = v; break;
		case 5: r = v, g = p, b = q; break;
	}

	color->r = r * 255;
	color->g = g * 255;
	color->b = b * 255;
}

void put_pixel(int x, int y, unsigned char red, unsigned char green, unsigned char blue){
	unsigned int p32 = 0;
	unsigned short p16 = 0;
	int bytes = gimme_bytes();
	int n;	

	COLOR_TO_PIXEL(red);
	COLOR_TO_PIXEL(green);
	COLOR_TO_PIXEL(blue);

	n = (x + y * fi.width) * bytes;

	if(bytes == 2){
		memcpy(px + n, &p16, sizeof(p16));
	}else if(bytes == 4){
		memcpy(px + n, &p32, sizeof(p32));
	}
}

void flush_all(void){
	write(fd, px, fi.width * fi.height * gimme_bytes());
}

int main(int argc, char** argv){
	int x, y;

	if(argc != 2){
		fprintf(stderr, "Usage: %s fbdevice\n", argv[0]);
		return 1;
	}

	fd = open(argv[1], O_RDWR);

	if(ioctl(fd, FBIOGETINFO, &fi) < 0){
		fprintf(stderr, "What you specified is probably not a framebuffer\n");
		return 1;
	}

	if(fi.red_mask_pos == 0){
		fprintf(stderr, "I need non-palette framebuffer\n");
		return 1;
	}

	px = malloc(fi.width * fi.height * gimme_bytes());

	for(y = 0; y < fi.height; y++){
		for(x = 0; x < fi.width; x++){
			RGBColor c;

			hsv2rgb(&c, (x + y) % 360, 100, 100);
			put_pixel(x, y, c.r, c.g, c.b);
		}
	}

	flush_all();

	sleep(5);
}
