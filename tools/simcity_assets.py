#!/usr/bin/env python3
"""
Decode the graphics of SimCity for DOS (Maxis, 1989) from YOUR OWN copy of the game.

    python3 simcity_assets.py SOURCE OUTDIR

SOURCE is either a 720K disk image (DISK1.IMA) or a directory containing the
game files (CEGADAT.PGF, SIMCITY.EXE, ...). Nothing is written next to SOURCE.
Needs Pillow (pip install pillow).

Writes, per video mode present (cega, sega, tdy, mono, cga):
    <mode>/tiles.png            960 map tiles, 32 per row, tile N at (N%32, N//32)
    <mode>/minitiles.png        960 map-window mini tiles (same arrangement)
    <mode>/font8.png, font14.png  (modes that ship their own font)
    <mode>/<chunk-name>.png     every UI image / sprite sheet (frames left to right, RGBA)
    <mode>/screen_intro.png, screen_scenario.png
    <mode>/assets.json          sizes, frame counts and offsets for every item
and palettes.json with the 16-colour palette each mode uses, plus
    sounds/sound_N.wav            the 8 digital sound effects (4-bit source, 8-bit WAV)
    sounds/pc_speaker/sound_N.wav the same sounds reduced to 1 bit, as the PC speaker plays them

Format notes (see docs/disk-analysis.md and docs/graphics-format.md):
  * all data files are LZSS compressed (lzss.py)
  * xxxDAT.PGF = 960 map tiles, [font(s)], then 24 chunks:
        chunk = u8 type (4 = colour image, 1 = mask/mono image), u16le size, payload
        payload (chunks 1..23) = frames, each u16le width, u16le height, pixel rows
  * EGA planar data is stored per row as plane 3, plane 2, plane 1, plane 0
  * masks: 1 bit = transparent (AND mask), 0 = sprite pixel
"""
import json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lzss import unlzss
from PIL import Image

# ---------------------------------------------------------------- palettes
def ega64(v):
    """EGA 6-bit palette register value (rgbRGB) -> RGB."""
    return (((v >> 2) & 1) * 0xAA + ((v >> 5) & 1) * 0x55,
            ((v >> 1) & 1) * 0xAA + ((v >> 4) & 1) * 0x55,
            (v & 1) * 0xAA + ((v >> 3) & 1) * 0x55)

# Default EGA/CGA/Tandy 16-colour palette (what you get without reprogramming).
DEFAULT16 = [ega64(v) for v in (0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07,
                                 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F)]
MONO2 = [(0, 0, 0), (255, 255, 255)]

def unexepack(exe):
    """Microsoft EXEPACK -> raw load image (no relocations), or None if not packed."""
    (_, last, pages, _, hdr, _, _, _, _, _, _, cs, _, _) = struct.unpack_from('<14H', exe)
    img = exe[hdr * 16:(pages - 1) * 512 + (last or 512)]
    eo = cs * 16
    if img[eo + 16:eo + 18] != b'RB':
        return None
    dlen = struct.unpack_from('<H', img, eo + 12)[0]
    src = bytearray(img[:eo]); out = bytearray(dlen * 16); out[:len(src)] = src
    s, dst = len(src), dlen * 16
    while src[s - 1] == 0xFF:
        s -= 1
    while True:
        op = src[s - 1]; cnt = src[s - 3] | src[s - 2] << 8; s -= 3
        if op & 0xFE == 0xB0:
            out[dst - cnt:dst] = bytes([src[s - 1]]) * cnt; s -= 1
        else:
            out[dst - cnt:dst] = src[s - cnt:s]; s -= cnt
        dst -= cnt
        if op & 1:
            return bytes(out)

def ega_palette_from_exe(exe_image):
    """Find the EGA 640x350 palette SIMCITY.EXE loads with INT 10h AX=1002h.

    Code is:  les dx,[ptr] ; mov ax,1002h ; int 10h   and [ptr] is a far
    pointer (DGROUP-relative) to 16 palette registers + overscan."""
    i = exe_image.find(b'\xB8\x02\x10\xCD\x10')
    if i < 4 or exe_image[i - 4:i - 2] != b'\xC4\x16':
        return None
    ptr = struct.unpack_from('<H', exe_image, i - 2)[0]
    # DGROUP segment: MSC startup does "mov di, DGROUP" right after the DOS version check
    # (v1.0x: "jae $+2; int 20h; mov di,DGROUP", Classic 2.00: "jae $+5; xor ax,ax; push es; push ax; retf; mov di,DGROUP")
    import re
    m = re.search(rb'\xB4\x30\xCD\x21\x3C\x02\x73[\x02-\x08].{2,8}?\xBF', exe_image, re.S)
    if not m:
        return None
    dgroup = struct.unpack_from('<H', exe_image, m.end())[0] * 16
    off, seg = struct.unpack_from('<HH', exe_image, dgroup + ptr)
    regs = exe_image[seg * 16 + off: seg * 16 + off + 17]
    return [ega64(v) for v in regs[:16]], regs

# ---------------------------------------------------------------- pixel decoders
def planar4(d, o, w, h, pal):
    """EGA planar: per row, plane 3,2,1,0 each ceil(w/8) bytes."""
    bp = (w + 7) // 8
    im = Image.new('RGB', (w, h)); px = im.load()
    for y in range(h):
        r = o + y * 4 * bp
        for x in range(w):
            sh = 7 - (x & 7); xb = x >> 3
            v = (((d[r + xb] >> sh) & 1) << 3 | ((d[r + bp + xb] >> sh) & 1) << 2 |
                 ((d[r + 2 * bp + xb] >> sh) & 1) << 1 | ((d[r + 3 * bp + xb] >> sh) & 1))
            px[x, y] = pal[v]
    return im, 4 * bp * h

def packed4(d, o, w, h, pal):
    """Tandy: 4 bits per pixel, high nibble = left pixel."""
    bp = (w + 1) // 2
    im = Image.new('RGB', (w, h)); px = im.load()
    for y in range(h):
        for x in range(w):
            b = d[o + y * bp + (x >> 1)]
            px[x, y] = pal[(b >> 4) if not x & 1 else b & 15]
    return im, bp * h

def bits1(d, o, w, h, pal=MONO2):
    bp = (w + 7) // 8
    im = Image.new('RGB', (w, h)); px = im.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = pal[(d[o + y * bp + (x >> 3)] >> (7 - (x & 7))) & 1]
    return im, bp * h

def mask_alpha(d, o, w, h, packed=False):
    """AND mask -> alpha channel (mask bit/nibble set = transparent)."""
    if packed:
        bp = (w + 1) // 2
        a = Image.new('L', (w, h)); px = a.load()
        for y in range(h):
            for x in range(w):
                b = d[o + y * bp + (x >> 1)]
                px[x, y] = 0 if ((b >> 4) if not x & 1 else b & 15) else 255
        return a, bp * h
    bp = (w + 7) // 8
    a = Image.new('L', (w, h)); px = a.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = 0 if (d[o + y * bp + (x >> 3)] >> (7 - (x & 7))) & 1 else 255
    return a, bp * h

# ---------------------------------------------------------------- per-mode layout
# tile decoder, tile w, h, bytes; font block(s) after tiles; mini-tile w,h
MODES = {
    'cega': dict(tile=(planar4, 16, 16, 128), fonts=[], mini=(3, 3), colour=planar4, mask_packed=False,
                 screen=('planar4', 640, 350)),
    'sega': dict(tile=(planar4, 8, 8, 32), fonts=[], mini=(1, 1), colour=planar4, mask_packed=False,
                 screen=('planar4', 320, 200)),
    'tdy':  dict(tile=(packed4, 8, 8, 32), fonts=[('font8', 'packed4', 8, 8, 128)], mini=(1, 1),
                 colour=packed4, mask_packed=True, screen=('packed4', 320, 200)),
    'mono': dict(tile=(bits1, 16, 16, 32), fonts=[('font8', 'bits1', 8, 8, 128), ('font14', 'bits1', 8, 14, 128)],
                 mini=(3, 3), colour=bits1, mask_packed=False, screen=('bits1', 640, None)),
    'cga':  dict(tile=(bits1, 16, 7, 14), fonts=[], mini=(2, 2), colour=bits1, mask_packed=False,
                 screen=('bits1', 640, None)),
}

# Names for the 23 chunks after the mini tiles (same order in every mode).
# Identified by eye from the EGA set; frame counts differ slightly per mode.
CHUNK_NAMES = [
    None,                      # 0: mini tiles for the map window (handled separately)
    'icon_small',              # 1: small single icon
    'toolbox',                 # 2: edit-window tool palette (bulldozer ... airport)
    'rci_demand',              # 3: R/C/I demand indicator
    'graph_buttons',           # 4: graph window buttons (incl. 10YR / 120YR)
    'map_buttons',             # 5: map window overlay buttons
    'legend_max_min',          # 6: map legend, Max/Min
    'legend_pos_neg',          # 7: map legend, Pos/Neg
    'kanji_ultra_garrison',    # 8: Japanese text used by the monster disaster message
    'glyphs_16x16',            # 9: 12 one-bit 16x16 glyphs (cursors / window furniture)
    'train', 'train_mask', 'helicopter', 'helicopter_mask',
    'airplane', 'airplane_mask', 'ship', 'ship_mask', 'monster', 'monster_mask',
    'tornado', 'tornado_mask', 'explosion', 'explosion_mask',
]

def atlas(images, cols=32, bg=(0, 0, 0, 0)):
    w, h = images[0].size
    rows = (len(images) + cols - 1) // cols
    out = Image.new('RGBA', (cols * w, rows * h), bg)
    for i, im in enumerate(images):
        out.paste(im, ((i % cols) * w, (i // cols) * h))
    return out

def decode_minitiles(mode, data, pal):
    n = 960; out = []
    if mode == 'cega':            # 3 rows x planes 3..0, top 3 bits
        for t in range(n):
            im, _ = planar4(data, t * 12, 3, 3, pal); out.append(im)
    elif mode == 'sega':          # one solid colour per tile, planes 3..0 as 0x00/0xFF
        for t in range(n):
            b = data[t * 4:t * 4 + 4]
            v = (b[0] & 1) << 3 | (b[1] & 1) << 2 | (b[2] & 1) << 1 | (b[3] & 1)
            out.append(Image.new('RGB', (1, 1), pal[v]))
    elif mode == 'tdy':           # one colour per tile (nibble repeated)
        for t in range(n):
            out.append(Image.new('RGB', (1, 1), pal[data[t] & 15]))
    elif mode == 'mono':          # 3 rows x 3 bits
        for t in range(n):
            im, _ = bits1(data, t * 3, 3, 3); out.append(im)
    elif mode == 'cga':           # 2x2 bits in the high nibble
        for t in range(n):
            b = data[t]; im = Image.new('RGB', (2, 2)); px = im.load()
            for k in range(4):
                px[k % 2, k // 2] = MONO2[(b >> (7 - k)) & 1]
            out.append(im)
    return out

def read_chunks(d, o):
    chunks = []
    while o < len(d):
        t = d[o]; sz = d[o + 1] | d[o + 2] << 8
        chunks.append((t, d[o + 3:o + 3 + sz], o)); o += 3 + sz
    if o != len(d):
        raise ValueError('chunk chain does not end at end of file')
    return chunks

def decode_pgf(mode, d, pal, outdir):
    cfg = MODES[mode]
    fn, tw, th, tb = cfg['tile']
    info = {'mode': mode, 'tile_size': [tw, th], 'items': {}}
    tiles = [fn(d, i * tb, tw, th, pal)[0] for i in range(960)]
    atlas(tiles).save(os.path.join(outdir, 'tiles.png'))
    o = 960 * tb
    for name, kind, fw, fh, count in cfg['fonts']:
        dec = packed4 if kind == 'packed4' else bits1
        size = dec(d, 0, fw, fh, DEFAULT16 if kind == 'packed4' else MONO2)[1]
        glyphs = [dec(d, o + i * size, fw, fh, DEFAULT16 if kind == 'packed4' else MONO2)[0] for i in range(count)]
        atlas(glyphs, cols=16).save(os.path.join(outdir, name + '.png'))
        info['items'][name] = {'offset': o, 'glyph_size': [fw, fh], 'count': count, 'first_char': 0}
        o += count * size
    chunks = read_chunks(d, o)
    info['chunks_offset'] = o
    # mini tiles
    t0, body0, off0 = chunks[0]
    mw, mh = cfg['mini']
    mini = decode_minitiles(mode, body0, pal)
    atlas(mini).save(os.path.join(outdir, 'minitiles.png'))
    info['items']['minitiles'] = {'offset': off0, 'size': [mw, mh], 'count': 960}
    # parse frames of every other chunk
    parsed = []
    for idx, (t, body, off) in enumerate(chunks[1:], start=1):
        fr = []; p = 0
        while p < len(body):
            w, h = struct.unpack_from('<HH', body, p); p += 4
            if t == 4:
                im, n = cfg['colour'](body, p, w, h, pal if cfg['colour'] is not bits1 else MONO2)
            elif mode == 'tdy':
                im, n = packed4(body, p, w, h, DEFAULT16)
            else:
                im, n = bits1(body, p, w, h)
            fr.append((w, h, p, im)); p += n
        parsed.append((idx, t, body, off, fr))
    used = set()
    for k, (idx, t, body, off, fr) in enumerate(parsed):
        name = CHUNK_NAMES[idx] if idx < len(CHUNK_NAMES) else 'chunk%02d' % idx
        meta = {'chunk': idx, 'offset': off, 'type': t, 'frames': len(fr),
                'frame_sizes': sorted({(w, h) for w, h, _, _ in fr})}
        nxt = parsed[k + 1] if k + 1 < len(parsed) else None
        is_mask_name = name.endswith('_mask')
        # colour sprite followed by its AND mask -> RGBA sheet
        if (not is_mask_name and nxt and CHUNK_NAMES[nxt[0]] and CHUNK_NAMES[nxt[0]] == name + '_mask'
                and len(nxt[4]) == len(fr)):
            rgba = []
            for (w, h, p, im), (mw_, mh_, mp, _) in zip(fr, nxt[4]):
                a, _ = mask_alpha(nxt[2], mp, mw_, mh_, packed=cfg['mask_packed'])
                im = im.convert('RGBA'); im.putalpha(a); rgba.append(im)
            sheet = atlas(rgba, cols=len(rgba))
            sheet.save(os.path.join(outdir, name + '.png'))
            meta['has_mask'] = True
        if not (is_mask_name and name in used):
            # also save raw (unmasked) frames for completeness
            sheet = atlas([f[3].convert('RGBA') for f in fr], cols=len(fr), bg=(255, 0, 255, 255)) \
                if len({(w, h) for w, h, _, _ in fr}) == 1 else None
            if sheet is not None:
                sheet.save(os.path.join(outdir, name + ('' if meta.get('has_mask') is None else '_raw') + '.png'))
        used.add(name)
        meta['frame_sizes'] = [list(s) for s in meta['frame_sizes']]
        info['items'][name] = meta
    with open(os.path.join(outdir, 'assets.json'), 'w') as f:
        json.dump(info, f, indent=1)

def decode_screen(mode, d, pal, path):
    kind, w, h = MODES[mode]['screen']
    if kind == 'planar4':
        im, _ = planar4(d, 0, w, h, pal)
    elif kind == 'packed4':
        im, _ = packed4(d, 0, w, h, pal)
    else:
        im, _ = bits1(d, 0, w, len(d) * 8 // w)
    im.save(path)

# ---------------------------------------------------------------- sound
SOUND_RATE = 5563   # Hz; see docs/sound-format.md (PC speaker loop ~5524 Hz, Mac 22254/4)
# Names from where SIMCITY.EXE triggers each sound, confirmed by ear.
SOUND_NAMES = ['traffic_horns', 'explosion', 'monster', 'police_siren', 'ship_horn', 'click', 'double_click', 'error_buzz']

def parse_sounddat(d):
    """SOUNDDAT.V4 (raw) / SOUNDDAT.PSF (LZSS, decompress first):
    u16le total, then up to 8 x (u16le length, length bytes of 4-bit PCM,
    two samples per byte, HIGH nibble first, 8 = silence)."""
    total = struct.unpack_from('<H', d, 0)[0]
    o, out = 2, []
    while o + 2 <= min(len(d), total + 2) and len(out) < 8:
        n = struct.unpack_from('<H', d, o)[0]
        out.append(d[o + 2:o + 2 + n]); o += 2 + n
    return out

def nibbles(b):
    for x in b:
        yield x >> 4
        yield x & 15

def write_wav(path, samples8, rate=SOUND_RATE):
    import wave
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate)
        w.writeframes(bytes(samples8))

def export_sounds(files, out):
    raw = files.get('SOUNDDAT.PSF')
    data = unlzss(raw) if raw else files.get('SOUNDDAT.V4')
    if not data:
        return None
    sd = os.path.join(out, 'sounds'); sp = os.path.join(sd, 'pc_speaker')
    os.makedirs(sp, exist_ok=True)
    meta = []
    for i, b in enumerate(parse_sounddat(data)):
        nib = list(nibbles(b))
        tag = SOUND_NAMES[i] if i < len(SOUND_NAMES) else ''
        name = 'sound_%d%s.wav' % (i, '_' + tag if tag else '')
        write_wav(os.path.join(sd, name), [n * 17 for n in nib])            # 0..15 -> 0..255
        write_wav(os.path.join(sp, name), [255 if n >= 8 else 0 for n in nib])  # what SIMCITY.EXE sends the speaker
        meta.append({'index': i, 'file': name, 'bytes': len(b), 'samples': len(nib),
                     'seconds': round(len(nib) / SOUND_RATE, 3)})
    with open(os.path.join(sd, 'sounds.json'), 'w') as f:
        json.dump({'rate_hz': SOUND_RATE, 'format': '4-bit unsigned PCM, high nibble first', 'sounds': meta}, f, indent=1)
    return meta

# ---------------------------------------------------------------- input
def load_source(src):
    files = {}
    if os.path.isdir(src):
        for n in os.listdir(src):
            p = os.path.join(src, n)
            if os.path.isfile(p):
                files[n.upper()] = open(p, 'rb').read()
        return files
    from fat12_extract import read_fat12
    return read_fat12(open(src, 'rb').read())

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    files = load_source(sys.argv[1]); out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    palettes = {'sega': DEFAULT16, 'tdy': DEFAULT16, 'mono': MONO2, 'cga': MONO2}
    pal_note = {}
    if 'SIMCITY.EXE' in files:
        img = unexepack(files['SIMCITY.EXE'])
        res = ega_palette_from_exe(img) if img else None
        if res:
            palettes['cega'], regs = res
            pal_note['cega_registers'] = regs.hex()
    if 'cega' not in palettes:
        print('warning: no SIMCITY.EXE palette found, using default EGA palette for cega')
        palettes['cega'] = DEFAULT16
    with open(os.path.join(out, 'palettes.json'), 'w') as f:
        json.dump({'palettes': {k: [list(c) for c in v] for k, v in palettes.items()},
                   'notes': pal_note}, f, indent=1)
    for mode in MODES:
        dat = files.get(mode.upper() + 'DAT.PGF')
        if not dat:
            continue
        md = os.path.join(out, mode); os.makedirs(md, exist_ok=True)
        decode_pgf(mode, unlzss(dat), palettes[mode], md)
        for kind, fname in (('intro', 'NTRO.PPF'), ('scenario', 'SCEN.PPF')):
            raw = files.get(mode.upper() + fname)
            if raw:
                decode_screen(mode, unlzss(raw), palettes[mode], os.path.join(md, 'screen_%s.png' % kind))
        print('decoded', mode)
    if export_sounds(files, out):
        print('decoded sounds')

if __name__ == '__main__':
    main()
