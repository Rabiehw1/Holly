/* Boot flow: find the boot track, load IP.BIN and the boot file, start IP.BIN.
 *
 * Sources:
 *  - IP.BIN field offsets (hardware ID 0x00, boot file 0x60, title 0x80) -
 *    KallistiOS utils/makeip/src/field.c.
 *  - IP.BIN is the first 16 sectors of the boot data track, loaded to
 *    0x8C008000; the boot file goes to 0x8C010000; both are loaded before
 *    the ROM starts IP.BIN at 0x8C008300 - mc.pp.se/dc/ip.bin.html and
 *    dreamcast.wiki "Boot process". The same page says 0x8C004000-0x8C007FFF
 *    belongs to multi-disc games, so the ROM keeps out of it.
 *  - GD-ROM high-density area starting at track 3 - Holly's own
 *    core/imgread/common.cpp (libGDR_GetToc). That IP.BIN sits at its first
 *    data track is an assumption (README.md, source log).
 *  - The rest is this ROM's own design (README.md).
 */
#include "bootrom.h"

void boot_jump(u32 entry, u32 stack);

static const u16 BG = RGB565(16, 20, 36);
static const u16 FG = RGB565(230, 230, 240);
static const u16 ACCENT = RGB565(255, 128, 32);
static const u16 DIM = RGB565(130, 140, 170);

static void screen(const char *line1, const char *line2)
{
	video_clear(BG);
	const char *title = "HOLLY";
	video_text((SCREEN_W - video_text_width(title, 8)) / 2, 150, title, ACCENT, 8);
	video_text((SCREEN_W - video_text_width(line1, 2)) / 2, 260, line1, FG, 2);
	if (line2)
		video_text((SCREEN_W - video_text_width(line2, 2)) / 2, 290, line2, DIM, 2);
	const char *v = "clean-room boot rom " BOOTROM_VERSION;
	video_text(SCREEN_W - video_text_width(v, 1) - 16, SCREEN_H - 20, v, DIM, 1);
}

static void stop(const char *why, const char *detail)
{
	dbg("stopped: %s\n", why);
	screen(why, detail);
	for (;;)
		;
}

/* Copy a space-padded IP.BIN text field into a C string. */
static void field(char *out, const u8 *in, int n)
{
	int len = 0;
	for (int i = 0; i < n && in[i] >= 0x20 && in[i] < 0x7F; i++)
		out[len++] = (char)in[i];
	while (len && out[len - 1] == ' ')
		len--;
	out[len] = 0;
}

/* Start sector of the track holding IP.BIN: the first data track of the
 * high-density area on a GD-ROM, the last data track on a CD. */
static int find_boot_track(u32 *fad, int *gd)
{
	static struct gd_toc toc;
	if (gd_read_toc(GD_AREA_HIGH, &toc) == 0) {
		u32 first = toc_track(toc.first), last = toc_track(toc.last);
		for (u32 t = first; t <= last && t <= 99; t++)
			if (toc_ctrl(toc.entry[t - 1]) & 4) {
				*fad = toc_fad(toc.entry[t - 1]);
				*gd = 1;
				return 0;
			}
	}
	if (gd_read_toc(GD_AREA_SINGLE, &toc) == 0) {
		u32 first = toc_track(toc.first), last = toc_track(toc.last);
		for (u32 t = last; t >= first && t >= 1; t--)
			if (toc_ctrl(toc.entry[t - 1]) & 4) {
				*fad = toc_fad(toc.entry[t - 1]);
				*gd = 0;
				return 0;
			}
	}
	return -1;
}

void bootrom_main(void)
{
	serial_init();
	dbg("Holly clean-room boot ROM %s\n", BOOTROM_VERSION);
	video_init();
	screen("starting", 0);
	syscalls_install();

	int st = gd_init();
	dbg("drive status %d\n", (u32)st);
	if (st < 0)
		stop("the disc drive is not responding", 0);
	if (st == 6)
		stop("the disc tray is open", 0);
	if (st == 7)
		stop("no disc", "insert a disc and restart");

	u32 track;
	int gd;
	if (find_boot_track(&track, &gd))
		stop("cannot read the disc's table of contents", 0);
	dbg("%s, boot track at FAD %d\n", gd ? "GD-ROM" : "CD", track);

	u8 *ip = (u8 *)IPBIN_ADDR;
	if (gd_read_sectors(track, 16, ip))
		stop("cannot read IP.BIN", 0);
	if (memcmp(ip, "SEGA SEGAKATANA ", 16))
		stop("this is not a Dreamcast disc", 0);

	char boot_file[17], title[129];
	field(boot_file, ip + 0x60, 16);
	field(title, ip + 0x80, 128);
	dbg("title \"%s\", boot file \"%s\"\n", title, boot_file);
	screen(title[0] ? title : "untitled disc", "loading");

	u32 fad, size;
	int r = iso_find(track, boot_file, &fad, &size);
	if (r) {
		dbg("iso_find error %d\n", (u32)-r);
		stop("cannot find the boot file", boot_file);
	}
	if (size == 0 || size > RAM_END - FIRST_READ - 0x10000)
		stop("the boot file is too large", boot_file);
	dbg("boot file at FAD %d, %d bytes\n", fad, size);
	if (gd_read_sectors(fad, (size + 2047) / 2048, (void *)FIRST_READ))
		stop("cannot read the boot file", boot_file);
	if (!gd)
		dbg("note: CD boot files are used as stored (no MIL-CD descrambling yet)\n");

	dbg("starting IP.BIN at %x\n", IPBIN_ADDR + 0x300);
	boot_jump(IPBIN_ENTRY, RAM_END);
}

void bootrom_exception(int kind, u32 spc, u32 expevt, u32 intevt)
{
	serial_init();
	dbg("unexpected %s: SPC %x EXPEVT %x INTEVT %x\n",
	    kind == 1 ? "exception" : kind == 2 ? "TLB miss" : "interrupt", spc, expevt, intevt);
	screen("the boot rom stopped on an unexpected exception", 0);
	for (;;)
		;
}
