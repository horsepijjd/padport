#!/bin/bash
# mkwin95.sh IMG WIN95DIR - MS-DOS 6.22 disk (500 MB) that installs Windows 95 unattended at
# boot (SETUP from C:\WIN95 with tests/emu/win95/MSBATCH.INF). WIN95DIR: the WIN95 directory
# of the CD (e.g. the mounted ISO)
set -e
IMG=$1; W95=$2
SRC=$(cd "$(dirname "$0")/../.." && pwd)
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
T=$(mktemp -d)
printf 'C:\\TEST\\SMARTDRV.EXE\r\ncd \\WIN95\r\nSETUP /IS /IQ C:\\TEST\\MSBATCH.INF\r\n' > $T/auto.bat
CYL=1015 MSDOS=1 bash $SRC/tests/emu/mkdosimg.sh "$IMG" $T/auto.bat $SRC/tests/emu/win95/MSBATCH.INF \
  $SRC/.ref/wfw311x/SMARTDRV.EXE $SRC/.ref/wfw311x/HIMEM.SYS > /dev/null
printf 'FILES=40\r\nBUFFERS=20\r\nDEVICE=C:\\TEST\\HIMEM.SYS\r\nDOS=HIGH\r\n' > $T/CONFIG.SYS
$M/mcopy -o -i "$IMG@@32256" $T/CONFIG.SYS ::/CONFIG.SYS
$M/mmd -i "$IMG@@32256" ::/WIN95
$M/mcopy -o -i "$IMG@@32256" "$W95"/* ::/WIN95/
rm -rf $T
$M/mdir -i "$IMG@@32256" ::/ | tail -2
