#!/usr/bin/env python3
"""check8086.py MODULE... - lists 80186/80286 instructions in the code segments of NE modules
(objdump disassembly), so that modules meant for Windows 3.0 real mode on an 8086 / 8088 can
be checked. Exit status 1 if any are found."""
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exedump  # noqa: E402

# opcodes the 8086 lacks: push imm, imul imm, shifts by imm, enter / leave, pusha / popa, bound,
# ins / outs, and 286 protected mode instructions (0F xx)
BAD = re.compile(r'\t(push\s+0x|imul\s+\w+,\w+,|enter|leave|pusha|popa|bound|ins[bw]|outs[bw]|lgdt|lidt|lmsw|smsw|'
                 r'sgdt|sidt|lar |lsl |arpl|clts|verr|verw|sldt|str |lldt|ltr )')
SHIFT_IMM = re.compile(r'\t(c0|c1) ')


def main():
    found = 0
    for path in sys.argv[1:]:
        x = exedump.open_exe(path)
        for k, (off, ln, fl, mn) in enumerate(x.segments(), 1):
            if fl & 1 or not off:
                continue        # data segment
            with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as t:
                t.write(x.data[off:off + ln])
                name = t.name
            out = subprocess.run(['objdump', '-D', '-b', 'binary', '-m', 'i8086', '-M', 'intel', name],
                                 capture_output=True, text=True).stdout
            os.unlink(name)
            for line in out.splitlines():
                if BAD.search(line) or re.search(r':\t(c0|c1|c8|c9|60|61|62|68|69|6a|6b|6c|6d|6e|6f) ', line):
                    # objdump decodes data in code segments too: report, the reader judges
                    print('%s seg %d: %s' % (os.path.basename(path), k, line.strip()))
                    found += 1
    print('%d 80186+ instructions' % found)
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
