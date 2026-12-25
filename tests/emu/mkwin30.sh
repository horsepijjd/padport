#!/bin/bash
# mkwin30.sh IMG [DISPLAY] - adds Windows 3.0 with Multimedia Extensions (files of the
# Creative Labs OEM CD, MWIN directory) to a test image made by mkdosimg.sh, without Setup:
# C:\WINDOWS (programs, WIN.COM, WIN.INI, SYSTEM.INI) and C:\WINDOWS\SYSTEM (everything).
# DISPLAY: vga (VGA 640x480 16 colours, default), cga (640x200 monochrome), mcga256 (320x200).
# PADPORT.DRV is copied too ([drivers] joystick=padport.drv), and PadMap from PADMAP_BIN.
set -e
IMG=$1; DISP=${2:-vga}
SRC=$(cd "$(dirname "$0")/../.." && pwd)
MW=${MWIN:-$SRC/.ref/win30/MWIN}
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
I="$IMG@@32256"
T=$(mktemp -d)
case $DISP in
  cga)     DRV=cga.drv;     GR2=cga.gr2;      GR3=cga.gr3; LGO=cgalogo; SYS=cgasys.fon; FIX=cgafix.fon; OEM=cgaoem.fon; VDD=*vddcga ;;
  mcga256) DRV=mcga256.drv; GR2=vgacolor.gr2; GR3=vga.gr3; LGO=vgalogo; SYS=lrsys.fon;  FIX=lrfix.fon;  OEM=lroem.fon;  VDD=*vddvga ;;
  *)       DRV=vga.drv;     GR2=vgacolor.gr2; GR3=vga.gr3; LGO=vgalogo; SYS=vgasys.fon; FIX=vgafix.fon; OEM=vgaoem.fon; VDD=*vddvga ;;
esac
cat $MW/WIN.CNF $MW/${LGO^^}.LGO $MW/${LGO^^}.RLE > $T/WIN.COM
cat > $T/SYSTEM.INI <<EOF
[boot]
shell=progman.exe
display.drv=$DRV
system.drv=system.drv
comm.drv=comm.drv
network.drv=
oemfonts.fon=$OEM
fonts.fon=$SYS
fixedfon.fon=$FIX
386grabber=$GR3
286grabber=$GR2
mouse.drv=mouse.drv
keyboard.drv=keyboard.drv
sound.drv=mmsound.drv
language.dll=
drivers=timer

[drivers]
timer=timer.drv
joystick=padport.drv

[mci]

[keyboard]
type=4
subtype=0
keyboard.dll=
oemansi.bin=

[386Enh]
display=$VDD
keyboard=*vkd
mouse=*vmd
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
device=*vhd
device=*vfd
device=*vpd
device=*parity
device=*biosxlat
device=*vcd
device=*vmcpd
device=*combuff
device=*cdpscsi
device=vtdapi.386
local=CON
FileSysChange=off

[standard]

[NonWindowsApp]

[padport.drv]
Joystick1=api
Joystick2=${PADPORT2:-snes, lpt1, 10, delay=3000, sync}
EOF
sed 's/$/\r/' -i $T/SYSTEM.INI
sed 's/\r*$/\r/' $MW/WIN.SRC > $T/WIN.INI
$M/mmd -i "$I" ::/WINDOWS ::/WINDOWS/SYSTEM 2>/dev/null || true
# everything to SYSTEM; programs and help files also to WINDOWS
$M/mcopy -o -i "$I" $MW/* ::/WINDOWS/SYSTEM/ >/dev/null
for f in PROGMAN.EXE TASKMAN.EXE WINFILE.EXE CONTROL.EXE CONTROL3.EXE NOTEPAD.EXE CLOCK.EXE CALC.EXE \
         MPLAYER.EXE SOUNDREC.EXE WINHELP.EXE SYSEDIT.EXE MSDOS.EXE RECORDER.EXE RECORDER.DLL CONTROL.INI \
         WINHELP.INI CPL.HLP CONTROL.HLP PROGMAN.HLP; do
  [ -f $MW/$f ] && $M/mcopy -o -i "$I" $MW/$f ::/WINDOWS/ >/dev/null
done
$M/mcopy -o -i "$I" $T/WIN.COM $T/SYSTEM.INI $T/WIN.INI ::/WINDOWS/
# HIMEM.SYS of Windows 3.0 (standard mode does not accept FreeDOS's HIMEMX)
printf 'FILES=40\r\nBUFFERS=20\r\nLASTDRIVE=Z\r\nDEVICE=\\WINDOWS\\SYSTEM\\HIMEM.SYS\r\nDOS=HIGH\r\nSHELL=\\FREEDOS\\BIN\\COMMAND.COM \\FREEDOS\\BIN /E:2048 /P=\\FDAUTO.BAT\r\n' > $T/FDCONFIG.SYS
$M/mcopy -o -i "$I" $T/FDCONFIG.SYS ::/FDCONFIG.SYS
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
$M/minfo -i "$I" >/dev/null && $M/mdir -i "$I" ::/WINDOWS | tail -2
