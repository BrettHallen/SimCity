#!/usr/bin/env python3
"""Converts YOUR OWN SimCity files for the Next prototype. Output is game data: keep it in build/ (git-ignored).
usage: convert.py [Original_IBM/SimCity_Combined] [build]
  tiles.bin    960 map tiles 8x8, 64 bytes each, stored column by column (as Layer 2 320x256 is)
  palette.bin  256 x 2 bytes, RRRGGGBB then 0000000B
  mapN.bin     scenario N (1-8): 120x100 cells, column by column, 16-bit little endian"""
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from lzss import unlzss

SCEN = ["DULLSVIL", "SANFRAN", "HAMBURG", "BERN", "TOKYO", "DETROIT", "BOSTON", "RIO"]
MAP_OFF = 128 + 6 * 480 + 240      # file header, six histories, misc (city.c city_load)

def rgb333(r6, g6, b6):
    return r6 * 7 // 63, g6 * 7 // 63, b6 * 7 // 63

def main():
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "Original_IBM/SimCity_Combined"
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "build"
    out.mkdir(parents=True, exist_ok=True)
    d = unlzss((src / "classic/MCGADAT.PGF").read_bytes())
    pal = bytearray()
    for i in range(256):
        r, g, b = rgb333(*d[i * 3:i * 3 + 3])
        hi = r << 5 | g << 2 | b >> 1
        if hi == 0xE3:             # the Next's see-through colour: one green step away
            hi = 0xE7
        pal += bytes([hi, b & 1])
    (out / "palette.bin").write_bytes(pal)
    t = d[768:768 + 61440]
    tiles = bytearray()
    for n in range(960):
        for x in range(8):
            tiles += bytes(t[n * 64 + y * 8 + x] for y in range(8))
    (out / "tiles.bin").write_bytes(tiles)
    for n, name in enumerate(SCEN, 1):
        c = unlzss((src / "base" / (name + ".PSN")).read_bytes())
        m = c[MAP_OFF:MAP_OFF + 24000]
        assert len(m) == 24000
        (out / f"map{n}.bin").write_bytes(b"".join(m[i:i + 2][::-1] for i in range(0, 24000, 2)))
    print("converted", len(SCEN), "scenarios and 960 tiles to", out)

if __name__ == "__main__":
    main()
