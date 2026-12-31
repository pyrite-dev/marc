#include <sys/device.h>
#include <sys/io.h>
#include <sys/vm86.h>
#include <machine/pmap.h>

#include "fb.h"
#include <sys/fbdev.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VBE_INFO_SEG 0x7100
#define VBE_MODE_SEG 0x7200

struct vbe_info {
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
	unsigned short win_granularity; /* KB */
	unsigned short win_size;	/* KB */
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

struct vbe_softc {
	struct fb_transport transport;

	unsigned int win_base;
	unsigned int win_size; /* bytes */
	unsigned int win_gran; /* bytes */
	int	     cur_bank;
	int	     et4000;
	unsigned int lfb_base; /* 0 = banked window */
	unsigned int fb_size;
};

static int vbe_bios(unsigned int eax, unsigned int ebx, unsigned int ecx, unsigned int edx, unsigned short seg) {
	struct vm86_bios_regs regs;

	memset(&regs, 0, sizeof(regs));
	regs.eax = eax;
	regs.ebx = ebx;
	regs.ecx = ecx;
	regs.edx = edx;
	regs.ds	 = seg;
	regs.es	 = seg;
	regs.edi = 0;

	if(vm86_bios_int(0x10, &regs) != 0) return -1;
	if((regs.eax & 0xffff) != 0x004f) return -1;

	return 0;
}

static int vbe_get_info(struct vbe_info* info) {
	struct vbe_info* low = (struct vbe_info*)(VBE_INFO_SEG << 4);

	memset(low, 0, sizeof(*low));
	memcpy(low->signature, "VBE2", 4);

	if(vbe_bios(0x4f00, 0, 0, 0, VBE_INFO_SEG) != 0) return -1;
	if(memcmp(low->signature, "VESA", 4) != 0) return -1;

	memcpy(info, low, sizeof(*info));
	return 0;
}

static int vbe_get_mode_info(int mode, struct vbe_mode_info* info) {
	struct vbe_mode_info* low = (struct vbe_mode_info*)(VBE_MODE_SEG << 4);

	memset(low, 0, sizeof(*low));

	if(vbe_bios(0x4f01, 0, (unsigned int)mode, 0, VBE_MODE_SEG) != 0) return -1;

	memcpy(info, low, sizeof(*info));
	return 0;
}

static int vbe_mode_usable(const struct vbe_mode_info* info, int width, int height, int bpp) {
	if((info->mode_attributes & 0x19) != 0x19) return 0; /* supported, color, graphics */
	if(info->x_resolution != width || info->y_resolution != height) return 0;
	if(info->bits_per_pixel != bpp) return 0;
	if(info->number_of_planes != 1) return 0;
	if(bpp == 8 && info->memory_model != 4) return 0;  /* packed pixel */
	if(bpp >= 16 && info->memory_model != 6) return 0; /* direct color */
	if((info->mode_attributes & 0x80) == 0 || info->phys_base_ptr == 0) {
		/* no linear framebuffer: banked window must work */
		if((info->win_a_attributes & 0x07) != 0x07) return 0; /* exists, readable, writable */
		if(info->win_size == 0 || info->win_granularity == 0) return 0;
		if(info->win_a_segment == 0) return 0;
	}
	if(info->bytes_per_scanline < width * (bpp / 8)) return 0;

	return 1;
}

static int vbe_set_bank(struct vbe_softc* softc, int bank) {
	if(bank == softc->cur_bank) return 0;
	if(softc->et4000) {
		outb(0x3cd, (unsigned char)((bank << 4) | bank));
		softc->cur_bank = bank;
		return 0;
	}
	if(vbe_bios(0x4f05, 0, 0, (unsigned int)bank, 0) != 0) return -1;

	softc->cur_bank = bank;
	return 0;
}

static int vbe_write(struct device* fb, unsigned int offset, const unsigned char* data, unsigned int len) {
	struct vbe_softc* softc = fb->softc;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;
	if(softc->lfb_base != 0) {

		memcpy((void*)(softc->lfb_base + offset), data, len);
		return 0;
	}

	while(len > 0) {
		unsigned int win_off = offset % softc->win_size;
		unsigned int n	     = softc->win_size - win_off;
		int	     bank    = (int)((offset - win_off) / softc->win_gran);

		if(n > len) n = len;
		if(vbe_set_bank(softc, bank) != 0) return -1;

		memcpy((void*)(softc->win_base + win_off), data, n);

		offset += n;
		data += n;
		len -= n;
	}

	return 0;
}

static int vbe_read(struct device* fb, unsigned int offset, unsigned char* data, unsigned int len) {
	struct vbe_softc* softc = fb->softc;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;
	if(softc->lfb_base != 0) {
		memcpy(data, (void*)(softc->lfb_base + offset), len);
		return 0;
	}

	while(len > 0) {
		unsigned int win_off = offset % softc->win_size;
		unsigned int n	     = softc->win_size - win_off;
		int	     bank    = (int)((offset - win_off) / softc->win_gran);

		if(n > len) n = len;
		if(vbe_set_bank(softc, bank) != 0) return -1;

		memcpy(data, (void*)(softc->win_base + win_off), n);

		offset += n;
		data += n;
		len -= n;
	}

	return 0;
}

static int vbe_set_palette(struct device* fb, int index, int r, int g, int b) {
	outb(0x3c8, (unsigned char)index);
	outb(0x3c9, (unsigned char)(r >> 2));
	outb(0x3c9, (unsigned char)(g >> 2));
	outb(0x3c9, (unsigned char)(b >> 2));

	return 0;
}

static int vbe_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int et4000_rom(void) {
	unsigned char* rom = (unsigned char*)0xc0000;
	unsigned int   size, i;

	if(rom[0] != 0x55 || rom[1] != 0xaa || rom[2] == 0) return 0;

	size = (unsigned int)rom[2] * 512;
	if(size > 0x8000) size = 0x8000; /* VGA BIOS window, rest is other ROMs */

	for(i = 0; i + 5 <= size; i++) {
		if(memcmp(rom + i, "Tseng", 5) == 0) return 1;
	}
	return 0;
}

static int et4000_attach(struct device* self) {
	static const int      modes[][3] = {{0x38, 1024, 768}, {0x30, 800, 600}, {0x2e, 640, 480}};
	struct vm86_bios_regs regs;
	struct vbe_softc*     softc;
	unsigned char	      oldidx, old33, old3cd, vram;
	int		      i, ok, touched;

	if(!et4000_rom()) return -1;

	oldidx = inb(0x3d4);
	outb(0x3bf, 3); /* unlock Tseng extensions */
	outb(0x3d8, 0xa0);

	outb(0x3d4, 0x33);
	old33 = inb(0x3d5);
	outb(0x3d5, (unsigned char)(old33 ^ 0x0f));
	ok = inb(0x3d5) == (unsigned char)(old33 ^ 0x0f);
	outb(0x3d5, old33);
	if(!ok) goto fail;

	old3cd = inb(0x3cd);
	outb(0x3cd, 0x55);
	ok = inb(0x3cd) == 0x55;
	outb(0x3cd, old3cd);
	if(!ok) goto fail;

	outb(0x3d4, 0x37);
	vram = inb(0x3d5) & 3; /* 2 = 512K, 3 = 1M */
	outb(0x3d4, oldidx);

	touched = 0;
	for(i = 0; i < 3; i++) {
		if(i == 0 && vram < 3) continue;
		if(i == 1 && vram < 2) continue;

		memset(&regs, 0, sizeof(regs));
		regs.eax = (unsigned int)modes[i][0];
		if(vm86_bios_int(0x10, &regs) != 0) continue;
		touched = 1;

		memset(&regs, 0, sizeof(regs));
		regs.eax = 0x0f00;
		if(vm86_bios_int(0x10, &regs) != 0) continue;
		if((regs.eax & 0x7f) != (unsigned int)modes[i][0]) continue;
		break;
	}
	if(i >= 3) goto text;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) goto text;

	memset(softc, 0, sizeof(*softc));
	softc->et4000		     = 1;
	softc->fb_size		     = (unsigned int)(modes[i][1] * modes[i][2]);
	softc->transport.width	     = modes[i][1];
	softc->transport.height	     = modes[i][2];
	softc->transport.pitch	     = modes[i][1];
	softc->transport.bpp	     = 8;
	softc->transport.write	     = vbe_write;
	softc->transport.read	     = vbe_read;
	softc->transport.copy	     = NULL;
	softc->transport.set_palette = vbe_set_palette;
	softc->win_base		     = 0xa0000;
	softc->win_size		     = 65536;
	softc->win_gran		     = 65536;
	softc->cur_bank		     = -1;

	fb_register(self, &softc->transport);

	snprintf(self->desc, sizeof(self->desc), "%dx%dx8 ET4000 banked", modes[i][1], modes[i][2]);

	return 0;

text:
	if(touched) {
		memset(&regs, 0, sizeof(regs));
		regs.eax = 3;
		(void)vm86_bios_int(0x10, &regs);
	}
fail:
	outb(0x3d4, oldidx);
	outb(0x3d8, 0x29); /* relock Tseng extensions */
	outb(0x3bf, 1);
	return -1;
}

static int vbe_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	static const int     want[][3] = {{1024, 768, 16}, {800, 600, 16}, {640, 480, 16}, {1024, 768, 8}, {800, 600, 8}, {640, 480, 8}};
	struct vbe_info	     vbe;
	struct vbe_mode_info info;
	struct vbe_softc*    softc;
	unsigned short*	     modes;
	unsigned long	     list;
	int		     mode = -1;
	int		     i, w;

	if(vbe_get_info(&vbe) != 0) return et4000_attach(self);

	list  = ((vbe.video_mode_ptr & 0xffff0000UL) >> 12) + (vbe.video_mode_ptr & 0xffff);
	modes = (unsigned short*)list;

	for(w = 0; w < 6 && mode < 0; w++) {
		for(i = 0; i < 4096; i++) {
			if(modes[i] == 0xffff) break;
			if(vbe_get_mode_info(modes[i], &info) != 0) continue;
			if(!vbe_mode_usable(&info, want[w][0], want[w][1], want[w][2])) continue;

			mode = modes[i];
			break;
		}
	}

	if(mode < 0) return et4000_attach(self);

	{
		unsigned int fb_size = (unsigned int)info.bytes_per_scanline * (unsigned int)info.y_resolution;
		int	     use_lfb = vbe.version >= 0x0200 && (info.mode_attributes & 0x80) != 0 && info.phys_base_ptr != 0;

		if(use_lfb && pmap_map_kernel(info.phys_base_ptr, fb_size) != 0) use_lfb = 0;
		if(!use_lfb && ((info.win_a_attributes & 0x07) != 0x07 || info.win_size == 0 || info.win_a_segment == 0))
			return -1;
		if(vbe_bios(0x4f02, (unsigned int)mode | (use_lfb ? 0x4000 : 0), 0, 0, 0) != 0) {
			if(!use_lfb) return -1;

			if((info.win_a_attributes & 0x07) != 0x07 || info.win_size == 0 || info.win_a_segment == 0) return -1;
			if(vbe_bios(0x4f02, (unsigned int)mode, 0, 0, 0) != 0) return -1;

			use_lfb = 0;
		}

		self->softc = softc = malloc(sizeof(*softc));
		if(softc == NULL) return -1;

		memset(softc, 0, sizeof(*softc));
		softc->lfb_base = use_lfb ? info.phys_base_ptr : 0;
		softc->fb_size	= fb_size;
	}

	softc->transport.width	= info.x_resolution;
	softc->transport.height = info.y_resolution;
	softc->transport.pitch	= info.bytes_per_scanline;
	softc->transport.bpp	= info.bits_per_pixel;
	/* mask fields are only defined for direct color modes */
	if(info.bits_per_pixel >= 16) {
		softc->transport.red_mask_size	 = info.red_mask_size;
		softc->transport.red_mask_pos	 = info.red_mask_pos;
		softc->transport.green_mask_size = info.green_mask_size;
		softc->transport.green_mask_pos	 = info.green_mask_pos;
		softc->transport.blue_mask_size	 = info.blue_mask_size;
		softc->transport.blue_mask_pos	 = info.blue_mask_pos;
	}
	softc->transport.cell_h	   = 0;
	softc->transport.phys_base = softc->lfb_base;
	softc->transport.write	   = vbe_write;
	softc->transport.read	   = vbe_read;
	/* no copy: framebuffer reads are uncached and slow; fbcons redraws */
	softc->transport.copy	     = NULL;
	softc->transport.set_palette = vbe_set_palette;
	softc->win_base		     = (unsigned int)info.win_a_segment << 4;
	softc->win_size		     = (unsigned int)info.win_size * 1024;
	softc->win_gran		     = (unsigned int)info.win_granularity * 1024;
	softc->cur_bank		     = -1;

	fb_register(self, &softc->transport);

	snprintf(self->desc, sizeof(self->desc), "%dx%dx%d%s", softc->transport.width, softc->transport.height, softc->transport.bpp,
		 softc->lfb_base != 0 ? " LFB" : " banked");

	return 0;
}

static void vbe_detach(struct device* self) {
	free(self->softc);
}

struct device_driver vbe_driver = {
    "vbe",
    vbe_match,
    vbe_attach,
    NULL,
    vbe_detach,
    NULL};
