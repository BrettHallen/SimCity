#!/bin/sh
# Builds build/sd/SIMCITY/, the folder to copy to the SD card, from your own game files. Needs Python 3 and zxbasm (pip3 install zxbasic).
#   ./build.sh [path/to/SimCity_Combined]
set -e
cd "$(dirname "$0")"
command -v zxbasm >/dev/null || { echo "zxbasm not found: pip3 install zxbasic" >&2; exit 1; }
mkdir -p build/sd/SIMCITY
python3 tools/convert.py "${1:-../Original_IBM/SimCity_Combined}" build
zxbasm --zxnext src/main.asm -o build/main.bin -M build/main.map
P=40; MAPS=""
for n in 1 2 3 4 5 6 7 8; do MAPS="$MAPS $P:build/map$n.bin"; P=$((P+3)); done
python3 tools/make_nex.py build/main.bin build/sd/SIMCITY/SIMCITY.NEX 30:build/tiles.bin 38:build/palette.bin $MAPS
