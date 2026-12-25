#!/bin/bash
# build.sh - builds PadPort with Open Watcom v2 and NASM (Linux / WSL)
#   bin/WIN16: PADPORT.DRV      joystick driver for Windows 3.0 MME, 3.1, 95/98/ME
#   bin/NT:    PADPORT.SYS      kernel driver (parallel port pads, game port) for Windows NT 3.1 - 4.0
#              PADPORT.DLL      WINMM joystick driver for Windows NT 3.1 - 4.0
#              PADSET.EXE       installer for Windows NT
#   bin/DOS:   PADREAD.EXE      reads a device with the driver code (wiring test)
#   bin/TEST:  LPTPAD.EXE, JOYTEST.EXE   emulator test tools (tests/emu)
# WATCOM: Open Watcom directory (default ../ow, then ~/ow). OBJ, OUT: object and output directories.
set -e
SRC=$(cd "$(dirname "$0")" && pwd)
OBJ=${OBJ:-$SRC/obj}
OUT=${OUT:-$SRC/bin}
if [ -z "$WATCOM" ]; then
  if [ -d "$SRC/../ow/h" ]; then WATCOM=$SRC/../ow; else WATCOM=$HOME/ow; fi
fi
export WATCOM
export PATH=$WATCOM/binl64:$WATCOM/binl:$PATH
export INCLUDE=$WATCOM/h
W16=$OBJ/win16
NTO=$OBJ/nt
B16=$OUT/WIN16
BNT=$OUT/NT
mkdir -p $W16 $NTO $B16 $BNT

# ---------------------------------------------------------------- Windows 3.x / 9x (16 bit)
# -0: 8086 instructions (Windows 3.0 real mode), large model; -zu: SS != DS in libraries;
# the driver uses no C library start up code (-zl), JOYTEST.EXE the one of Open Watcom
CF16="-q -0 -ml -s -ox -wx -we -zl -bt=windows -DWINVER=0x0300 -I$WATCOM/h/win -I$SRC/src"
nasm -f obj -o $W16/libentry.obj $SRC/src/win16/libentry.asm
wcc $CF16 -zu -fo=$W16/w16pad.obj $SRC/src/win16/w16pad.c
wcc $CF16 -zu -fo=$W16/padport.obj $SRC/src/win16/padport.c
wcc $CF16 -zu -fo=$W16/padcfg.obj $SRC/src/pad/padcfg.c
(cd $W16 && wrc -q -r -30 -bt=windows -I$WATCOM/h/win -I$SRC/src/pad $SRC/src/pad/padcfg.rc -fo=$W16/padcfg.res)
{
  echo "format windows dll"
  echo "name $B16/PADPORT.DRV"
  echo "option modname=PADPORT"
  echo "option description 'joystick:PadPort virtual joystick and console pad driver'"
  echo "option quiet, heapsize=4096, map=$W16/padport.map"
  echo "option resource=$W16/padcfg.res"
  echo "segment type CODE preload fixed"
  echo "segment type DATA preload fixed"
  echo "file $W16/libentry.obj, $W16/padport.obj, $W16/padcfg.obj, $W16/w16pad.obj"
  echo "library $WATCOM/lib286/win/windows.lib, $WATCOM/lib286/win/clibl.lib"
  echo "export WEP.1 RESIDENT, DRIVERPROC.101, PADSETSTATE.102, PADCONFIG.103, PADCFGPROC.104"
} > $W16/padport.lnk
wlink @$W16/padport.lnk

# Windows 3.0 refuses modules that expect a newer Windows: mark them for 3.0
python3 $SRC/tools/nefix.py $B16/PADPORT.DRV
cp $SRC/install/OEMSETUP.INF $B16/

# ---------------------------------------------------------------- Windows NT 3.1 - 4.0 (32 bit)
# -3: 386 instructions; no C library (-zl); imports are checked against NT 3.1 (tools/checkimp.py)
CFNT="-q -3 -bt=nt -zl -s -ox -wx -we -zp8 -I$WATCOM/h/nt -I$SRC/src"
# PADPORT.SYS: the imports are named one by one, so that only functions of NT 3.1 are used
wcc386 ${CFNT/-I$WATCOM\/h\/nt/} -fo=$NTO/padsys.obj $SRC/src/nt/padsys.c
{
  echo "format windows nt"
  echo "runtime native=3.10"
  echo "name $BNT/PADPORT.SYS"
  echo "option quiet, nodefaultlibs, start='_DriverEntry@8', offset=0x10000, map=$NTO/padsys.map"
  echo "option description 'PadPort joystick and console pad driver for Windows NT'"
  for f in IoCreateDevice@28 IoDeleteDevice@4 IoCreateSymbolicLink@8 IoDeleteSymbolicLink@4 IoCompleteRequest@8 \
           RtlInitUnicodeString@8 RtlQueryRegistryValues@20 KeInitializeMutex@8 KeWaitForSingleObject@20 \
           KeReleaseMutex@8; do
    echo "import '_$f' 'ntoskrnl.exe'.${f%@*}"
  done
  for f in READ_PORT_UCHAR@4 WRITE_PORT_UCHAR@8 KeStallExecutionProcessor@4; do
    echo "import '_$f' 'hal.dll'.${f%@*}"
  done
  echo "file $NTO/padsys.obj"
} > $NTO/padsys.lnk
wlink @$NTO/padsys.lnk
python3 $SRC/tools/pecksum.py $BNT/PADPORT.SYS

wcc386 $CFNT -fo=$NTO/paddll.obj $SRC/src/nt/paddll.c
wcc386 $CFNT -fo=$NTO/padcfg.obj $SRC/src/pad/padcfg.c
(cd $NTO && wrc -q -r -bt=nt -I$WATCOM/h/nt -I$SRC/src/pad $SRC/src/pad/padcfg.rc -fo=$NTO/padcfg.res)
{
  echo "format windows nt dll"
  echo "runtime windows=3.10"
  echo "name $BNT/PADPORT.DLL"
  echo "option quiet, nodefaultlibs, start='_DllEntry@12', map=$NTO/paddll.map"
  echo "option description 'PadPort joystick driver for Windows NT'"
  echo "option resource=$NTO/padcfg.res"
  echo "library $WATCOM/lib386/nt/kernel32.lib, $WATCOM/lib386/nt/user32.lib, $WATCOM/lib386/nt/advapi32.lib"
  echo "export DriverProc='_DriverProc@20', PadSetState='_PadSetState@8', PadConfig='_PadConfig@4'"
  echo "file $NTO/paddll.obj, $NTO/padcfg.obj"
} > $NTO/paddll.lnk
wlink @$NTO/paddll.lnk

wcc386 $CFNT -fo=$NTO/padset.obj $SRC/src/nt/padset.c
{
  echo "format windows nt"
  echo "runtime console=3.10"
  echo "name $BNT/PADSET.EXE"
  echo "option quiet, nodefaultlibs, start='_mainCRTStartup', map=$NTO/padset.map"
  echo "option description 'PadPort installer for Windows NT'"
  echo "library $WATCOM/lib386/nt/kernel32.lib, $WATCOM/lib386/nt/user32.lib, $WATCOM/lib386/nt/advapi32.lib, $WATCOM/lib386/nt/winmm.lib"
  echo "file $NTO/padset.obj"
} > $NTO/padset.lnk
wlink @$NTO/padset.lnk

ls -l $B16 $BNT
# DOS test tool of the core (PADREAD.EXE)
mkdir -p $OBJ/dos $OUT/DOS
wcc -q -0 -ml -s -ox -wx -bt=dos -I$SRC/src -fo=$OBJ/dos/padread.obj $SRC/tests/dos/padread.c
wlink system dos name $OUT/DOS/PADREAD.EXE file $OBJ/dos/padread.obj option quiet, stack=4096
# LPTPAD.EXE: pads for the 86Box named pipe parallel port (Windows host tool, tests/emu)
mkdir -p $OBJ/emu $OUT/TEST
for f in lptpad:tests/emu/lptpad.c lptsim:tests/sim/lptsim.c; do
  wcc386 -q -bt=nt -ox -wx -I$WATCOM/h/nt -fo=$OBJ/emu/${f%%:*}.obj $SRC/${f#*:}
done
wlink system nt name $OUT/TEST/LPTPAD.EXE file $OBJ/emu/lptpad.obj, $OBJ/emu/lptsim.obj option quiet
# JOYTEST.EXE: automatic test of PADPORT.DRV (and PadMap, if present) in emulated Windows (tests/emu)
wcc ${CF16/-zl/} -zw -fo=$OBJ/emu/joytest.obj $SRC/tests/win16/joytest.c
wlink system windows name $OUT/TEST/JOYTEST.EXE file $OBJ/emu/joytest.obj option quiet, heapsize=1024, stack=8192
python3 $SRC/tools/nefix.py $OUT/TEST/JOYTEST.EXE
