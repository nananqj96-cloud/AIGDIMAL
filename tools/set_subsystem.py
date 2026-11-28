#!/usr/bin/env python3
"""
set_subsystem.py -- stamp the PE optional header with an exact OS / subsystem
version, the same thing `editbin /SUBSYSTEM:WINDOWS,5.01` does.

mingw's i686 toolchain defaults to OS version 4.0, the x86_64 one to 6.0, and
-Wl,--major-subsystem-version is silently ignored by the Debian i686 spec. XP
loads an image whose OS version is 4.0 or 5.x and refuses 6.0, so the field is
written after linking instead of being left to the toolchain.

    set_subsystem.py <exe> 5 1
"""
import struct
import sys


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: set_subsystem.py <exe> <major> <minor>")
    path, major, minor = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])

    d = bytearray(open(path, "rb").read())
    if d[:2] != b"MZ":
        raise SystemExit("not a PE file")
    e = struct.unpack_from("<I", d, 0x3C)[0]
    if d[e:e + 4] != b"PE\0\0":
        raise SystemExit("no PE signature")
    opt = e + 24
    magic = struct.unpack_from("<H", d, opt)[0]

    # PE32 at 40/48, PE32+ at 40/48 as well for these two pairs
    struct.pack_into("<HH", d, opt + 40, major, minor)   # OS version
    struct.pack_into("<HH", d, opt + 48, major, minor)   # subsystem version
    struct.pack_into("<I", d, opt + 64, 0)               # checksum: recompute-as-0

    open(path, "wb").write(d)
    print("stamped %s: magic %03x, osver and subsystem version %d.%02d"
          % (path, magic, major, minor))


if __name__ == "__main__":
    main()
