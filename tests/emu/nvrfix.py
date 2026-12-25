#!/usr/bin/env python3
"""nvrfix.py FILE.nvr - writes the standard AT CMOS checksum (sum of 10h-2Dh at 2Eh-2Fh) into an
86Box NVR file, so that the BIOS of a new test machine does not stop at "CMOS checksum error"."""
import sys

p = sys.argv[1]
d = bytearray(open(p, 'rb').read())
s = sum(d[0x10:0x2E]) & 0xFFFF
d[0x2E] = s >> 8
d[0x2F] = s & 0xFF
open(p, 'wb').write(d)
print('%s: checksum %04x' % (p, s))
