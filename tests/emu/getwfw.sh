#!/bin/bash
# getwfw.sh IMG - copies C:\WFW (expanded Windows for Workgroups 3.11 files) out of the image
# built and run for t_expand.bat into .ref/wfw311x
set -e
SRC=$(cd "$(dirname "$0")/../.." && pwd)
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
export MTOOLS_SKIP_CHECK=1
I="$1@@32256"
D="$SRC/.ref/wfw311x"
$M/mtype -i "$I" ::/TEST/DONE.TXT
mkdir -p "$D"
$M/mcopy -n -o -i "$I" '::/WFW/*' "$D/"
ls "$D" | wc -l
ls -la "$D/USER.EXE" "$D/KRNL386.EXE" "$D/WIN386.EXE" "$D/MMSYSTEM.DLL"
