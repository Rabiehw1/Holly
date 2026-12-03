# Holly clean-room boot ROM

A replacement for the Dreamcast boot ROM (`dc_boot.bin`), written from
scratch for Holly. It is free software under Holly's licence and contains no
code or data from Sega's firmware.

**Status:** early. It initialises the display and the serial port, reads a
GD-ROM's table of contents, loads IP.BIN and the boot file named in it, and
starts IP.BIN. System calls are installed but only log what is asked of
them, so commercial games don't run on it yet; Holly's HLE BIOS or your own
BIOS dump remain the way to play. See "Roadmap".

## Rules

These are the same rules as Coppermine's firmware.

1. **Allowed sources:** public hardware manuals (Renesas SH-4 and SH7750),
   public standards (ECMA-119, ATAPI/SFF-8020i), public homebrew
   documentation (Marcus Comstedt's Dreamcast pages, the dreamcast.wiki),
   KallistiOS headers and sources (KOS licence, BSD-style) as register and
   interface documentation, and Holly's own hardware emulation in `core/hw`
   and `core/imgread`.
2. **Never used:** Sega's boot ROM or flash, any disassembly or trace of
   them, and leaked Katana SDK material. The GD-ROM emulation's canned reply
   to drive command 0x71 is also off limits; the ROM doesn't send it.
3. **Games are black boxes.** IP.BIN bootstraps and boot files from discs
   are run, never disassembled. What a game needs is learned from what it
   asks for (system calls it makes, registers it touches) through logging.
4. **Every source file says where its facts came from**, and the log below
   is kept up to date. A fact with no public source is written as an
   assumption and tested.
5. KallistiOS is used for facts, not code: no KOS function is copied. Where
   KOS and Holly's emulation disagree, the emulation is checked against the
   public hardware manual.
6. **Holly's HLE BIOS (`core/reios`) is a pointer, not a source** (decided
   2 Dec 2026, the same rule Coppermine uses for Cxbx-Reloaded). reios may be
   read to find out *which* system call or behaviour a game needs. That
   behaviour must then be confirmed from a public source above or from
   behaviour observed in Holly, and that source goes in the source log;
   reios alone is never enough. Its code is never copied or paraphrased.
   Parts of reios with no public source behind them are not used at all:
   for example the fill of the BIOS work area from 0x8C0010F0 (the "San
   Francisco Rush checksum") and the ROM font at 0xA0100020, which describe
   the internals of Sega's ROM rather than a documented interface.

## Source log

| File | What it needs to know | Source |
|------|-----------------------|--------|
| `src/start.S` | Reset address 0xA0000000, SR bits (MD, RB, BL, IMASK), VBR offsets 0x100/0x400/0x600, EXPEVT/INTEVT at 0xFF000024/28 | Renesas SH-4 Software Manual; SH7750 Hardware Manual |
| `src/start.S` | Memory map: ROM at 0x00000000, RAM at 0x0C000000, P1/P2 aliases | SH7750 Hardware Manual (address spaces); KOS `include/dc/memory.h` |
| `src/serial.c` | SCIF registers SCSMR2-SCLSR2 at 0xFFE80000, TDFE/TEND, baud formula | SH7750 Hardware Manual, SCIF chapter |
| `src/video.c` | PVR display registers at 0xA05F8000 (0x40-0x5C, 0xCC-0xF0) and 640x480 VGA/NTSC timings | KOS `hardware/video.c`, `include/dc/pvr/pvr_regs.h` |
| `src/video.c` | Cable type in port A bits 8-9 | KOS `hardware/video.c`; SH7750 manual (PCTRA/PDTRA) |
| `src/font.c` | 5x7 font | Drawn for this ROM |
| `src/gdrom.c` | GD-ROM register block at 0xA05F7000, status bits, packet command 0xA0, PIO handshake | Holly `core/hw/gdrom/gdromv3.{h,cpp}`; ATAPI (SFF-8020i) for the handshake |
| `src/gdrom.c` | Packets REQ_STAT 0x10, GET_TOC 0x14, CD_READ 0x30 and their layouts; TOC entry byte order | Holly `core/hw/gdrom/gdromv3.cpp`, `core/imgread/common.cpp` |
| `src/iso9660.c` | Volume descriptor at sector 16, directory record layout | ECMA-119 sections 8.4 and 9.1 |
| `src/iso9660.c` | File extents are absolute disc LBAs, FAD = LBA + 150 | **Assumption**, true of the test disc; to be confirmed on real GD-ROM images |
| `src/main.c` | GD-ROM high-density area starts at track 3 | Holly `core/imgread/common.cpp` |
| `src/main.c` | IP.BIN is the first 16 sectors of the last data track (CD) | Marcus Comstedt, mc.pp.se/dc/ip.bin.html |
| `src/main.c` | On a GD-ROM, IP.BIN is at the start of the first data track of the high-density area (LBA 45000) | **Assumption**, true of the test disc; to be confirmed on real images |
| `src/main.c` | IP.BIN field offsets (0x00 hardware ID, 0x60 boot file, 0x80 title) | KOS `utils/makeip/src/field.c` |
| `src/main.c` | IP.BIN loaded at 0x8C008000, boot file at 0x8C010000, both loaded before the ROM jumps to 0x8C008300 | mc.pp.se/dc/ip.bin.html; dreamcast.wiki "Boot process"; KOS `include/arch/exec.h` |
| `src/main.c` | Never used: KOS `utils/makeip/src/iptmpl.h` (a binary bootstrap template) | — |
| `src/syscall_entry.S`, `src/syscalls.c` | Vector addresses 0x8C0000B0-0x8C0000E0, r4-r7 arguments, r7 selects the function, r6 the super-function on 0xBC, r1 for the font vector | KOS `hardware/syscalls.c`, `hardware/syscall_font.s`, `include/dc/syscalls.h` |
| `tests/mkdisc.py` | GDI layout, IP.BIN header fields | Holly's GDI reader (`core/imgread/gdi.cpp`); Marcus Comstedt (IP.BIN) |

## Memory

| Address | Use |
|---------|-----|
| 0x80000000 (ROM, P1) | Code, linked here; the CPU enters at the P2 alias |
| 0x8C0000B0-0x8C0000E0 | System call vectors |
| 0x8C000100-0x8C003FFF | Boot ROM data and stack (owned by the ROM) |
| 0x8C004000-0x8C007FFF | Left alone: multi-disc games keep data here across disc changes (dreamcast.wiki, "Boot process") |
| 0x8C008000-0x8C00FFFF | IP.BIN |
| 0x8C010000- | Boot file |
| 0x8CFC0000-0x8CFDFFFF | Sector buffer while booting |

## Building and testing

Needs an SH-4 cross compiler; on Ubuntu, `apt install gcc-sh4-linux-gnu`.

```
make                     # build/holly-bootrom.bin, 2 MiB
tests/run.sh ../build/holly 15
```

`tests/run.sh` builds a test GD-ROM image (three tracks, an IP.BIN made
from the public header format with a two-instruction bootstrap, and a boot
file that prints to the serial port), boots it in a local Holly build with
this ROM as `dc_boot.bin`, and prints the serial output:

```
[bootrom] Holly clean-room boot ROM 0.0.0-dev
[bootrom] drive status 2
[bootrom] GD-ROM, boot track at FAD 45150
[bootrom] title "HOLLY BOOT ROM TEST", boot file "1ST_READ.BIN"
[bootrom] boot file at FAD 45170, 88 bytes
[bootrom] starting IP.BIN at 8c008300
HELLO FROM 1ST_READ.BIN
[bootrom] syscall misc/gdrom r4=... r6=ffffffff r7=00000000
```

To try it with Holly, put `holly-bootrom-<version>.bin` from a release into
Holly's data folder as `dc_boot.bin` and turn off "HLE BIOS". Start Holly
with `-config config:Debug.SerialConsoleEnabled=yes` to see its log.

## Roadmap

1. System calls, from the KOS-documented interface: SYSINFO (init, ID),
   FLASHROM (info, read; write and delete later), MISC (init, set vector),
   then the GD-ROM command queue (send, check, exec server, init, drive
   status, sector mode, PIO and DMA transfers, abort, reset) with TOC
   results in the syscall byte order.
2. Boot real GD-ROM games by watching which calls they make.
3. CD boot (MIL-CD) including boot-file descrambling, from a public
   description of the scrambling.
4. The ROM font vector, with a font drawn for this ROM.
5. A boot animation and a settings menu (clock, language, sound) that
   writes the flash's settings block.
