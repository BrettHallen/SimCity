"""List and extract every file from a FAT12 floppy image (e.g. DISK1.IMA).
Usage: python3 fat12_extract.py DISK1.IMA outdir/   (the image is only read)
Also importable: read_fat12(image_bytes) -> {NAME.EXT: bytes}"""
import os, struct, sys

def _walk(img, verbose=False):
    bps, spc, res, nf, rootn, tot, md, spf = struct.unpack_from('<HBHBHHBH', img, 11)
    fat = img[res * bps:(res + spf) * bps]
    rootoff = (res + nf * spf) * bps; dataoff = rootoff + rootn * 32
    def nxt(c):
        o = c * 3 // 2; v = fat[o] | fat[o + 1] << 8
        return v >> 4 if c & 1 else v & 0xFFF
    def rd(c, size=None):
        parts = []
        while 2 <= c < 0xFF0:
            parts.append(img[dataoff + (c - 2) * spc * bps:dataoff + (c - 1) * spc * bps]); c = nxt(c)
        d = b''.join(parts)
        return d[:size] if size is not None else d
    def walk(buf, path):
        for i in range(0, len(buf), 32):
            e = buf[i:i + 32]
            if e[0] == 0: break
            if e[0] == 0xE5 or e[11] == 0x0F: continue
            n = e[:8].decode('cp437').rstrip(); x = e[8:11].decode('cp437').rstrip()
            name = n + ('.' + x if x else ''); a = e[11]
            t, d, c, s = struct.unpack_from('<HHHI', e, 22)
            if a & 8 or name in ('.', '..'): continue
            p = os.path.join(path, name) if path else name
            if a & 0x10:
                yield from walk(rd(c), p)
            else:
                ds = '%04d-%02d-%02d %02d:%02d' % ((d >> 9) + 1980, (d >> 5) & 15, d & 31, t >> 11, (t >> 5) & 63)
                yield p, rd(c, s), ds
    yield from walk(img[rootoff:dataoff], '')

def read_fat12(img):
    return {p.upper(): data for p, data, _ in _walk(img)}

if __name__ == '__main__':
    img = open(sys.argv[1], 'rb').read(); out = sys.argv[2]
    for p, data, ds in _walk(img):
        dst = os.path.join(out, p); os.makedirs(os.path.dirname(dst) or out, exist_ok=True)
        open(dst, 'wb').write(data)
        print('%-24s %8d %s' % (p, len(data), ds))
