#!/usr/bin/env python3
"""Wrap a raw ARM kernel image in a U-Boot uImage header.

    mkuimage.py IMAGE OUT LOAD ENTRY [NAME]

The D375 bootloader loads a legacy uImage at a fixed address.  The kernel is
linked with PHYS_OFFSET 0x00200000 and TEXT_OFFSET 0x00008000, so the raw
`Image` starts at 0x00208000.  Using an uncompressed uImage makes the emulator
boot the kernel at exactly its link address and keeps the DTB out of the
decompressor's way.
"""
import struct
import sys
import time
import zlib


def main() -> int:
    if len(sys.argv) not in (5, 6):
        print(__doc__.strip().splitlines()[1].strip(), file=sys.stderr)
        return 2

    src, dst, load_s, entry_s = sys.argv[1:5]
    name = (sys.argv[5] if len(sys.argv) == 6 else "snom D375 Linux").encode()
    data = open(src, "rb").read()
    load, entry = int(load_s, 0), int(entry_s, 0)

    header = struct.pack(
        ">IIIIIIIBBBB32s",
        0x27051956,                 # magic
        0,                          # header CRC, filled below
        int(time.time()),
        len(data),
        load,
        entry,
        zlib.crc32(data) & 0xFFFFFFFF,
        5,                          # OS: Linux
        2,                          # architecture: ARM
        2,                          # type: kernel
        0,                          # compression: none
        name[:31].ljust(32, b"\0"),
    )
    header = header[:4] + struct.pack(">I", zlib.crc32(header) & 0xFFFFFFFF) + header[8:]
    with open(dst, "wb") as f:
        f.write(header)
        f.write(data)
    print(f"{dst}: {len(data)} bytes, load {load:#x}, entry {entry:#x}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
