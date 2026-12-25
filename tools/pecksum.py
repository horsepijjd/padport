#!/usr/bin/env python3
"""pecksum.py FILE - writes the PE checksum (Windows NT checks it for kernel drivers)."""
import struct
import sys


def checksum(d, off):
    s = 0
    n = len(d)
    if n & 1:
        d = d + b'\0'
    for i in range(0, len(d), 2):
        if i == off or i == off + 2:
            continue
        s += d[i] | (d[i + 1] << 8)
        s = (s & 0xFFFF) + (s >> 16)
    s = (s & 0xFFFF) + (s >> 16)
    return (s + n) & 0xFFFFFFFF


def main():
    path = sys.argv[1]
    with open(path, 'r+b') as f:
        d = bytearray(f.read())
        pe = struct.unpack_from('<I', d, 0x3C)[0]
        off = pe + 24 + 64
        struct.pack_into('<I', d, off, 0)
        struct.pack_into('<I', d, off, checksum(bytes(d), off))
        f.seek(0)
        f.write(d)


if __name__ == '__main__':
    main()
