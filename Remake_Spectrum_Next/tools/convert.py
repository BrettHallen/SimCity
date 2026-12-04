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

def cdiv(a, b): return int(a / b)
def cmod(a, b): return a - b * cdiv(a, b)
def zpop(t):                            # scan.c GetPDen * 8, at most 254 (free zones apart)
    if t < 423: v = cmod(cdiv(t - 265, 9), 4) * 8 + 16
    elif t < 612: v = (0 if t == 427 else cmod(cdiv(t - 436, 9), 5) + 1) * 8
    elif t < 693: v = (0 if t == 616 else cmod(cdiv(t - 625, 9), 4) + 1) * 8
    else: v = 0
    return min(v * 8, 254) & 255
def pval(t):                            # scan.c GetPValue
    if t < 208: return 25 if t >= 144 else 10 if t >= 80 else 0 if t >= 64 else 60 if t >= 56 else -40 if t >= 52 else 0
    return 0 if t < 621 else 50 if t < 693 else 60 if t < 761 else 0
def zraw(t):                            # population of a zone's centre tile (RZPop, CZPop, IZPop)
    if t < 423: return (cmod(cdiv(t - 265, 9), 4) * 8 + 16) & 255
    if t < 612: return 0 if t == 427 else (cmod(cdiv(t - 436, 9), 5) + 1) & 255
    return 0 if t == 616 else (cmod(cdiv(t - 625, 9), 4) + 1) & 255
def smoke():                            # zone.c SetSmoke: offsets 1 and 2, st1, smoke 1 and 2, st2 (12 bytes)
    on = (1,0,1,1,0,0,1,1); dx1 = (-1,0,1,0,0,0,0,1); dy1 = (-1,0,-1,-1,0,0,-1,-1)
    dx2 = (-1,0,1,1,0,0,1,1); dy2 = (-1,0,0,-1,0,0,-1,0)
    an1 = (0,0,32,40,0,0,48,56); an2 = (0,0,36,44,0,0,52,60)
    st1 = (621,0,641,649,0,0,676,686); st2 = (621,0,644,650,0,0,677,689)
    return "smoke_table:\n" + "".join("            dw " + ", ".join(str(v & 65535) for v in
        ((dx1[i]*200 + dy1[i]*2, dx2[i]*200 + dy2[i]*2, st1[i], 0xEB54 + an1[i], 0xEB54 + an2[i], st2[i]) if on[i] else (0,)*6)) + "\n" for i in range(8))

def tables():
    r = ""
    for n, f in (("zpop_table", zpop), ("pval_table", pval)):
        r += n + ":\n" + "".join("            db " + ", ".join(str(f(t) & 255) for t in range(i, i + 16)) + "\n" for i in range(0, 1024, 16))
    r += "pop_table:\n" + "".join("            db " + ", ".join(str(zraw(t)) for t in range(i, min(i + 16, 694))) + "\n" for i in range(240, 694, 16))
    return r + smoke()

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
    (out / "tables.asm").write_text(tables())
    print("converted", len(SCEN), "scenarios and 960 tiles to", out)

if __name__ == "__main__":
    main()
