#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <sys/cdefs.h>
#include <sys/vm86.h>

#define VBE_BUF_SEG 0x7100
#define VBE_BUF_LEN 512

#define VGA_FB 0xa0000

struct vesa_info {
	unsigned char  signature[4];
	unsigned short version;
	unsigned long  oem_string_ptr;
	unsigned char  capabilities[4];
	unsigned long  video_mode_ptr;
	unsigned short total_memory;
	unsigned short oem_software_rev;
	unsigned long  oem_vendor_name_ptr;
	unsigned long  oem_product_name_ptr;
	unsigned long  oem_product_rev_ptr;
	unsigned char  reserved[222];
	unsigned char  oem_data[256];
} __packed;

struct vbe_mode_info {
	unsigned short mode_attributes;
	unsigned char  win_a_attributes;
	unsigned char  win_b_attributes;
	unsigned short win_granularity;
	unsigned short win_size;
	unsigned short win_a_segment;
	unsigned short win_b_segment;
	unsigned long  win_func_ptr;
	unsigned short bytes_per_scanline;
	unsigned short x_resolution;
	unsigned short y_resolution;
	unsigned char  x_char_size;
	unsigned char  y_char_size;
	unsigned char  number_of_planes;
	unsigned char  bits_per_pixel;
	unsigned char  number_of_banks;
	unsigned char  memory_model;
	unsigned char  bank_size;
	unsigned char  number_of_image_pages;
	unsigned char  reserved_page;
	unsigned char  red_mask_size;
	unsigned char  red_mask_pos;
	unsigned char  green_mask_size;
	unsigned char  green_mask_pos;
	unsigned char  blue_mask_size;
	unsigned char  blue_mask_pos;
	unsigned char  reserved_mask_size;
	unsigned char  reserved_mask_pos;
	unsigned char  direct_color_mode_info;
	unsigned long  phys_base_ptr;
	unsigned long  offscreen_mem_offset;
	unsigned short offscreen_mem_size;
	unsigned char  reserved[206];
} __packed;

static int bios10(struct vm86_regs* regs, void* buffer, size_t buflen) {
	return vm86(0x10, regs, buffer, buflen);
}

static int vesa_get_info(struct vesa_info* info, int* present) {
	struct vm86_regs regs;

	*present = 0;
	memset(info, 0, sizeof(*info));
	memcpy(info->signature, "VBE2", 4);

	memset(&regs, 0, sizeof(regs));
	regs.eax = 0x4f00;
	regs.es	 = VBE_BUF_SEG;
	regs.ds	 = VBE_BUF_SEG;
	regs.fs	 = VBE_BUF_SEG;
	regs.gs	 = VBE_BUF_SEG;
	regs.edi = 0;

	if(bios10(&regs, info, sizeof(*info)) != 0) return -1;
	if((regs.eax & 0xff00) != 0) return -1;

	*present = 1;

	if(memcmp(info->signature, "VESA", 4) != 0) return 1;

	return 0;
}

static int vesa_get_mode_info(int mode, struct vbe_mode_info* info) {
	struct vm86_regs regs;

	memset(info, 0, sizeof(*info));

	memset(&regs, 0, sizeof(regs));
	regs.eax = 0x4f01;
	regs.ecx = mode;
	regs.es	 = VBE_BUF_SEG;
	regs.ds	 = VBE_BUF_SEG;
	regs.fs	 = VBE_BUF_SEG;
	regs.gs	 = VBE_BUF_SEG;
	regs.edi = 0;

	if(bios10(&regs, info, sizeof(*info)) != 0) return -1;
	if((regs.eax & 0xff00) != 0) return -1;

	return 0;
}

static int vesa_find_mode(struct vesa_info* vesa, int width, int height, int bpp, struct vbe_mode_info* info) {
	unsigned long	ptr   = vesa->video_mode_ptr;
	unsigned long	list  = ((ptr & 0xffff0000UL) >> 12) + (ptr & 0xffff);
	unsigned short* modes = (unsigned short*)list;
	int		i;

	for(i = 0; i < 4096; i++) {
		unsigned short mode = modes[i];

		if(mode == 0xffff) break;
		if(vesa_get_mode_info(mode, info) != 0) continue;

		if((info->mode_attributes & 0x19) != 0x19) continue;
		if(info->x_resolution != width || info->y_resolution != height) continue;
		if(info->number_of_planes != 1) continue;
		if(info->memory_model != 4) continue;
		if(info->bits_per_pixel != bpp) continue;

		return mode;
	}

	return -1;
}

static void vesa_standard_mode_101(struct vbe_mode_info* info) {
	memset(info, 0, sizeof(*info));

	info->mode_attributes	 = 0x19; /* supported, color, graphics */
	info->win_a_attributes	 = 0x07; /* exists, readable, writable */
	info->win_granularity	 = 64;	 /* KB */
	info->win_size		 = 64;	 /* KB */
	info->win_a_segment	 = 0xa000;
	info->bytes_per_scanline = 640;
	info->x_resolution	 = 640;
	info->y_resolution	 = 480;
	info->number_of_planes	 = 1;
	info->bits_per_pixel	 = 8;
	info->number_of_banks	 = 5;
	info->memory_model	 = 4; /* packed pixel */
	info->bank_size		 = 64;
}

static int vesa_set_mode(int mode) {
	struct vm86_regs regs;

	memset(&regs, 0, sizeof(regs));
	regs.eax = 0x4f02;
	regs.ebx = mode;

	if(bios10(&regs, NULL, 0) != 0) return -1;
	if((regs.eax & 0xff00) != 0) return -1;

	return 0;
}

static int vesa_set_bank(struct vbe_mode_info* info, int window, int bank) {
	struct vm86_regs regs;

	(void)info;

	memset(&regs, 0, sizeof(regs));
	regs.eax = 0x4f05;
	regs.ebx = window;
	regs.edx = bank;

	if(bios10(&regs, NULL, 0) != 0) return -1;
	if((regs.eax & 0xff00) != 0) return -1;

	return 0;
}

static void draw_vbe(struct vbe_mode_info* info) {
	unsigned int   granularity = (unsigned int)info->win_granularity * 1024;
	unsigned int   window_size = (unsigned int)info->win_size * 1024;
	unsigned int   window	   = (unsigned int)info->win_a_segment << 4;
	unsigned int   total	   = (unsigned int)info->x_resolution * info->y_resolution;
	unsigned int   bank	   = 0;
	unsigned int   pos	   = 0;
	unsigned char* fb;

	if(granularity == 0 || window_size == 0) return;

	if(window == 0) window = VGA_FB;

	fb = (unsigned char*)window;

	while(pos < total) {
		unsigned int todo = total - pos;
		unsigned int n	  = todo > window_size ? window_size : todo;
		unsigned int i;

		if(vesa_set_bank(info, 0, bank) != 0) return;

		for(i = 0; i < n; i++) {
			unsigned int pixel = pos + i;
			unsigned int x	   = pixel % info->x_resolution;
			unsigned int y	   = pixel / info->x_resolution;

			fb[i] = (unsigned char)((x ^ y) + (x >> 2));
		}

		pos += n;
		bank += window_size / granularity;
	}
}

static void draw_vga(void) {
	unsigned char* fb = (unsigned char*)VGA_FB;
	unsigned int   i;

	for(i = 0; i < 320 * 200; i++) {
		unsigned int x = i % 320;
		unsigned int y = i / 320;

		fb[i] = (unsigned char)((x >> 1) ^ (y >> 1));
	}
}

static int set_text_mode(void) {
	struct vm86_regs regs;

	memset(&regs, 0, sizeof(regs));
	regs.eax = 0x0003;

	return bios10(&regs, NULL, 0);
}

int main(void) {
	struct vesa_info     vesa;
	struct vbe_mode_info mode_info;
	int		     vbe_present = 0;
	int		     mode	 = -1;
	int		     graphics	 = 0;

	if(vesa_get_info(&vesa, &vbe_present) == 0) {
		mode = vesa_find_mode(&vesa, 640, 480, 8, &mode_info);

		if(mode >= 0) printf("v86demo: VBE %x.%x, mode %x 640x480x8\n", vesa.version >> 8, vesa.version & 0xff, mode);
	}

	if(mode < 0 && vbe_present) {
		/* Some VM86 paths do not return the info block; try the standard mode directly. */
		if(vesa_get_mode_info(0x0101, &mode_info) == 0 && (mode_info.mode_attributes & 0x19) == 0x19 &&
		   mode_info.x_resolution == 640 && mode_info.y_resolution == 480 && mode_info.number_of_planes == 1 &&
		   mode_info.memory_model == 4 && mode_info.bits_per_pixel == 8) {
			mode = 0x0101;
			printf("v86demo: VBE standard mode %x 640x480x8\n", mode);
		} else {
			/* VBE 1.2 standard mode 0x0101 description, used only when the BIOS cannot return it. */
			vesa_standard_mode_101(&mode_info);
			mode = 0x0101;
			printf("v86demo: VBE standard mode %x (built-in description)\n", mode);
		}
	}

	if(mode >= 0) {
		if(vesa_set_mode(mode) == 0) {
			graphics = 1;
			draw_vbe(&mode_info);
		}
	}

	if(!graphics && !vbe_present) printf("v86demo: VBE unavailable, using VGA mode 13h\n");

	if(!graphics) {
		struct vm86_regs regs;

		memset(&regs, 0, sizeof(regs));
		regs.eax = 0x0013; /* VGA 320x200x8 */

		if(bios10(&regs, NULL, 0) == 0) {
			graphics = 1;
			draw_vga();
		}
	}

	if(graphics) {
		sleep(2);
		set_text_mode();
		printf("\033[2J\033[H");
		printf("v86demo: done\n");
	} else {
		printf("v86demo: could not switch video mode\n");
	}

	return 0;
}
