#!/usr/bin/env python3
"""Each Z80 scan (src/sim.asm, run in nextmodel) against the C remake's, byte for byte, on all 8 scenarios.
Needs the files from build.sh and your Original_IBM/SimCity_Combined."""
import subprocess, sys, tempfile, collections
from pathlib import Path
R = Path(__file__).resolve().parents[1]; ROOT = R.parent; B = R / "build"
sys.path.insert(0, str(ROOT / "tools")); sys.path.insert(0, str(R / "tools"))
from lzss import unlzss
from convert import SCEN
W = Path(tempfile.mkdtemp(dir=B)); src = ROOT / "Remake_SDL3/src"
subprocess.run(["clang", "-O2", "-Wno-everything", "-o", B / "nextmodel", R / "test/nextmodel.c"], check=True)
subprocess.run(["clang", "-O2", "-Wno-everything", f"-I{src}", "-o", B / "simref", R / "test/simref.c"] + [src / (n + ".c") for n in "rng sim zone traffic scan eval disaster sprite tools terrain city".split()] + ["-lm"], check=True)
VARS = "cc_x cc_y cc_x2 cc_y2 res_pop max_power ps_n num_power pw_msg lv_avg pol_avg crime_avg pol_x pol_y".split()
WIDE = {"res_pop", "max_power", "ps_n", "num_power"}
PAGES = dict(land=(70, 0, 3000), pol=(70, 3000, 3000), pop=(70, 6000, 3000), crime=(70, 9000, 3000), trf=(70, 12000, 3000), ter=(70, 15000, 750), power=(73, 0, 1600), stack=(73, 1600, 6000))
VMAPS = dict(fire="fire_st", police="police", com="com_rate", rate="fire_rate", peff="police_eff")
SCANS = dict(d=("dec_traffic", ["trf"]), f=("fire_analysis", ["fire", "rate"]), p=("popden_scan", ["pop", "com", "v:cc_x", "v:cc_y", "v:cc_x2", "v:cc_y2"]),
             t=("ptl_scan", ["land", "pol", "ter", "v:lv_avg", "v:pol_avg", "v:pol_x", "v:pol_y"]), c=("crime_scan", ["crime", "police", "peff", "v:crime_avg"]),
             w=("power_scan", ["power", "v:num_power", "v:pw_msg", "v:ps_n"]))
def put_word(d, n, v): (d / n).write_bytes(int(min(v, 65535)).to_bytes(2, "little") if n in WIDE else bytes([v & 255]))
fails = 0; cost = collections.defaultdict(list)
ticks = [int(a) for a in sys.argv[1:]] or [0, 60, 300]
STRESS = 200
for i, name in enumerate(SCEN + [f'stress{j}' for j in range(STRESS)]):
    psn = W / "city.bin"; stress = i - len(SCEN) + 1
    psn.write_bytes(unlzss((ROOT / "Original_IBM/SimCity_Combined/base" / ((SCEN[0] if stress > 0 else name) + ".PSN")).read_bytes()))
    for t in ([0] if stress > 0 else ticks):
        for k, (label, outs) in ({"w": SCANS["w"]} if stress > 0 else SCANS).items():
            for f in W.glob("*.in"): f.unlink()
            for f in W.glob("*.out"): f.unlink()
            subprocess.run([B / "simref", psn, str(t), k, W] + ([str(stress)] if stress > 0 else []), check=True)
            vin = dict(zip(VARS, map(int, (W / "vars.in").read_text().split()))); vout = dict(zip(VARS, map(int, (W / "vars.out").read_text().split())))
            a = ["run", "20"]
            for s, p in enumerate((40, 41, 42)): a += ["slot", str(2 + s), str(p)]
            a += ["loadp", "40", "0", "24000", W / "map.in"]
            for n, (p, o, l) in PAGES.items(): a += ["loadp", str(p), str(o), str(l), W / (n + ".in")]
            for n, lab in VMAPS.items(): a += ["loadv", lab, "390", W / (n + ".in")]
            for n in VARS:
                put_word(W, n, vin[n]); a += ["loadv", n, "2" if n in WIDE else "1", W / n]
            a += ["call", label]
            for o in outs:
                if o.startswith("v:"): a += ["dumpv", o[2:], "2" if o[2:] in WIDE else "1", W / "got_" "x"]; a[-1] = W / ("got_" + o[2:])
                elif o in PAGES: p, q, l = PAGES[o]; a += ["dumpp", str(p), str(q), str(l), W / ("got_" + o)]
                else: a += ["dumpv", VMAPS[o], "390", W / ("got_" + o)]
            r = subprocess.run([str(x) for x in [B / "nextmodel", B / "sd/SIMCITY/SIMCITY.NEX", B / "main.map", *a]], capture_output=True, text=True)
            if r.returncode: print(name, t, label, "FAILED", r.stderr.strip()); fails += 1; continue
            cost[label + (" (stress)" if stress > 0 else "")].append([int(x) for x in (r.stdout.split("T")[0].split()[-1], r.stdout.split("read")[-1].split()[0])])
            for o in outs:
                g = (W / ("got_" + o.replace("v:", ""))).read_bytes()
                if o.startswith("v:"): ok = int.from_bytes(g, "little") == vout[o[2:]]; info = (int.from_bytes(g, "little"), vout[o[2:]])
                else: w = (W / (o + ".out")).read_bytes(); bad = [j for j in range(len(g)) if g[j] != w[j]]; ok = not bad; info = (len(bad), bad[:3])
                if not ok: fails += 1; print(name, "tick", t, label, o, "DIFFERS", info)
print("cases:", len(SCEN) * len(ticks) * len(SCANS) + STRESS, "failures:", fails)
for l, c in cost.items():
    print(f"{l:22} worst {max(x[0] for x in c)/28000:6.1f} ms, with a wait state per read {max(x[1] for x in c)/28000:6.1f} ms")
sys.exit(fails > 0)
