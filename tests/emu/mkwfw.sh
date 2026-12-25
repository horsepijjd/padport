#!/bin/bash
# mkwfw.sh IMG - adds Windows for Workgroups 3.11 (files expanded from the retail floppies into
# .ref/wfw311x, see wfw311 notes in README) to a test image made by mkdosimg.sh (MSDOS=1),
# without Setup and without networking, 386 enhanced mode, VGA. PADPORT.DRV is copied too
# ([drivers] joystick=padport.drv), and PadMap from PADMAP_BIN.
set -e
IMG=$1
SRC=$(cd "$(dirname "$0")/../.." && pwd)
WF=${WFW:-$SRC/.ref/wfw311x}
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
I="$IMG@@32256"
T=$(mktemp -d)
cat $WF/WIN.CNF $WF/VGALOGO.LGO $WF/VGALOGO.RLE > $T/WIN.COM
cat > $T/SYSTEM.INI <<EOF
[boot]
shell=progman.exe
network.drv=
mouse.drv=mouse.drv
language.dll=
sound.drv=mmsound.drv
comm.drv=comm.drv
keyboard.drv=keyboard.drv
system.drv=system.drv
386grabber=vga.3gr
oemfonts.fon=vgaoem.fon
286grabber=vgacolor.2gr
fixedfon.fon=vgafix.fon
fonts.fon=vgasys.fon
display.drv=vga.drv
drivers=mmsystem.dll

[keyboard]
subtype=
type=4
keyboard.dll=
oemansi.bin=

[boot.description]
keyboard.typ=Enhanced 101 or 102 key US and Non US keyboards
mouse.drv=Microsoft or IBM PS/2
language.dll=English (American)
system.drv=MS-DOS System
codepage=437
woafont.fon=English (437)
aspect=100,96,96
display.drv=VGA

[386Enh]
32BitDiskAccess=OFF
device=*int13
device=*wdctrl
mouse=*vmd
ebios=*ebios
woafont=dosapp.fon
display=*vddvga
EGA80WOA.FON=EGA80WOA.FON
EGA40WOA.FON=EGA40WOA.FON
CGA80WOA.FON=CGA80WOA.FON
CGA40WOA.FON=CGA40WOA.FON
keyboard=*vkd
network=*dosnet,*vnetbios
device=vtdapi.386
device=*vpicd
device=*vtd
device=*reboot
device=*vdmad
device=*vsd
device=*v86mmgr
device=*pageswap
device=*dosmgr
device=*vmpoll
device=*wshell
device=*BLOCKDEV
device=*PAGEFILE
device=*vfd
device=*parity
device=*biosxlat
device=*vcd
device=*vmcpd
device=*combuff
device=*cdpscsi
device=vcomm.386
device=serial.386
device=lpt.386
device=ifsmgr.386
device=vcache.386
device=vshare.386
local=CON
FileSysChange=off
PagingFile=C:\WINDOWS\WIN386.SWP
MaxPagingFileSize=4096

[standard]

[NonWindowsApp]
localtsrs=dosedit,ced

[mci]
WaveAudio=mciwave.drv
Sequencer=mciseq.drv
CDAudio=mcicda.drv

[drivers]
timer=timer.drv
midimapper=midimap.drv
joystick=padport.drv

[padport.drv]
Joystick1=api
Joystick2=${PADPORT2:-snes, lpt1, 10, delay=3000, sync}
EOF
sed 's/$/\r/' -i $T/SYSTEM.INI
sed 's/\r*$/\r/' $WF/WIN.SRC > $T/WIN.INI
$M/mmd -i "$I" ::/WINDOWS ::/WINDOWS/SYSTEM 2>/dev/null || true
$M/mcopy -o -i "$I" $WF/* ::/WINDOWS/SYSTEM/ >/dev/null
for f in PROGMAN.EXE TASKMAN.EXE WINFILE.EXE CONTROL.EXE NOTEPAD.EXE CLOCK.EXE MPLAYER.EXE SOUNDREC.EXE \
         WINHELP.EXE SYSEDIT.EXE CONTROL.INF; do
  [ -f $WF/$f ] && $M/mcopy -o -i "$I" $WF/$f ::/WINDOWS/ >/dev/null
done
$M/mcopy -o -i "$I" $T/WIN.COM $T/SYSTEM.INI $T/WIN.INI ::/WINDOWS/
printf 'FILES=40\r\nBUFFERS=20\r\nDEVICE=C:\\WINDOWS\\SYSTEM\\HIMEM.SYS\r\nDOS=HIGH\r\n' > $T/CONFIG.SYS
$M/mcopy -o -i "$I" $T/CONFIG.SYS ::/CONFIG.SYS
$M/mcopy -o -i "$I" $SRC/bin/WIN16/PADPORT.DRV ::/WINDOWS/SYSTEM/
# PadMap (separate repository): PADMAP_BIN, default a padmap checkout next to this one
PM=${PADMAP_BIN:-$SRC/../padmap/bin}
if [ -f $PM/PADMAP.EXE ]; then
  $M/mcopy -o -i "$I" $PM/PADHOOK.DLL ::/WINDOWS/SYSTEM/
  $M/mcopy -o -i "$I" $PM/PADMAP.EXE ::/WINDOWS/
else
  echo "no PADMAP.EXE in $PM: the PadMap checks of JOYTEST will fail" >&2
fi
rm -rf $T
$M/mdir -i "$I" ::/WINDOWS | tail -2
