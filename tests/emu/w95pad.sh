#!/bin/bash
# w95pad.sh IMG - installs PadPort into a stopped Windows 95 disk image:
#   PADPORT.DRV to \WINDOWS\SYSTEM, JOYTEST.EXE to \TEST, [drivers] joystick=padport.drv and
#   [padport.drv] in SYSTEM.INI; PadMap from PADMAP_BIN (default a padmap checkout next to this
#   one): PADHOOK.DLL to \WINDOWS\SYSTEM, PADMAP.EXE and the demo PADMAP.INI to \WINDOWS.
#   JOY1 / JOY2 override the devices; JOYTEST mm wants JOY1=api JOY2="snes, lpt1, 10, ..."
set -e
SRC=$(cd "$(dirname "$0")/../.." && pwd)
cd "$SRC"
export MTOOLS_SKIP_CHECK=1
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
I="${1:-obj/vm/win95.img}@@32256"
PM=${PADMAP_BIN:-$SRC/../padmap/bin}
T=obj/vm/w95tmp
mkdir -p $T
$M/mcopy -o -i "$I" bin/WIN16/PADPORT.DRV ::/WINDOWS/SYSTEM/
if [ -f "$PM/PADMAP.EXE" ]; then
  $M/mcopy -o -i "$I" "$PM/PADHOOK.DLL" ::/WINDOWS/SYSTEM/
  $M/mcopy -o -i "$I" "$PM/PADMAP.EXE" ::/WINDOWS/
  $M/mcopy -o -i "$I" tests/emu/demo/PADMAP.INI ::/WINDOWS/
else
  echo "no PADMAP.EXE in $PM: PadMap not installed" >&2
fi
$M/mmd -D s -i "$I" ::/TEST </dev/null 2>/dev/null || true
$M/mcopy -o -i "$I" bin/TEST/JOYTEST.EXE ::/TEST/
rm -f $T/SYSTEM.INI
$M/mcopy -o -i "$I" ::/WINDOWS/SYSTEM.INI $T/SYSTEM.INI
python3 - $T/SYSTEM.INI "${JOY1:-snes, lpt1, 10, delay=3000, sync}" "${JOY2:-api}" <<'EOF'
import sys, re
p = sys.argv[1]
t = open(p, 'rb').read().decode('latin-1').replace('\r\n', '\n')
t = re.sub(r'(?im)^joystick=.*\n', '', t)
t = re.sub(r'(?ims)^\[padport\.drv\]\n.*?(?=^\[|\Z)', '', t)
t = re.sub(r'(?im)^\[drivers\]\n', '[drivers]\njoystick=padport.drv\n', t, count=1)
t = t.rstrip('\n') + '\n\n[padport.drv]\nJoystick1=%s\nJoystick2=%s\n' % (sys.argv[2], sys.argv[3])
open(p, 'wb').write(t.replace('\n', '\r\n').encode('latin-1'))
EOF
$M/mcopy -o -i "$I" $T/SYSTEM.INI ::/WINDOWS/SYSTEM.INI
$M/mtype -i "$I" ::/WINDOWS/SYSTEM.INI | tr -d '\r' | grep -i -A2 'joystick=\|^\[padport'
