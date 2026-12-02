#!/usr/bin/env python3
"""Build a small GD-ROM test image (GDI) for the boot ROM.

Usage: mkdisc.py OUTDIR IPBOOT.bin BOOTFILE.bin [TITLE]

Track 1: data (a minimal ISO), track 2: silent audio, track 3: data starting
at LBA 45000 holding IP.BIN in its first 16 sectors and an ISO 9660 file
system whose extents are absolute disc LBAs. Everything here, including the
IP.BIN header, is generated from public format descriptions (ECMA-119; IP.BIN
fields per Marcus Comstedt's Dreamcast pages); the bootstrap at 0x300 is the
caller's own code.
"""
import struct
import sys
from pathlib import Path

SECTOR = 2048


def both16(v):
    return struct.pack("<H", v) + struct.pack(">H", v)


def both32(v):
    return struct.pack("<I", v) + struct.pack(">I", v)


def dir_record(name, lba, size, is_dir):
    ident = name if isinstance(name, bytes) else name.encode()
    length = 33 + len(ident) + (1 - len(ident) % 2)
    rec = bytes([length, 0]) + both32(lba) + both32(size)
    rec += bytes([126, 12, 1, 0, 0, 0, 0])       # 2026-12-01 00:00:00 UTC
    rec += bytes([2 if is_dir else 0, 0, 0]) + both16(1) + bytes([len(ident)]) + ident
    rec += b"\0" * (length - len(rec))
    return rec


def iso(base_lba, files, volume="HOLLYTEST", system_area=b""):
    """files: list of (NAME.EXT, bytes). Returns the image starting at base_lba."""
    root_lba = base_lba + 19
    lba = root_lba + 1
    entries = []
    for name, data in files:
        entries.append((name, lba, data))
        lba += max(1, (len(data) + SECTOR - 1) // SECTOR)
    total = lba - base_lba

    root = dir_record(b"\0", root_lba, SECTOR, True) + dir_record(b"\1", root_lba, SECTOR, True)
    for name, flba, data in entries:
        root += dir_record(name + ";1", flba, len(data), False)
    assert len(root) <= SECTOR
    root += b"\0" * (SECTOR - len(root))

    pvd = bytearray(SECTOR)
    pvd[0:8] = b"\x01CD001\x01\x00"
    pvd[8:40] = b"HOLLY".ljust(32)
    pvd[40:72] = volume.encode().ljust(32)
    pvd[80:88] = both32(base_lba + total)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR)
    pvd[132:140] = both32(10)
    pvd[140:144] = struct.pack("<I", base_lba + 18)    # path table (L)
    pvd[148:152] = struct.pack(">I", base_lba + 18)    # path table (M)
    pvd[156:190] = dir_record(b"\0", root_lba, SECTOR, True)
    pvd[881] = 1
    term = bytearray(SECTOR)
    term[0:7] = b"\xffCD001\x01"
    path = bytearray(SECTOR)
    path[0:10] = bytes([1, 0]) + struct.pack("<I", root_lba) + struct.pack("<H", 1) + b"\0\0"

    img = bytearray(system_area.ljust(16 * SECTOR, b"\0"))
    img += pvd + term + path + root
    for _, _, data in entries:
        img += data.ljust(max(1, (len(data) + SECTOR - 1) // SECTOR) * SECTOR, b"\0")
    assert len(img) == total * SECTOR
    return bytes(img)


def ip_bin(bootstrap, title, boot_file="1ST_READ.BIN"):
    ip = bytearray(b" " * 0x100)
    def put(off, text, n):
        ip[off:off + n] = text.encode().ljust(n)[:n]
    put(0x00, "SEGA SEGAKATANA", 16)
    put(0x10, "HOLLY TEST", 16)            # maker
    put(0x20, "0000 GD-ROM1/1", 16)        # device info
    put(0x30, "JUE", 8)                    # areas
    put(0x38, "0799A10", 8)                # peripherals
    put(0x40, "T-00000", 10)               # product number
    put(0x4A, "V1.000", 6)
    put(0x50, "20261201", 16)              # release date
    put(0x60, boot_file, 16)
    put(0x70, "HOLLY", 16)                 # company
    put(0x80, title, 128)
    ip = ip.ljust(0x300, b"\0") + bootstrap
    return bytes(ip.ljust(0x8000, b"\0"))


def main():
    out, ipboot, bootfile = Path(sys.argv[1]), sys.argv[2], sys.argv[3]
    title = sys.argv[4] if len(sys.argv) > 4 else "HOLLY BOOT ROM TEST"
    out.mkdir(parents=True, exist_ok=True)
    (out / "track01.iso").write_bytes(iso(0, [("README.TXT", b"Holly boot ROM test disc.\r\n")]))
    (out / "track02.raw").write_bytes(b"\0" * 2352 * 302)
    ip = ip_bin(Path(ipboot).read_bytes(), title)
    (out / "track03.iso").write_bytes(
        iso(45000, [("1ST_READ.BIN", Path(bootfile).read_bytes())], system_area=ip))
    (out / "disc.gdi").write_text(
        "3\n1 0 4 2048 track01.iso 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2048 track03.iso 0\n")


if __name__ == "__main__":
    main()
