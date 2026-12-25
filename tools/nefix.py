#!/usr/bin/env python3
"""nefix.py FILE [VERSION] - sets the expected Windows version of an NE module (default 3.0)
and checks that it does not require protected mode, so that Windows 3.0 (real mode too)
loads it."""
import struct
import sys


def main():
    path = sys.argv[1]
    ver = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x0300
    with open(path, 'r+b') as f:
        d = bytearray(f.read())
        ne = struct.unpack_from('<I', d, 0x3C)[0]
        if d[ne:ne + 2] != b'NE':
            sys.exit('%s: not an NE module' % path)
        flags = struct.unpack_from('<H', d, ne + 0x0C)[0]
        if flags & 0x0008:
            sys.exit('%s: marked protected mode only (flags %04x)' % (path, flags))
        old = struct.unpack_from('<H', d, ne + 0x3E)[0]
        struct.pack_into('<H', d, ne + 0x3E, ver)
        f.seek(0)
        f.write(d)
    if old != ver:
        print('%s: expected Windows version %x.%02x -> %x.%02x' % (path, old >> 8, old & 0xFF, ver >> 8, ver & 0xFF))


if __name__ == '__main__':
    main()
