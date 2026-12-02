/* Holly clean-room boot ROM: shared declarations. */
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int s32;
typedef unsigned long long u64;
typedef unsigned int size_t;

#define REG8(a)  (*(volatile u8 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define REG32(a) (*(volatile u32 *)(a))

/* Main RAM layout the boot ROM hands to a game (README.md, "Memory"). */
#define IPBIN_ADDR     0x8C008000u	/* IP.BIN, 32 KiB */
#define IPBIN_ENTRY    0xAC008300u	/* IP.BIN bootstrap, uncached alias */
#define FIRST_READ     0x8C010000u	/* boot file */
#define RAM_END        0x8D000000u	/* 16 MiB of main RAM */
#define SCRATCH        0x8CFC0000u	/* boot-time sector buffer, 128 KiB */

/* util.c */
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);

/* serial.c */
void serial_init(void);
void serial_putc(char c);
void serial_puts(const char *s);
void serial_hex(u32 v);
void serial_dec(u32 v);
void dbg(const char *fmt, ...);

/* video.c */
void video_init(void);
void video_clear(u16 color);
void video_fill(int x, int y, int w, int h, u16 color);
void video_text(int x, int y, const char *s, u16 color, int scale);
int video_text_width(const char *s, int scale);
#define RGB565(r, g, b) ((u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define SCREEN_W 640
#define SCREEN_H 480

/* font.c */
const u8 *font_glyph(char c);	/* 5x7, one byte per row, bit 4 = left */

/* gdrom.c */
enum { GD_AREA_SINGLE = 0, GD_AREA_HIGH = 1 };
struct gd_toc {
	u32 entry[99];		/* drive order: ctrl/adr, FAD[23:16], FAD[15:8], FAD[7:0] */
	u32 first, last, leadout;
};
int gd_init(void);
int gd_status(u8 *status, u8 *disc_type);
int gd_read_toc(int area, struct gd_toc *toc);
int gd_read_sectors(u32 fad, u32 count, void *dst);
int gd_packet(const u8 cmd[12], void *buf, u32 buflen, int to_drive);
u32 toc_fad(u32 entry);
u32 toc_ctrl(u32 entry);
u32 toc_track(u32 entry);

/* iso9660.c */
int iso_find(u32 fs_fad, const char *name, u32 *fad, u32 *size);

/* syscalls.c */
void syscalls_install(void);
