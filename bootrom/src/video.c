/* 640x480 RGB565 framebuffer for boot messages.
 *
 * Sources: PVR display register offsets (0xA05F8000 + 0x40 border colour,
 * 0x44/0x48 framebuffer config, 0x4C modulo, 0x50/0x54 field start, 0x5C
 * display size, 0xCC-0xF0 sync and window registers) and the 640x480 VGA
 * and NTSC timing values - KallistiOS (BSD-style KOS licence),
 * kernel/arch/dreamcast/hardware/video.c and include/dc/pvr/pvr_regs.h,
 * used as register documentation; the code below is written for this ROM.
 * Cable detection through SH-4 port A bits 8-9 - same KOS file, with the
 * port registers PCTRA/PDTRA from the SH7750 Hardware Manual.
 */
#include "bootrom.h"

#define PVR(o) REG32(0xA05F8000 + (o))
#define VRAM ((volatile u16 *)0xA5000000)

#define PCTRA 0xFF80002C
#define PDTRA 0xFF800030

enum { CABLE_VGA = 0, CABLE_RGB = 2, CABLE_COMPOSITE = 3 };

static int cable_type(void)
{
	REG32(PCTRA) = (REG32(PCTRA) & 0xFFF0FFFF) | 0x000A0000;	/* bits 8-9 input, pull-up */
	return (REG16(PDTRA) >> 8) & 3;
}

void video_init(void)
{
	int vga = cable_type() == CABLE_VGA;

	PVR(0xE8) |= 8;				/* blank while changing modes */
	PVR(0x44) &= ~1;			/* display off */
	PVR(0x40) = 0;				/* black border */

	PVR(0x44) = (1 << 2) | (vga ? (1 << 23) : 0);	/* RGB565 */
	PVR(0x48) = 1 | 8;			/* render format RGB565, dithered */
	PVR(0x4C) = SCREEN_W * 2 / 8;		/* line stride in 64-bit units */
	if (vga) {
		PVR(0x5C) = (1 << 20) | ((SCREEN_H - 1) << 10) | (SCREEN_W * 2 / 4 - 1);
		PVR(0xCC) = (21 << 16) | (260 << 1);
		PVR(0xD0) = 0x100;
		PVR(0xEC) = 172;
		PVR(0xF0) = (40 << 16) | 40;
	} else {				/* NTSC, interlaced */
		PVR(0x5C) = ((SCREEN_W * 2 / 4 + 1) << 20) | ((SCREEN_H / 2 - 1) << 10)
			  | (SCREEN_W * 2 / 4 - 1);
		PVR(0xCC) = (21 << 16) | 260;
		PVR(0xD0) = 0x150;
		PVR(0xEC) = 164;
		PVR(0xF0) = (18 << 16) | 18;
	}
	PVR(0xD4) = (126 << 16) | 837;		/* border window X */
	PVR(0xDC) = (36 << 16) | 516;		/* border window Y */
	PVR(0xD8) = (524 << 16) | 857;		/* scanlines, clocks per line */
	PVR(0xE8) &= ~0x100;			/* no pixel doubling */
	PVR(0x50) = 0;				/* framebuffer at the start of VRAM */
	PVR(0x54) = SCREEN_W * 2;		/* odd field one line in */

	video_clear(0);
	PVR(0xE8) &= ~8;			/* unblank */
	PVR(0x44) |= 1;				/* display on */
}

void video_fill(int x, int y, int w, int h, u16 color)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > SCREEN_W) w = SCREEN_W - x;
	if (y + h > SCREEN_H) h = SCREEN_H - y;
	for (int j = 0; j < h; j++) {
		volatile u16 *p = VRAM + (y + j) * SCREEN_W + x;
		for (int i = 0; i < w; i++)
			p[i] = color;
	}
}

void video_clear(u16 color)
{
	video_fill(0, 0, SCREEN_W, SCREEN_H, color);
}

int video_text_width(const char *s, int scale)
{
	return (int)strlen(s) * 6 * scale - scale;
}

void video_text(int x, int y, const char *s, u16 color, int scale)
{
	for (; *s; s++, x += 6 * scale) {
		const u8 *g = font_glyph(*s);
		for (int row = 0; row < 7; row++)
			for (int col = 0; col < 5; col++)
				if (g[row] & (0x10 >> col))
					video_fill(x + col * scale, y + row * scale, scale, scale, color);
	}
}
