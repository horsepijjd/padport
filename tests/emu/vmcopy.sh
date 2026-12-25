#!/bin/bash
# vmcopy.sh IMG DESTDIR FILES... - copies files into the first partition of a stopped VM disk
#   e.g. vmcopy.sh obj/vm/nt4.img /PADPORT bin/NT/PADPORT.SYS (paths relative to the repository)
set -e
cd "$(dirname "$0")/../.."
export MTOOLS_SKIP_CHECK=1
M=${MTOOLS:-$HOME/qemu-local/root/usr/bin}
img=$1; dst=$2; shift 2
$M/mmd -D s -i "$img@@32256" "::$dst" </dev/null 2>/dev/null || true
for f in "$@"; do
  $M/mcopy -o -i "$img@@32256" "$f" "::$dst/"
  echo "copied $f -> $dst"
done
