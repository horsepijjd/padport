#!/bin/bash
# mknt31.sh IMG FLOPPY - MS-DOS 6.22 disk (500 MB) that starts the Windows NT 3.1 setup at
# boot (WINNT /S:C:\I386; I386 from .ref/nt31/I386) and a blank floppy for its boot disk
set -e
IMG=$1; FLP=$2
SRC=$(cd "$(dirname "$0")/../.." && pwd)
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
T=$(mktemp -d)
printf 'C:\\TEST\\SMARTDRV.EXE\r\nC:\\I386\\WINNT.EXE /S:C:\\I386\r\n' > $T/auto.bat
CYL=1015 MSDOS=1 bash $SRC/tests/emu/mkdosimg.sh "$IMG" $T/auto.bat \
  $SRC/.ref/wfw311x/SMARTDRV.EXE $SRC/.ref/wfw311x/HIMEM.SYS > /dev/null
printf 'FILES=40\r\nBUFFERS=20\r\nDEVICE=C:\\TEST\\HIMEM.SYS\r\nDOS=HIGH\r\n' > $T/CONFIG.SYS
$M/mcopy -o -i "$IMG@@32256" $T/CONFIG.SYS ::/CONFIG.SYS
$M/mcopy -o -s -i "$IMG@@32256" $SRC/.ref/nt31/I386 ::/
rm -f "$FLP"
$M/mformat -C -f 1440 -i "$FLP" ::
rm -rf $T
$M/mdir -i "$IMG@@32256" ::/ | tail -2
