#!/usr/bin/env python3
"""wfwfiles.py DISKDIR OUTDIR - expands all files of the Windows for Workgroups 3.11 floppy
images (disk01.img ... disk08.img) into OUTDIR with their real names (SZDD keeps the missing
last character in its header). Needs mtools (MTOOLS env)."""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import exedump  # noqa: E402

disks, out = sys.argv[1], sys.argv[2]
mt = os.environ.get('MTOOLS', os.path.expanduser('~/qemu-local/root/usr/bin'))
env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
os.makedirs(out, exist_ok=True)
n = 0
for i in range(1, 9):
    img = os.path.join(disks, 'disk%02d.img' % i)
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([mt + '/mcopy', '-n', '-i', img, '::/*', t], check=True, env=env,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for f in os.listdir(t):
            d = open(os.path.join(t, f), 'rb').read()
            name = f.upper()
            if d[:8] == b'SZDD\x88\xf0\x27\x33':
                c = chr(d[9]).upper() if d[9] else ''
                name = name[:-1] + c if name.endswith('_') else name
                d = exedump.szdd_expand(d)
            open(os.path.join(out, name), 'wb').write(d)
            n += 1
print('%d files' % n)
