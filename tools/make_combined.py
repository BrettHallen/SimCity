#!/usr/bin/env python3
"""
Build one folder that holds the best copy of every SimCity file, from YOUR OWN copies.

    python3 tools/make_combined.py Original_IBM Original_IBM/SimCity_Combined

It only copies. Nothing is changed, and existing files in the output are never
overwritten with something different. The result is game data: keep it git-ignored.

    base/     v1.07: the game program, all 16-colour and mono art, sounds, scenarios
    classic/  Classic 2.00: 256-colour art, VGA title, new screens, graphics sets,
              game text, Sound Blaster sounds, music, pictures
    v102/     v1.02: art with the green monster, and its sound bank
    v110/     v1.10: graphics sets for EGA 320x200, each set's own sounds, older
              256-colour screens, and the sets that differ from Classic
Left out on purpose: every program except v1.07's (v1.10's is wrapped in a crack
loader) and Classic's damaged SOUNDDAT.PSF.
"""
import hashlib, os, re, shutil, sys

SETS = 'ASIA|MEDI|WEST|FUSA|FEUR|MOON'
DAT = r'(CEGA|SEGA|TDY|CGA|MONO)DAT\.PGF'
RULES = [   # (output folder, version folder must contain, file name must match, why)
    ('base', 'v1.07', DAT, 'v1.07 art (red monster)'),
    ('base', 'v1.07', r'(CEGA|SEGA|TDY|CGA|MONO)(NTRO|SCEN)\.PPF', 'v1.07 title and scenario screens'),
    ('base', 'v1.07', r'.*\.PSN', 'scenarios (the same in every version)'),
    ('base', 'v1.07', r'SOUNDDAT\.PSF', 'v1.07 sounds (undamaged)'),
    ('base', 'v1.07', r'SIMCITY\.EXE', 'messages and EGA palette'),
    ('v102', 'v1.02', DAT, 'v1.02 art (green monster)'),
    ('v102', 'v1.02', r'SOUNDDAT\.V4', 'v1.02 sounds (different monster sound)'),
    ('v110', 'v1.10', r'(%s)_SND\.PSF' % SETS, "each graphics set's own sounds (only in v1.10)"),
    ('v110', 'v1.10', r'(%s)SEGA\.PGF' % SETS, 'graphics sets for EGA 320x200 (only in v1.10)'),
    ('v110', 'v1.10', r'(%s)(CEGA|MCGA)\.PGF' % SETS, "v1.10's version of the graphics set"),
    ('v110', 'v1.10', r'(%s)_MSG\.PTF' % SETS, "v1.10's version of the set's messages"),
    ('v110', 'v1.10', r'MCGA(NTRO|SCEN)\.PPF', 'older 256-colour screens'),
    ('classic', 'Classic', r'MCGADAT\.PGF', '256-colour art'),
    ('classic', 'Classic', r'(CEGA|MCGA|MONO)(NTRO|SCEN)\.PPF|CVGANTRO\.PPF|CEGATE\.PPF', 'redrawn screens'),
    ('classic', 'Classic', r'(CEGA|MCGA|MONO)TBAR\.PGF', 'terrain editor toolbar'),
    ('classic', 'Classic', r'(%s)(CEGA|MCGA|MONO)\.PGF' % SETS, 'graphics set'),
    ('classic', 'Classic', r'.*\.PTF', 'game text'),
    ('classic', 'Classic', r'.*\.VOC', 'Sound Blaster sound'),
    ('classic', 'Classic', r'SCTUNE\.XMI|SIMTIMBR\..*|GM[12]\.BNK', 'music and its instruments'),
    ('classic', 'Classic', r'.*\.CIM', 'full-screen picture'),
]
md5 = lambda p: hashlib.md5(open(p, 'rb').read()).hexdigest()

def main():
    if len(sys.argv) != 3: sys.exit(__doc__)
    src, out = sys.argv[1], sys.argv[2]
    lines, missing = [], 0
    classic = {}
    jobs = []
    for group, ver, pat, why in RULES:
        hits = {}
        for v in sorted(os.listdir(src)):
            if ver.lower() not in v.lower(): continue
            for dp, dirs, files in os.walk(os.path.join(src, v)):
                dirs[:] = sorted(d for d in dirs if d.lower() not in ('extracted_assets', 'floppy'))
                for f in sorted(files):
                    if re.fullmatch(pat, f, re.I): hits.setdefault(f.upper(), os.path.join(dp, f))
        if not hits: print('warning: nothing found for', ver, pat); missing += 1
        for name, p in sorted(hits.items()):
            if group == 'classic': classic[name] = md5(p)
            jobs.append((group, name, p, why))
    for group, name, p, why in sorted(jobs):
        if group == 'v110' and classic.get(name) == md5(p): continue      # same as Classic's
        d = os.path.join(out, group, name)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        if os.path.exists(d):
            if md5(d) != md5(p): sys.exit('stop: %s already exists and is different' % d)
        else: shutil.copyfile(p, d)
        if md5(d) != md5(p): sys.exit('copy failed: ' + d)
        lines.append('%-24s %9d  %s  %-62s %s' % (group + '/' + name, os.path.getsize(d), md5(d), os.path.relpath(p, src), why))
    with open(os.path.join(out, 'SOURCES.txt'), 'w') as f:
        f.write('Where each file came from. Built by tools/make_combined.py.\nColumns: file, bytes, MD5, source, why\n\n' + '\n'.join(lines) + '\n')
    print(len(lines), 'files in', out, '(%d rules found nothing)' % missing)

if __name__ == '__main__': main()
