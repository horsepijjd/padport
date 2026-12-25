#!/bin/bash
# mknt4.sh IMG - MS-DOS 6.22 disk (500 MB) that installs Windows NT 4.0 Workstation unattended
# at boot (WINNT /B from C:\I386, answer file tests/emu/nt4/UNATTEND.TXT). I386: .ref/nt4/I386
set -e
IMG=$1
SRC=$(cd "$(dirname "$0")/../.." && pwd)
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
T=$(mktemp -d)
printf 'C:\\TEST\\SMARTDRV.EXE\r\nC:\\I386\\WINNT.EXE /B /S:C:\\I386 /U:C:\\TEST\\UNATTEND.TXT\r\n' > $T/auto.bat
CYL=1015 MSDOS=1 bash $SRC/tests/emu/mkdosimg.sh "$IMG" $T/auto.bat $SRC/tests/emu/nt4/UNATTEND.TXT \
  $SRC/.ref/wfw311x/SMARTDRV.EXE $SRC/.ref/wfw311x/HIMEM.SYS > /dev/null
printf 'FILES=40\r\nBUFFERS=20\r\nDEVICE=C:\\TEST\\HIMEM.SYS\r\nDOS=HIGH\r\n' > $T/CONFIG.SYS
$M/mcopy -o -i "$IMG@@32256" $T/CONFIG.SYS ::/CONFIG.SYS
$M/mcopy -o -s -i "$IMG@@32256" $SRC/.ref/nt4/I386 ::/
rm -rf $T
$M/mdir -i "$IMG@@32256" ::/ | tail -2
