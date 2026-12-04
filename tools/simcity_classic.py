#!/usr/bin/env python3
"""
Decode the assets of SimCity Classic for DOS (SIMCITY.EXE 2.00, Maxis 1993/94)
from YOUR OWN installed copy.

    python3 simcity_classic.py SIMCITYC_DIR OUTDIR

Also works on an installed v1.10 (adds the SEGA sets, raw MCGA screens and the
per-set xxxx_SND.PSF sound banks). SIMCITYC_DIR is the installed game folder (the one holding SIMCITY.EXE and the
CEGA/, MCGA/, MONO/, DATA/ and SCENARIO/ sub-folders). Needs Pillow.

Writes:
    cega/, mono/        same layout as simcity_assets.py (these files are byte-identical to v1.07)
    mcga/               256-colour 320x200 art: tiles.png (960 8x8), minitiles.png, font8.png,
                        one PNG strip per chunk (colour 0 = transparent), palette.json
    screens/            title, scenario and terrain-editor screens for every mode, toolbars
    sets/<set>/<mode>/  the six add-on graphics sets (Ancient Asia, Medieval, Wild West, ...)
    sounds/voc/*.wav    the 8 Sound Blaster effects, converted from Creative VOC
    messages/*.txt      game text from MESSAGE.PTF and each set's *_MSG.PTF
See docs/simcity-classic.md for the formats.
"""
import json, os, struct, sys, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lzss import unlzss
from PIL import Image
import simcity_assets as sa

# ---------------------------------------------------------------- helpers
def vga6(pal768):
    """768 bytes of 6-bit VGA DAC values -> 256 RGB tuples."""
    return [tuple((pal768[i * 3 + k] << 2) | (pal768[i * 3 + k] >> 4) for k in range(3)) for i in range(256)]

def p8(d, o, w, h, pal, key=None):
    """8 bits per pixel, one byte per pixel. key = transparent index."""
    px = d[o:o + w * h]
    im = Image.new('RGBA', (w, h))
    im.putdata([pal[x] + ((0,) if x == key else (255,)) for x in px])
    return im, w * h

def save_strip(frames, path, bg=(0, 0, 0, 0)):
    if not frames:
        return
    if len({f.size for f in frames}) == 1:
        sa.atlas(frames, cols=len(frames), bg=bg).save(path)
    else:                                       # mixed sizes: lay out left to right
        W = sum(f.width for f in frames); H = max(f.height for f in frames)
        out = Image.new('RGBA', (W, H), bg); x = 0
        for f in frames:
            out.paste(f, (x, 0)); x += f.width
        out.save(path)

def find(root, name):
    """Case-insensitive lookup of root/<sub>/name."""
    for dp, _, fs in os.walk(root):
        if 'floppy' in dp.lower():
            continue
        for f in fs:
            if f.upper() == name.upper():
                return os.path.join(dp, f)
    return None

def read(root, name):
    p = find(root, name)
    return open(p, 'rb').read() if p else None

# ---------------------------------------------------------------- old-style MCGADAT.PGF
MCGA_CHUNKS = ['minitiles', 'icon_small', 'toolbox', 'rci_demand', 'graph_buttons', 'map_buttons',
               'legend_max_min', 'legend_pos_neg', 'kanji_ultra_garrison', 'glyphs_16x16',
               'train', 'helicopter', 'airplane', 'ship', 'monster', 'tornado', 'explosion']

def decode_mcgadat(d, outdir):
    """768-byte 6-bit palette, 960 8x8 tiles at 8 bpp, 128-glyph 8x8 8 bpp font,
    then the usual chunk chain (u8 type 8 or 1, u16 size). Every image is 8 bpp,
    colour 0 = transparent. There are no mask chunks."""
    os.makedirs(outdir, exist_ok=True)
    pal = vga6(d[:768]); o = 768
    tiles = [p8(d, o + i * 64, 8, 8, pal)[0] for i in range(960)]
    sa.atlas(tiles).save(os.path.join(outdir, 'tiles.png')); o += 960 * 64
    font = [p8(d, o + i * 64, 8, 8, pal, key=0)[0] for i in range(128)]
    sa.atlas(font, cols=16).save(os.path.join(outdir, 'font8.png')); o += 128 * 64
    info = {'mode': 'mcga', 'tile_size': [8, 8], 'palette_offset': 0, 'tiles_offset': 768,
            'font_offset': 768 + 61440, 'chunks_offset': o, 'transparent_index': 0, 'items': {}}
    k = 0
    for t, body, off in sa.read_chunks(d, o):
        name = MCGA_CHUNKS[k] if k < len(MCGA_CHUNKS) else 'chunk%02d' % k
        if k == 0:
            mini = [Image.new('RGB', (1, 1), pal[b]) for b in body]
            sa.atlas(mini).save(os.path.join(outdir, 'minitiles.png'))
            info['items'][name] = {'offset': off, 'count': len(body), 'size': [1, 1]}
        else:
            fr = []; p = 0
            while p < len(body):
                w, h = struct.unpack_from('<HH', body, p); p += 4
                im, n = p8(body, p, w, h, pal, key=0); fr.append(im); p += n
            save_strip(fr, os.path.join(outdir, name + '.png'))
            info['items'][name] = {'chunk': k, 'offset': off, 'type': t, 'frames': len(fr),
                                   'frame_sizes': sorted({f.size for f in fr})}
        k += 1
    for m in info['items'].values():
        if 'frame_sizes' in m:
            m['frame_sizes'] = [list(x) for x in m['frame_sizes']]
    json.dump(info, open(os.path.join(outdir, 'assets.json'), 'w'), indent=1)
    json.dump([list(c) for c in pal], open(os.path.join(outdir, 'palette.json'), 'w'))
    return pal

# ---------------------------------------------------------------- new-style images (PPF screens, TBAR)
def ppf_header(d):
    """12 bytes: u16 0, u8 bpp, u8 ?, u32 size incl. header, u16 width, u16 height."""
    z, bpp, extra, size, w, h = struct.unpack_from('<HBBIHH', d, 0)
    if z != 0 or size > len(d) or bpp not in (1, 4, 8):   # TBAR files carry extra bytes after `size`
        return None
    return bpp, w, h

def decode_image(d, pal, path, w=None, h=None, bpp=None, o=12):
    if w is None:
        bpp, w, h = ppf_header(d)
    if bpp == 8:
        im = p8(d, o, w, h, pal)[0]
    elif bpp == 4:
        im = sa.planar4(d, o, w, h, pal)[0]
    else:
        im = sa.bits1(d, o, w, h)[0]
    im.save(path)
    return [w, h, bpp]

# ---------------------------------------------------------------- graphics sets
SET_NAMES = {'ASIA': 'ancient_asia', 'MEDI': 'medieval_times', 'WEST': 'wild_west',
             'FUSA': 'future_usa', 'FEUR': 'future_europe', 'MOON': 'moon_colony'}
SET_CHUNKS = ['tiles'] + sa.CHUNK_NAMES[1:]

def parse_set(raw):
    """Set file = CP437 text banner, 0x1A, name\\0, mode char ('E' EGA, '2' MCGA,
    'V' mono), msg file\\0, sound file\\0, mono file\\0, then LZSS data:
        u16 blocks, u8 bpp, u16 year, palette (3 * 2^bpp bytes, 8-bit RGB; mono sets have 2 entries),
        blocks x { u16 w, u16 h, u16 count, u16 type, u32 size, data }
        type 0 = colour tiles (no frame headers), 256 = 1 bpp tiles,
        1 = colour image(s), 257 = 1 bpp image(s)/masks; images keep u16 w,h per frame
    followed by the mini tiles in the old chunk format and the font(s)."""
    i = raw.index(b'\x1a')
    banner = raw[:i].decode('cp437')
    p = i + 1
    def cstr():
        nonlocal p
        j = raw.index(b'\0', p); s = raw[p:j].decode('latin1'); p = j + 1; return s
    name = cstr(); mode = chr(raw[p]); p += 1
    msg, snd, mono = cstr(), cstr(), cstr()
    d = unlzss(raw[p:])
    nb, bpp, year = struct.unpack_from('<HBH', d, 0); o = 5
    pal = [tuple(d[o + k * 3:o + k * 3 + 3]) for k in range(1 << bpp)]; o += 3 << bpp
    blocks = []
    for _ in range(nb):
        w, h, c, t, s = struct.unpack_from('<HHHHI', d, o)
        blocks.append({'w': w, 'h': h, 'count': c, 'type': t, 'data': d[o + 12:o + 12 + s]}); o += 12 + s
    return {'banner': banner, 'name': name, 'mode': mode, 'msg': msg, 'sound': snd, 'mono': mono,
            'bpp': bpp, 'year': year, 'palette': pal, 'blocks': blocks, 'trailer': d[o:]}

def colour_dec(bpp):
    return {4: lambda d, o, w, h, pal: sa.planar4(d, o, w, h, pal),
            8: lambda d, o, w, h, pal: p8(d, o, w, h, pal, key=0),
            1: lambda d, o, w, h, pal: sa.bits1(d, o, w, h, pal)}[bpp]

def decode_set(s, outdir):
    os.makedirs(outdir, exist_ok=True)
    pal, bpp = s['palette'], s['bpp']
    dec = colour_dec(bpp)
    info = {k: s[k] for k in ('name', 'mode', 'msg', 'sound', 'mono', 'bpp', 'year')}
    info['items'] = {}
    frames = []
    for k, b in enumerate(s['blocks']):
        name = SET_CHUNKS[k] if (bpp != 8 and k < len(SET_CHUNKS)) else (
            MCGA_CHUNKS[k] if k < len(MCGA_CHUNKS) else 'chunk%02d' % k)
        if k == 0:
            name = 'tiles'
        one_bit = b['type'] in (256, 257) and bpp != 8   # MCGA sets store even these at 8 bpp
        fd = (lambda d, o, w, h, pal: sa.bits1(d, o, w, h, pal if len(pal) == 2 else sa.MONO2)) if one_bit else dec
        fr = []; p = 0
        if b['type'] in (0, 256):                     # tiles: no frame headers
            for _ in range(b['count']):
                im, n = fd(b['data'], p, b['w'], b['h'], pal); fr.append(im); p += n
            sa.atlas([f.convert('RGBA') for f in fr]).save(os.path.join(outdir, 'tiles.png'))
        else:
            while p < len(b['data']):
                w, h = struct.unpack_from('<HH', b['data'], p); p += 4
                im, n = fd(b['data'], p, w, h, pal); fr.append((w, h, p, im)); p += n
        frames.append((name, b, fr))
        info['items'][name] = {'block': k, 'type': b['type'], 'count': b['count'], 'size': [b['w'], b['h']]}
    # colour sprite + following mask block -> RGBA
    for i, (name, b, fr) in enumerate(frames):
        if name == 'tiles':
            continue
        nxt = frames[i + 1] if i + 1 < len(frames) else None
        if name.endswith('_mask'):
            continue
        if nxt and nxt[0] == name + '_mask' and len(nxt[2]) == len(fr):
            out = []
            for (w, h, p, im), (mw, mh, mp, _) in zip(fr, nxt[2]):
                a, _ = sa.mask_alpha(nxt[1]['data'], mp, mw, mh)
                im = im.convert('RGBA'); im.putalpha(a); out.append(im)
        else:
            out = [f[3].convert('RGBA') for f in fr]
        save_strip(out, os.path.join(outdir, name + '.png'))
    json.dump(info, open(os.path.join(outdir, 'assets.json'), 'w'), indent=1)
    json.dump([list(c) for c in pal], open(os.path.join(outdir, 'palette.json'), 'w'))

# ---------------------------------------------------------------- sounds
VOC_FILES = ['COPTER', 'EXPLODE', 'MANGO', 'POLICE', 'TOOTIT', 'BULLLOOP', 'PLOP', 'HONK']  # EXE order

def voc_to_wav(d, path):
    """Creative Voice File: 26-byte header (data offset at +20), then blocks
    u8 type, u24 length. Type 1 = sound data: u8 time constant, u8 codec (0 = 8-bit PCM)."""
    o = struct.unpack_from('<H', d, 20)[0]; pcm = bytearray(); rate = None
    while o < len(d) and d[o] != 0:
        t = d[o]; n = d[o + 1] | d[o + 2] << 8 | d[o + 3] << 16
        if t == 1:
            rate = round(1000000 / (256 - d[o + 4]))
            if d[o + 5] != 0:
                raise ValueError('compressed VOC not supported')
            pcm += d[o + 6:o + 4 + n]
        elif t == 2:
            pcm += d[o + 4:o + 4 + n]
        o += 4 + n
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate); w.writeframes(bytes(pcm))
    return rate, len(pcm)

# ---------------------------------------------------------------- messages
def ptf_strings(raw):
    import re
    d = unlzss(raw)
    return [s.decode('cp437') for s in re.findall(rb'[\x20-\x7e\r\n]{2,}', d)]

# ---------------------------------------------------------------- main
def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    root, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    exe = read(root, 'SIMCITY.EXE')
    cega_pal = sa.DEFAULT16
    if exe:   # Classic EXE is not packed: drop the MZ header to get the load image
        img = sa.unexepack(exe) or exe[struct.unpack_from('<H', exe, 8)[0] * 16:]
        res = sa.ega_palette_from_exe(img)
        if res:
            cega_pal = res[0]
        else:   # e.g. v1.10, whose EXE is wrapped in a crack loader: use the table every version shares
            print('note: EGA palette not found in SIMCITY.EXE, using the v1.02/v1.07/2.00 table')
            cega_pal = [sa.ega64(v) for v in bytes.fromhex('00011030040514073809020b242d363f')]
    summary = {}
    # 16-colour and mono sets (same format as v1.07)
    for mode, pal in (('cega', cega_pal), ('mono', sa.MONO2), ('sega', sa.DEFAULT16),
                      ('tdy', sa.DEFAULT16), ('cga', sa.MONO2)):
        dat = read(root, mode.upper() + 'DAT.PGF')
        if dat:
            md = os.path.join(out, mode); os.makedirs(md, exist_ok=True)
            sa.decode_pgf(mode, unlzss(dat), pal, md); summary[mode] = 'ok'
    # 256 colour
    vga = None
    dat = read(root, 'MCGADAT.PGF')
    if dat:
        vga = decode_mcgadat(unlzss(dat), os.path.join(out, 'mcga')); summary['mcga'] = 'ok'
    # screens
    sd = os.path.join(out, 'screens'); os.makedirs(sd, exist_ok=True)
    scr = {}
    pals = {'CEGA': cega_pal, 'CVGA': sa.DEFAULT16, 'MCGA': vga, 'MONO': sa.MONO2,
            'SEGA': sa.DEFAULT16, 'TDY': sa.DEFAULT16, 'CGA': sa.MONO2}
    for pre, pal in pals.items():
        for suf in ('NTRO.PPF', 'SCEN.PPF', 'TBAR.PGF'):
            raw = read(root, pre + suf)
            if not (raw and pal):
                continue
            d = unlzss(raw)
            nm = '%s_%s.png' % (pre.lower(), {'NTRO.PPF': 'intro', 'SCEN.PPF': 'scenario', 'TBAR.PGF': 'toolbar'}[suf])
            if ppf_header(d):                       # Classic 2.00 style, 12-byte header
                scr[nm] = decode_image(d, pal, os.path.join(sd, nm))
            elif pre == 'MCGA':                     # v1.10: raw 320 x N, 8 bpp
                scr[nm] = decode_image(d, pal, os.path.join(sd, nm), 320, len(d) // 320, 8, 0)
            elif pre.lower() in sa.MODES:           # v1.0x style raw screen
                sa.decode_screen(pre.lower(), d, pal, os.path.join(sd, nm)); scr[nm] = 'raw'
    raw = read(root, 'CEGATE.PPF')
    if raw:   # terrain editor title, raw 640x350 planar, no header
        scr['cega_terrain_editor.png'] = decode_image(unlzss(raw), cega_pal, os.path.join(sd, 'cega_terrain_editor.png'),
                                                      640, 350, 4, 0)
    json.dump(scr, open(os.path.join(sd, 'screens.json'), 'w'), indent=1)
    # graphics sets
    sets = {}
    for pre, nm in SET_NAMES.items():
        for mode in ('CEGA', 'MCGA', 'MONO', 'SEGA'):
            raw = read(root, pre + mode + '.PGF')
            if raw:
                s = parse_set(raw)
                decode_set(s, os.path.join(out, 'sets', nm, mode.lower()))
                sets.setdefault(nm, {'title': s['name'], 'year': s['year'], 'modes': []})['modes'].append(mode.lower())
    if sets:
        json.dump(sets, open(os.path.join(out, 'sets', 'sets.json'), 'w'), indent=1)
    # sounds
    vd = os.path.join(out, 'sounds', 'voc'); os.makedirs(vd, exist_ok=True)
    snd = []
    for i, n in enumerate(VOC_FILES):
        raw = read(root, n + '.VOC')
        if raw:
            rate, ln = voc_to_wav(raw, os.path.join(vd, '%d_%s.wav' % (i, n.lower())))
            snd.append({'slot': i, 'file': n + '.VOC', 'rate_hz': rate, 'samples': ln, 'seconds': round(ln / rate, 3)})
    json.dump(snd, open(os.path.join(vd, 'sounds.json'), 'w'), indent=1)
    # 4-bit sound banks: SOUNDDAT.PSF/.V4 and the per-set xxxx_SND.PSF (v1.10)
    banks = {}
    for dp, _, fs in os.walk(root):
        if 'floppy' in dp.lower() or os.path.abspath(dp).startswith(os.path.abspath(out)):
            continue
        for f in fs:
            F = f.upper()
            if F in ('SOUNDDAT.PSF', 'SOUNDDAT.V4') or F.endswith('_SND.PSF'):
                rel = os.path.relpath(os.path.join(dp, f), root).replace(os.sep, '_').replace('.', '_').lower()
                tmp = os.path.join(out, 'sounds', rel)
                raw = open(os.path.join(dp, f), 'rb').read()
                bank = sa.parse_sounddat(raw if F.endswith('.V4') else unlzss(raw))
                if any(len(x) >= 15000 for x in bank) or sum(len(x) + 2 for x in bank) > 30000:
                    banks[rel] = 'damaged: a sound is longer than the EXE allows'   # the Classic copy
                    print('warning: %s looks damaged, skipped' % os.path.join(dp, f))
                    continue
                try:
                    meta = sa.export_sounds({('SOUNDDAT.V4' if F.endswith('.V4') else 'SOUNDDAT.PSF'): open(os.path.join(dp, f), 'rb').read()}, tmp)
                    banks[rel] = [m['bytes'] for m in meta]
                except Exception as ex:     # e.g. the damaged Classic SOUNDDAT.PSF
                    banks[rel] = 'unreadable: %s' % ex
    # messages
    msd = os.path.join(out, 'messages'); os.makedirs(msd, exist_ok=True)
    for dp, _, fs in os.walk(root):
        if 'floppy' in dp.lower():
            continue
        for f in fs:
            if f.upper().endswith('.PTF'):
                txt = ptf_strings(open(os.path.join(dp, f), 'rb').read())
                open(os.path.join(msd, f.lower().replace('.ptf', '.txt')), 'w').write('\n---\n'.join(txt))
    json.dump({'decoded': summary, 'sets': sets, 'sounds': snd, 'sound_banks': banks}, open(os.path.join(out, 'summary.json'), 'w'), indent=1)
    print('done:', ', '.join(summary), '+', len(scr), 'screens,', len(sets), 'sets,', len(snd), 'VOC sounds,', len(banks), '4-bit banks')

if __name__ == '__main__':
    main()
