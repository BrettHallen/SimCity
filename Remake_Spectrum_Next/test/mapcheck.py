#!/usr/bin/env python3
"""MapScan in Z80 (src/mapscan.asm, in nextmodel) against the C remake's, byte for byte: the map, overlays, counts,
sprites and random numbers. Scenarios as they run, then with made-up trouble (fires, floods, every building).
usage: mapcheck.py [number of made-up cases]"""
import subprocess, sys, tempfile, collections
from pathlib import Path
R = Path(__file__).resolve().parents[1]; ROOT = R.parent; B = R / "build"
sys.path.insert(0, str(ROOT / "tools")); sys.path.insert(0, str(R / "tools"))
from lzss import unlzss
from convert import SCEN
W = Path(tempfile.mkdtemp(dir=B)); src = ROOT / "Remake_SDL3/src"
subprocess.run(["clang", "-O2", "-Wno-everything", "-o", B / "nextmodel", R / "test/nextmodel.c"], check=True)
subprocess.run(["clang", "-O2", "-Wno-everything", f"-I{src}", "-o", B / "mapref", R / "test/mapref.c"] + [src / (n + ".c") for n in "sim zone traffic scan eval disaster tools terrain city".split()] + ["-lm"], check=True)
L = {}
for line in (B / "main.map").read_text().splitlines():
    if ": ." in line: a, n = line.split(": ."); L[n.strip()] = int(a, 16)
vlen = L["ms_vars_end"] - L["ms_vars"]
PAGES = dict(land=(70, 0, 3000), pol=(70, 3000, 3000), pop=(70, 6000, 3000), trf=(70, 12000, 3000), power=(73, 0, 1600), stack=(73, 1600, 6000))
VM = dict(fire="fire_st", police="police", com="com_rate", rate="fire_rate", rog="rate_og")
names = "fire_cnt road_total rail_total com_pop ind_pop res_z com_z ind_z hosp_pop church_pop police_pop firest_pop stad_pop coal_pop nuke_pop port_pop aport_pop zone_cnt pwrd_cnt r_valve c_valve i_valve road_effect fire_effect police_effect total_pop flood_cnt msg_port traf_x traf_y cop_life cop_rep cop_hx cop_hy plane_x plane_y ship_snd".split()
assert vlen == 37 * 2 + 48 + 11, vlen
def wd(b, i): return b[i] | b[i + 1] << 8
fails = 0; cost = {}; seen = collections.Counter()
def case(tag, psn, ticks, mode, seed, kind):
    global fails
    subprocess.run([B / "mapref", psn, str(ticks), str(mode), str(seed), W], check=True)
    ex = (W / "extra.in").read_bytes(); rg = (W / "rng.in").read_bytes()
    for i, g in enumerate(("r", "s")):
        ring, total = rg[14*i:14*i+12], rg[14*i+12:14*i+14]
        (W / f"rng{g}").write_bytes(L[f"{g}n_ring"].to_bytes(2, "little") + total + ring)
    (W / "c9").write_bytes(ex[4:6]); (W / "rp").write_bytes(ex[0:2]); (W / "sn").write_bytes(ex[2:4])
    a = ["run", 20]
    for s in range(3): a += ["slot", 2 + s, 40 + s]
    a += ["loadp", 40, 0, 24000, W / "map.in"]
    for n, (p, o, l) in PAGES.items(): a += ["loadp", p, o, l, W / (n + ".in")]
    for n, lab in VM.items(): a += ["loadv", lab, 390, W / (n + ".in")]
    a += ["loadv", "ms_vars", vlen, W / "vars.in", "loadv", "rn_ptr", 16, W / "rngr", "loadv", "sn_ptr", 16, W / "rngs",
          "loadv", "cchr9", 2, W / "c9", "loadv", "res_pop", 2, W / "rp", "loadv", "ps_n", 2, W / "sn", "call", "map_scan",
          "dumpp", 40, 0, 24000, W / "g.map"]
    for n, (p, o, l) in PAGES.items(): a += ["dumpp", p, o, l, W / ("g." + n)]
    for n, lab in VM.items(): a += ["dumpv", lab, 390, W / ("g." + n)]
    a += ["dumpv", "ms_vars", vlen, W / "g.vars", "dumpv", "rn_ptr", 16, W / "g.r", "dumpv", "sn_ptr", 16, W / "g.s", "dumpv", "res_pop", 2, W / "g.rp", "dumpv", "ps_n", 2, W / "g.sn"]
    r = subprocess.run([str(x) for x in [B / "nextmodel", B / "sd/SIMCITY/SIMCITY.NEX", B / "main.map", *a]], capture_output=True, text=True)
    bad = []
    if r.returncode: bad.append("stopped: " + r.stderr.strip())
    else:
        for n in ["map", *PAGES, *VM]:
            g, w = (W / ("g." + n)).read_bytes(), (W / (n + ".out")).read_bytes()
            if n == "stack":            # only the entries in use
                k = wd((W / "extra.out").read_bytes(), 2) * 2 + 2; g, w = g[2:k], w[2:k]
            d = [i for i in range(len(w)) if g[i] != w[i]]
            if d:
                i = d[0]; bad.append(f"{n}: {len(d)} bytes, first at {i}" + (f" = x{i//200} y{i%200//2}: {wd(g, i & ~1):04x} not {wd(w, i & ~1):04x} (was {wd((W/'map.in').read_bytes(), i & ~1):04x})" if n == "map" else ""))
        g, w = (W / "g.vars").read_bytes(), (W / "vars.out").read_bytes()
        for i, n in enumerate(names):
            if wd(g, 2*i) != wd(w, 2*i): bad.append(f"{n}: {wd(g, 2*i)} not {wd(w, 2*i)}")
        if g[74:] != w[74:]: bad.append("sprites or flags: " + str([i for i in range(74, len(w)) if g[i] != w[i]]))
        x = (W / "extra.out").read_bytes()
        if (W / "g.rp").read_bytes() != x[0:2]: bad.append("res_pop")
        if (W / "g.sn").read_bytes() != x[2:4]: bad.append("stack count")
        for i, gn in enumerate(("r", "s")):
            z = (W / ("g." + gn)).read_bytes(); p = wd(z, 0) - L[f"{gn}n_ring"]; got = z[4+p:16] + z[4:4+p] + z[2:4]
            if got != (W / "rng.out").read_bytes()[14*i:14*i+14]: bad.append("random numbers " + gn)
        t = int(r.stdout.split(" T ")[0].split()[-1]); tw = int(r.stdout.split("read")[-1].split()[0])
        cost.setdefault(kind, []).append((t, tw))
        inn = (W / "vars.in").read_bytes()
        for i, n in enumerate(names):
            if wd(inn, 2*i) != wd(w, 2*i): seen[n] += 1
        for k in (1, 2, 3, 4, 7):
            if wd(inn, 74 + 2*k) != wd(w, 74 + 2*k): seen[f"sprite{k}"] += 1
        m0, m1 = (W / "map.in").read_bytes(), (W / "map.out").read_bytes(); seen["map bytes changed"] += sum(x != y for x, y in zip(m0, m1))
    if bad:
        fails += 1
        if fails < 6: print(tag, "DIFFERS:", "; ".join(bad[:6]))
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300
psns = []
for name in SCEN:
    p = W / (name + ".city"); p.write_bytes(unlzss((ROOT / "Original_IBM/SimCity_Combined/base" / (name + ".PSN")).read_bytes())); psns.append(p)
total = 0
for i, p in enumerate(psns):
    for t in (0, 1, 7, 60, 150, 300, 600):
        case(f"{SCEN[i]} tick {t}", p, t, 0, i * 10 + t + 1, "scenarios"); total += 1
for k in range(N):
    case(f"made-up {k}", psns[k % 8], k % 5 * 40, 1 + k % 2, k + 1, "made-up"); total += 1
for k in range(40):
    case(f"meltdown {k}", psns[0], 0, 3, k + 1, "meltdown"); total += 1
print("cases:", total, "failures:", fails)
for k, c in cost.items():
    print(f"{k:10} worst {max(x[0] for x in c)/28000:6.1f} ms, with a wait state per read {max(x[1] for x in c)/28000:6.1f} ms")
print("cases where each changed:", dict(sorted(seen.items())))
sys.exit(fails > 0)
