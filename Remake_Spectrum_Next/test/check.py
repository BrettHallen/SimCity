#!/usr/bin/env python3
"""Runs build/sd/SIMCITY/SIMCITY.NEX in test/nextmodel.c and compares the screen, pixel for pixel,
with the map drawn directly from the converted files. Writes build/shots/*.png"""
import subprocess, sys
from pathlib import Path
from PIL import Image
R = Path(__file__).resolve().parents[1]; B = R / "build"; S = B / "shots"; S.mkdir(exist_ok=True)
subprocess.run(["clang", "-O2", "-Wall", "-o", B / "nextmodel", R / "test/nextmodel.c"], check=True)
P, T = (B / "palette.bin").read_bytes(), (B / "tiles.bin").read_bytes()
rgb = [((P[i*2] >> 5) * 255 // 7, (P[i*2] >> 2 & 7) * 255 // 7, ((P[i*2] & 3) << 1 | P[i*2+1]) * 255 // 7) for i in range(256)]
def want(n, cx, cy):
    M = (B / f"map{n}.bin").read_bytes(); im = Image.new("RGB", (320, 256)); px = im.load()
    for tx in range(40):
        for ty in range(32):
            o = ((cx + tx) * 100 + cy + ty) * 2; t = (M[o] | M[o+1] << 8) & 1023
            if t == 4: t = 2
            for x in range(8):
                for y in range(8): px[tx*8+x, ty*8+y] = rgb[T[t*64+x*8+y]]
    return im
fails = 0
def run(name, n, script):
    global fails
    ppm = S / (name + ".ppm")
    o = subprocess.run([B / "nextmodel", B / "sd/SIMCITY/SIMCITY.NEX", B / "main.map", *script.split(), "shot", ppm, "peek", "cam_x", "peek", "cam_y"],
                       capture_output=True, text=True)
    if o.returncode: print(name, "FAILED", o.stderr); fails += 1; return
    v = dict(l.split(" = ") for l in o.stdout.splitlines() if " = " in l); cx, cy = int(v["cam_x"]), int(v["cam_y"])
    got = Image.open(ppm).convert("RGB"); w = want(n, cx, cy)
    d = sum(a != b for a, b in zip(got.getdata(), w.getdata())); fails += d > 0
    got.resize((640, 512), 0).save(S / (name + ".png")); ppm.unlink()
    print(f"{name:14} camera {cx},{cy}: {d} pixels wrong")
    for l in o.stdout.splitlines():
        if " T " in l: print("   ", l)
run("start", 1, "run 20")
for n in range(2, 9): run(f"scenario{n}", n, f"run 20 key {n} run 20 nokey run 2")
for k in "QAOP": run("far_" + k, 2, f"run 20 key 2 run 20 key {k} run 250 nokey run 4")
run("diagonal", 2, "run 20 key 2 run 20 key P run 37 key A run 41 key O run 13 key Q run 9 nokey run 4")
run("corner", 2, "run 20 key 2 run 20 key O run 250 key Q run 250 nokey run 4")
run("timings", 1, "time full_draw full_done run 20 key P time frame_start frame_end time frame_start frame_end key A time frame_start frame_end time frame_start frame_end nokey run 4")
o = subprocess.run([B / "nextmodel", B / "sd/SIMCITY/SIMCITY.NEX", B / "main.map", *"run 20 key 2 run 20 call bench_scan call bench_smooth".split()], capture_output=True, text=True)
print(o.stdout, o.stderr)
sys.exit(fails > 0)
