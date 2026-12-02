/* System calls offered to games. First stage: install the vectors and log
 * every call, so the calls games make can be observed. */
#include "bootrom.h"

void sc_sysinfo(void), sc_romfont(void), sc_flashrom(void);
void sc_misc_gdrom(void), sc_gdrom2(void), sc_system(void);

static const char *const vec_names[] = { "sysinfo", "romfont", "flashrom", "misc/gdrom", "gdrom2", "system" };

int syscall_dispatch(u32 r4, u32 r5, u32 r6, u32 r7, int vec, u32 r1)
{
	dbg("syscall %s r4=%x r5=%x r6=%x r7=%x r1=%x\n", vec_names[vec], r4, r5, r6, r7, r1);
	return -1;
}

void syscalls_install(void)
{
	REG32(0x8C0000B0) = (u32)sc_sysinfo;
	REG32(0x8C0000B4) = (u32)sc_romfont;
	REG32(0x8C0000B8) = (u32)sc_flashrom;
	REG32(0x8C0000BC) = (u32)sc_misc_gdrom;
	REG32(0x8C0000C0) = (u32)sc_gdrom2;
	REG32(0x8C0000E0) = (u32)sc_system;
}
