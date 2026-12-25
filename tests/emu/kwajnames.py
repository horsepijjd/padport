#!/usr/bin/env python3
"""kwajnames.py DIR - writes DIR/XPAND.BAT: EXPAND.EXE commands that expand the KWAJ files of
DIR (Windows for Workgroups 3.11 disks) to E:\\ under their original names, and copies the
uncompressed ones."""
import os
import struct
import sys

d = sys.argv[1]
lines = ['@echo off']
for f in sorted(os.listdir(d)):
    p = os.path.join(d, f)
    if not os.path.isfile(p) or f.upper() == 'XPAND.BAT':
        continue
    h = open(p, 'rb').read(512)
    if h[:8] != b'KWAJ\x88\xf0\x27\xd1':
        lines.append('copy %s e:\\%s > nul' % (f, f))
        continue
    method, off, flags = struct.unpack_from('<HHH', h, 8)
    q = 14
    if flags & 1: q += 4
    if flags & 2: q += 2
    if flags & 4:
        n = struct.unpack_from('<H', h, q)[0]
        q += 2 + n
    name = ext = b''
    if flags & 8:
        e = h.index(b'\0', q)
        name = h[q:e]
        q = e + 1
    if flags & 0x10:
        e = h.index(b'\0', q)
        ext = h[q:e]
    full = (name + (b'.' + ext if ext else b'')).decode('latin-1') or f
    lines.append('expand %s e:\\%s > nul' % (f, full))
open(os.path.join(d, 'XPAND.BAT'), 'w', newline='\r\n').write('\n'.join(lines) + '\nexit\n')
print(len(lines) - 1, 'files')
