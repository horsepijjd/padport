#!/bin/bash
# mkdosimg.sh OUT.IMG AUTOEXEC.BAT [FILE...] - test hard disk image (128 MB, 63 sectors x 16
# heads, one FAT16 partition) with FreeDOS 1.4 from the FD14 Lite USB image, that runs
# AUTOEXEC.BAT (as \FDAUTO.BAT) at boot, with the FILEs in \TEST.
# Needs mtools (MTOOLS: their directory, default ~/qemu-local/root/usr/bin).
set -e
OUT=$1; AUTO=$2; shift 2
FD=${FDIMG:-$HOME/qemu-local/freedos/FD14LITE.img}
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
CYL=${CYL:-260}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
SECT=$((CYL * 16 * 63))
python3 - "$FD" "$OUT" "$SECT" <<'EOF'
import struct, sys
fd, out, total = sys.argv[1], sys.argv[2], int(sys.argv[3])
src = open(fd, 'rb').read(512)
mbr = bytearray(src[:446]) + bytearray(66)
# one active FAT16 (LBA-free, type 06) partition from sector 63 to the end
part = total - 63
cyl = total // (16 * 63) - 1
e = struct.pack('<BBBBBBBBII', 0x80, 1, 1, 0, 0x06, 15, 0xC0 | ((cyl >> 8) << 6) & 0xC0 | 63, cyl & 0xFF, 63, part)
mbr[446:462] = e
mbr[510:512] = b'\x55\xaa'
with open(out, 'wb') as f:
    f.write(mbr)
    f.truncate(total * 512)
EOF
I="$OUT@@32256"
$M/mformat -i "$I" -t $CYL -h 16 -n 63 -H 63 ::
# FreeDOS (default) or MS-DOS 6.22 (MSDOS=1: boot disk 1 of the retail floppies)
MSD="${MSDOSIMG:-$(dirname "$0")/../../.ref/msdos622/Disk1.img}"
if [ -n "$MSDOS" ]; then BOOTSRC="$MSD"; BOOTOFF=0; else BOOTSRC="$FD"; BOOTOFF=$((63 * 512)); fi
python3 - "$BOOTSRC" "$OUT" "$BOOTOFF" <<'EOF'
import sys
src_path, out, off = sys.argv[1], sys.argv[2], int(sys.argv[3])
src = open(src_path, 'rb').read()[off:off + 512]
with open(out, 'r+b') as f:
    f.seek(63 * 512)
    bs = bytearray(f.read(512))
    bs[0:3] = src[0:3]
    bs[0x3E:510] = src[0x3E:510]
    bs[0x24] = 0x80                      # BIOS drive
    f.seek(63 * 512)
    f.write(bs)
EOF
T=$(mktemp -d)
if [ -n "$MSDOS" ]; then
  # IO.SYS and MSDOS.SYS must be the first directory entries and IO.SYS the first file
  $M/mcopy -o -i "$MSD" ::/IO.SYS ::/MSDOS.SYS ::/COMMAND.COM $T/
  $M/mcopy -i "$I" $T/IO.SYS ::/IO.SYS
  $M/mcopy -i "$I" $T/MSDOS.SYS ::/MSDOS.SYS
  $M/mattrib -i "$I" +s +h +r ::/IO.SYS ::/MSDOS.SYS
  $M/mcopy -o -i "$I" $T/COMMAND.COM ::/COMMAND.COM
  { printf '@echo off\r\nPATH \\TEST;\\WINDOWS\r\n'; sed 's/\r*$/\r/' "$AUTO"; } > $T/AUTOEXEC.BAT
  printf 'FILES=40\r\nBUFFERS=20\r\n' > $T/CONFIG.SYS
  $M/mcopy -o -i "$I" $T/AUTOEXEC.BAT $T/CONFIG.SYS ::/
  rm -rf $T
  $M/mmd -i "$I" ::/TEST 2>/dev/null || true
  [ $# -gt 0 ] && $M/mcopy -o -s -i "$I" "$@" ::/TEST/
  $M/mdir -i "$I" ::/ | tail -3
  exit 0
fi
F="$FD@@32256"
$M/mcopy -s -i "$F" ::/KERNEL.SYS ::/COMMAND.COM ::/FDCONFIG.SYS ::/FREEDOS $T/
$M/mcopy -o -i "$I" $T/KERNEL.SYS ::/KERNEL.SYS
$M/mcopy -o -i "$I" $T/COMMAND.COM ::/COMMAND.COM
$M/mcopy -o -i "$I" $T/FDCONFIG.SYS ::/FDCONFIG.SYS
$M/mcopy -o -s -i "$I" $T/FREEDOS ::/
rm -rf $T
{
  printf '@echo off\r\nSET DOSDIR=\\FREEDOS\r\nSET PATH=%%dosdir%%\\BIN;\\TEST;\\WINDOWS\r\n'
  sed 's/\r*$/\r/' "$AUTO"
} > /tmp/fdauto.$$
$M/mcopy -o -i "$I" /tmp/fdauto.$$ ::/FDAUTO.BAT
rm -f /tmp/fdauto.$$
$M/mmd -i "$I" ::/TEST 2>/dev/null || true
for f in "$@"; do
  $M/mcopy -o -s -i "$I" "$f" ::/TEST/
done
$M/mdir -i "$I" ::/ | tail -3
