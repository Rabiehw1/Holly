/* Find a file in the root directory of an ISO 9660 file system.
 *
 * Sources: ECMA-119 (ISO 9660), section 8.4 (primary volume descriptor at
 * logical sector 16; root directory record at byte 156) and section 9.1
 * (directory record: length 0, extent LBA 2 (both-endian), data length 10,
 * flags 25, identifier length 32, identifier 33).
 * Dreamcast discs record extents as absolute disc LBAs, so a sector's FAD is
 * its LBA + 150 (the two-second lead-in) - observed in Holly's GD-ROM image
 * code, core/imgread (FAD/LBA handling), and in the ISO images this ROM's
 * tests build (tests/mkdisc.py).
 */
#include "bootrom.h"

static u32 le32(const u8 *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
}

static int upper(int c)
{
	return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* Compare a directory identifier ("NAME.EXT;1") with a name ("NAME.EXT"). */
static int name_matches(const u8 *id, u32 idlen, const char *name)
{
	u32 n = strlen(name);
	for (u32 i = 0; i < idlen; i++)
		if (id[i] == ';') {
			idlen = i;
			break;
		}
	if (idlen && id[idlen - 1] == '.')	/* "NAME." for a name with no extension */
		idlen--;
	if (idlen != n)
		return 0;
	for (u32 i = 0; i < n; i++)
		if (upper(id[i]) != upper((u8)name[i]))
			return 0;
	return 1;
}

int iso_find(u32 fs_fad, const char *name, u32 *fad, u32 *size)
{
	u8 *sec = (u8 *)SCRATCH;
	if (gd_read_sectors(fs_fad + 16, 1, sec))
		return -1;
	if (sec[0] != 1 || memcmp(sec + 1, "CD001", 5))
		return -2;
	u32 dir_lba = le32(sec + 156 + 2);
	u32 dir_len = le32(sec + 156 + 10);
	u32 sectors = (dir_len + 2047) / 2048;
	if (sectors == 0 || sectors > 64)
		return -3;
	if (gd_read_sectors(dir_lba + 150, sectors, sec))
		return -1;
	for (u32 s = 0; s < sectors; s++) {
		const u8 *p = sec + s * 2048, *end = p + 2048;
		while (p < end && p[0]) {
			u32 len = p[0];
			if (len < 34 || p + len > end)
				break;
			if (!(p[25] & 2) && name_matches(p + 33, p[32], name)) {
				*fad = le32(p + 2) + 150;
				*size = le32(p + 10);
				return 0;
			}
			p += len;
		}
	}
	return -4;
}
