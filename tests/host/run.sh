#!/bin/sh
# run.sh - builds and runs the host tests of the PADPORT core with the pad model
set -e
cd "$(dirname "$0")"
OUT=${OBJ:-../../obj}/host
mkdir -p "$OUT"
cc -std=c99 -O1 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -o "$OUT/padtest" padtest.c ../sim/lptsim.c
"$OUT/padtest"
