/* GD-ROM drive access over its ATA-style register interface, polled PIO.
 *
 * Sources:
 *  - Register addresses at 0xA05F7000 (alt status/device control 0x18,
 *    data 0x80, error/features 0x84, interrupt reason/sector count 0x88,
 *    sector number 0x8C, byte count 0x90/0x94, drive select 0x98,
 *    status/command 0x9C), status bits (BSY 0x80, DRDY 0x40, DRQ 0x08,
 *    CHECK 0x01), the packet command 0xA0 and the SPI packet layouts for
 *    REQ_STAT 0x10, GET_TOC 0x14 and CD_READ 0x30 - Holly's own emulation of
 *    the drive, core/hw/gdrom/gdromv3.{h,cpp} and core/imgread/common.cpp
 *    (TOC entry layout). These are the same packet protocol as ATAPI
 *    (SFF-8020i / ATA-ATAPI-4), which describes the handshake: write the
 *    command 0xA0, wait for DRQ with CoD set, write the 12-byte packet as six
 *    16-bit words, then for each DRQ read "byte count" bytes.
 * No packet here is copied from a drive or firmware trace.
 */
#include "bootrom.h"

#define GD(o) REG8(0xA05F7000 + (o))
#define GD_DATA REG16(0xA05F7080)
#define ALTSTAT    0x18
#define ERROR      0x84
#define FEATURES   0x84
#define IREASON    0x88
#define SECTNUM    0x8C
#define BYCTLLO    0x90
#define BYCTLHI    0x94
#define STATUS     0x9C
#define COMMAND    0x9C

#define ST_BSY   0x80
#define ST_DRDY  0x40
#define ST_DRQ   0x08
#define ST_CHECK 0x01

#define TIMEOUT 20000000

static int wait_not_busy(void)
{
	for (int i = 0; i < TIMEOUT; i++)
		if (!(GD(ALTSTAT) & ST_BSY))
			return 0;
	return -1;
}

static int wait_drq(void)
{
	for (int i = 0; i < TIMEOUT; i++) {
		u8 s = GD(ALTSTAT);
		if (!(s & ST_BSY) && (s & (ST_DRQ | ST_CHECK)))
			return s & ST_DRQ ? 0 : -1;
	}
	return -1;
}

/* Send one packet. With to_drive == 0, data from the drive is stored in buf
 * (excess beyond buflen is read and dropped). Returns the number of bytes
 * transferred, or -1 on error. */
int gd_packet(const u8 cmd[12], void *buf, u32 buflen, int to_drive)
{
	if (to_drive)
		return -1;	/* not needed while booting */
	if (wait_not_busy())
		return -1;
	GD(FEATURES) = 0;		/* PIO */
	GD(BYCTLLO) = 0x00;
	GD(BYCTLHI) = 0xF8;		/* up to 63488 bytes per DRQ */
	GD(COMMAND) = 0xA0;
	if (wait_drq())
		return -1;
	for (int i = 0; i < 12; i += 2)
		GD_DATA = cmd[i] | (cmd[i + 1] << 8);

	u8 *out = buf;
	u32 got = 0;
	for (;;) {
		if (wait_not_busy())
			return -1;
		u8 st = GD(STATUS);	/* also acknowledges the interrupt */
		if (!(st & ST_DRQ))
			return (st & ST_CHECK) ? -1 : (int)got;
		u32 n = GD(BYCTLLO) | (GD(BYCTLHI) << 8);
		for (u32 i = 0; i < n; i += 2) {
			u16 w = GD_DATA;
			if (got + 1 < buflen) {
				out[got] = (u8)w;
				out[got + 1] = (u8)(w >> 8);
			}
			got += 2;
		}
	}
}

int gd_status(u8 *status, u8 *disc_type)
{
	u8 cmd[12] = { 0x10, 0, 0, 0, 10 };
	u8 r[10];
	if (gd_packet(cmd, r, sizeof r, 0) < 10)
		return -1;
	*status = r[0] & 0x0F;
	*disc_type = r[1] & 0xF0;
	return 0;
}

/* Wait for the drive to settle after power-on. */
int gd_init(void)
{
	if (wait_not_busy())
		return -1;
	for (int tries = 0; tries < 2000; tries++) {
		u8 st, type;
		if (gd_status(&st, &type) == 0 && st != 0)	/* 0 = busy */
			return st;
	}
	return -1;
}

int gd_read_toc(int area, struct gd_toc *toc)
{
	u8 cmd[12] = { 0x14, (u8)(area & 1), 0, sizeof(*toc) >> 8, sizeof(*toc) & 0xFF };
	memset(toc, 0xFF, sizeof(*toc));
	if (gd_packet(cmd, toc, sizeof(*toc), 0) < (int)sizeof(*toc))
		return -1;
	return toc->first == 0xFFFFFFFF ? -1 : 0;
}

/* Entries are stored as bytes ctrl/adr, FAD high, middle, low. */
u32 toc_fad(u32 e)
{
	return ((e >> 8) & 0xFF) << 16 | ((e >> 16) & 0xFF) << 8 | (e >> 24);
}

u32 toc_ctrl(u32 e)
{
	return (e >> 4) & 0x0F;
}

u32 toc_track(u32 e)
{
	return (e >> 8) & 0xFF;		/* in the first/last entries */
}

/* Read 2048-byte user data sectors starting at a FAD. */
int gd_read_sectors(u32 fad, u32 count, void *dst)
{
	u8 *p = dst;
	while (count) {
		u32 n = count > 30 ? 30 : count;
		u8 cmd[12] = { 0x30, 0x20, (u8)(fad >> 16), (u8)(fad >> 8), (u8)fad, 0, 0, 0,
			       (u8)(n >> 16), (u8)(n >> 8), (u8)n, 0 };
		if (gd_packet(cmd, p, n * 2048, 0) != (int)(n * 2048))
			return -1;
		p += n * 2048;
		fad += n;
		count -= n;
	}
	return 0;
}
