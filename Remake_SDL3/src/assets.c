#include "assets.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

static unsigned rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

uint8_t *read_whole_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    if (n < 0 || n > 64 * 1024 * 1024) { fclose(f); return NULL; }
    rewind(f);
    uint8_t *d = malloc((size_t)n + 1);
    if (d && fread(d, 1, (size_t)n, f) != (size_t)n) { free(d); d = NULL; }
    fclose(f);
    if (d) *size = (size_t)n;
    return d;
}

static void add_file(GameFiles *fs, const char *group, const char *name, uint8_t *data, size_t size) {
    if (strlen(name) > 15 || strlen(group) > 15) { free(data); return; }
    if (fs->count == fs->cap) {
        int cap = fs->cap ? fs->cap * 2 : 64;
        GameFile *t = realloc(fs->file, sizeof *t * (size_t)cap);
        if (!t) { free(data); return; }
        fs->file = t; fs->cap = cap;
    }
    GameFile *g = &fs->file[fs->count++];
    memset(g, 0, sizeof *g);
    for (size_t i = 0; name[i]; i++) g->name[i] = (char)toupper((unsigned char)name[i]);
    for (size_t i = 0; group[i]; i++) g->group[i] = (char)toupper((unsigned char)group[i]);
    g->data = data; g->size = size;
}

/* ---- FAT12 (root directory only: both SimCity disks are flat) ---- */
static bool fat12_read(GameFiles *fs, const uint8_t *img, size_t n) {
    if (n < 512) return false;
    unsigned bps = rd16(img + 11), spc = img[13], res = rd16(img + 14), nf = img[16];
    unsigned rootn = rd16(img + 17), spf = rd16(img + 22);
    if (bps != 512 || !spc || !nf || !rootn || !spf) return false;
    size_t fat = (size_t)res * bps, root = (size_t)(res + nf * spf) * bps, data = root + rootn * 32u;
    size_t fatlen = (size_t)spf * bps, clus = (size_t)spc * bps;
    if (data > n || fat + fatlen > n) return false;
    for (unsigned i = 0; i < rootn; i++) {
        const uint8_t *e = img + root + i * 32u;
        if (!e[0]) break;
        if (e[0] == 0xE5 || (e[11] & 0x18)) continue;
        char name[16]; int k = 0;
        for (int j = 0; j < 8 && e[j] != ' '; j++) name[k++] = (char)e[j];
        if (e[8] != ' ') { name[k++] = '.'; for (int j = 8; j < 11 && e[j] != ' '; j++) name[k++] = (char)e[j]; }
        name[k] = 0;
        size_t size = rd16(e + 28) | (size_t)rd16(e + 30) << 16, got = 0;
        unsigned c = rd16(e + 26);
        if (size > n) continue;
        uint8_t *d = malloc(size + 1);
        if (!d) return false;
        while (got < size && c >= 2 && c < 0xFF0) {
            size_t o = data + (size_t)(c - 2) * clus, m = size - got < clus ? size - got : clus;
            if (o + m > n) break;
            memcpy(d + got, img + o, m);
            got += m;
            size_t fo = c * 3u / 2u;
            if (fo + 1 >= fatlen) break;
            unsigned v = rd16(img + fat + fo);
            c = c & 1 ? v >> 4 : v & 0xFFF;
        }
        if (got == size) add_file(fs, "", name, d, size); else free(d);
    }
    return fs->count > 0;
}

static bool has_ext(const char *n, const char *ext) {
    size_t a = strlen(n), b = strlen(ext);
    if (a < b) return false;
    for (size_t i = 0; i < b; i++) if (toupper((unsigned char)n[a - b + i]) != toupper((unsigned char)ext[i])) return false;
    return true;
}
static bool wanted(const char *n) {
    static const char *const ext[] = {".PGF", ".PPF", ".PSN", ".PSF", ".V4", ".VOC", ".PTF", ".XMI", ".AD", ".CIM", ".IMA", ".IMG"};
    for (size_t i = 0; i < sizeof ext / sizeof *ext; i++) if (has_ext(n, ext[i])) return true;
    return has_ext(n, "SIMCITY.EXE");
}
typedef struct { char **name; int count; } Names;
static void names_add(Names *l, const char *n) {
    char **t = realloc(l->name, sizeof *t * (size_t)(l->count + 1));
    char *c = t ? malloc(strlen(n) + 1) : NULL;
    if (t) l->name = t;
    if (c) { strcpy(c, n); l->name[l->count++] = c; }
}
static int names_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* Reads the files of a folder first, then its sub-folders in alphabetical order, so the result never depends on the disk. */
static bool dir_read(GameFiles *fs, const char *path, const char *group, int depth) {
    Names files = {0}, dirs = {0};
#ifdef _WIN32
    char pat[1200]; WIN32_FIND_DATAA fd;
    snprintf(pat, sizeof pat, "%s\\*", path);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (fd.cFileName[0] == '.') continue;
        names_add(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? &dirs : &files, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(path);
    if (!d) return false;
    for (struct dirent *e; (e = readdir(d));) {
        char p[1200]; struct stat st;
        if (e->d_name[0] == '.' || snprintf(p, sizeof p, "%s/%s", path, e->d_name) >= (int)sizeof p || stat(p, &st)) continue;
        names_add(S_ISDIR(st.st_mode) ? &dirs : &files, e->d_name);
    }
    closedir(d);
#endif
    if (files.count) qsort(files.name, (size_t)files.count, sizeof *files.name, names_cmp);
    if (dirs.count) qsort(dirs.name, (size_t)dirs.count, sizeof *dirs.name, names_cmp);
    for (int i = 0; i < files.count; i++) {
        char p[1200]; size_t n;
        if (wanted(files.name[i]) && snprintf(p, sizeof p, "%s/%s", path, files.name[i]) < (int)sizeof p) {
            uint8_t *b = read_whole_file(p, &n);
            if (b) add_file(fs, group, files.name[i], b, n);
        }
        free(files.name[i]);
    }
    for (int i = 0; i < dirs.count; i++) {
        char p[1200];
        bool skip = !strcmp(dirs.name[i], "Extracted_Assets") || !strcmp(dirs.name[i], "floppy");
        if (!skip && depth < 3 && snprintf(p, sizeof p, "%s/%s", path, dirs.name[i]) < (int)sizeof p) dir_read(fs, p, dirs.name[i], depth + 1);
        free(dirs.name[i]);
    }
    free(files.name); free(dirs.name);
    return true;
}

const GameFile *files_find_in(const GameFiles *fs, const char *group, const char *name) {
    for (int i = 0; i < fs->count; i++)
        if (!strcmp(fs->file[i].name, name) && (!group || !strcmp(fs->file[i].group, group))) return &fs->file[i];
    return NULL;
}
const GameFile *files_find(const GameFiles *fs, const char *name) { return files_find_in(fs, NULL, name); }
void files_close(GameFiles *fs) {
    for (int i = 0; i < fs->count; i++) free(fs->file[i].data);
    free(fs->file);
    memset(fs, 0, sizeof *fs);
}
static bool has_art(const GameFiles *fs) { return files_find(fs, "CEGADAT.PGF") && files_find(fs, "MONODAT.PGF"); }
bool files_open(GameFiles *fs, const char *path, char *err, size_t errlen) {
    memset(fs, 0, sizeof *fs);
    if (dir_read(fs, path, "", 0)) {
        if (has_art(fs)) return true;
        for (int i = 0; i < fs->count; i++) {
            if (!has_ext(fs->file[i].name, ".IMA") && !has_ext(fs->file[i].name, ".IMG")) continue;
            GameFiles t; memset(&t, 0, sizeof t);
            if (fat12_read(&t, fs->file[i].data, fs->file[i].size) && has_art(&t)) { files_close(fs); *fs = t; return true; }
            files_close(&t);
        }
        files_close(fs);
        snprintf(err, errlen, "No SimCity graphics (CEGADAT.PGF, MONODAT.PGF) or usable disk image in: %s", path);
        return false;
    }
    size_t n; uint8_t *img = read_whole_file(path, &n);
    if (!img) { snprintf(err, errlen, "Cannot open: %s", path); return false; }
    bool ok = fat12_read(fs, img, n) && has_art(fs);
    free(img);
    if (!ok) { files_close(fs); snprintf(err, errlen, "Not a SimCity disk image: %s", path); }
    return ok;
}

/* ---- LZSS ---- */
uint8_t *lzss_decode(const uint8_t *s, size_t n, size_t *out_n) {
    uint8_t ring[4096] = {0};
    unsigned r = 4096 - 18, flags = 0;
    size_t cap = n * 4 + 1024, o = 0, i = 0;
    uint8_t *out = malloc(cap);
    if (!out) return NULL;
    while (i < n) {
        flags >>= 1;
        if (!(flags & 0x100)) { flags = s[i++] | 0xFF00; if (i >= n) break; }
        if (o + 18 > cap) {
            uint8_t *t = realloc(out, cap *= 2);
            if (!t) { free(out); return NULL; }
            out = t;
        }
        if (flags & 1) {
            out[o++] = ring[r] = s[i++]; r = (r + 1) & 4095;
        } else {
            if (i + 1 >= n) break;
            unsigned p = s[i] | (unsigned)(s[i + 1] & 0xF0) << 4, l = (s[i + 1] & 15u) + 3;
            i += 2;
            for (unsigned k = 0; k < l; k++) { out[o++] = ring[r] = ring[(p + k) & 4095]; r = (r + 1) & 4095; }
        }
    }
    *out_n = o;
    return out;
}

/* ---- Microsoft EXEPACK ---- */
uint8_t *unexepack(const uint8_t *e, size_t n, size_t *out_n) {
    if (n < 28 || e[0] != 'M' || e[1] != 'Z') return NULL;
    size_t last = rd16(e + 2), pages = rd16(e + 4), hdr = rd16(e + 8) * 16u, eo = rd16(e + 22) * 16u;
    if (!pages) return NULL;
    size_t end = (pages - 1) * 512 + (last ? last : 512);
    if (end > n || hdr >= end) return NULL;
    const uint8_t *img = e + hdr; size_t len = end - hdr;
    if (eo + 18 > len || img[eo + 16] != 'R' || img[eo + 17] != 'B') return NULL;
    size_t dl = rd16(img + eo + 12) * 16u, s = eo, d = dl;
    if (dl < eo) return NULL;
    uint8_t *out = calloc(1, dl + 1);
    if (!out) return NULL;
    memcpy(out, img, eo);
    while (s && img[s - 1] == 0xFF) s--;
    for (;;) {
        if (s < 3) goto bad;
        uint8_t op = img[s - 1]; size_t c = rd16(img + s - 3); s -= 3;
        if (c > d) goto bad;
        if ((op & 0xFE) == 0xB0) { if (!s) goto bad; s--; d -= c; memset(out + d, img[s], c); }
        else if ((op & 0xFE) == 0xB2) { if (c > s) goto bad; s -= c; d -= c; memcpy(out + d, img + s, c); }
        else goto bad;
        if (op & 1) break;
    }
    *out_n = dl;
    return out;
bad:
    free(out);
    return NULL;
}

static const uint8_t *find_bytes(const uint8_t *h, size_t n, const void *needle, size_t m) {
    for (size_t i = 0; i + m <= n; i++) if (!memcmp(h + i, needle, m)) return h + i;
    return NULL;
}

/* ---- graphics ---- */
static uint32_t ega64(unsigned v) {
    unsigned r = ((v >> 2) & 1) * 0xAA + ((v >> 5) & 1) * 0x55;
    unsigned g = ((v >> 1) & 1) * 0xAA + ((v >> 4) & 1) * 0x55;
    unsigned b = (v & 1) * 0xAA + ((v >> 3) & 1) * 0x55;
    return 0xFF000000u | r << 16 | g << 8 | b;
}
static const uint8_t ega_default[16] = {0,1,2,3,4,5,0x14,7,0x38,0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x3F};
/* The 640x350 mode reprograms the EGA palette from a table in the EXE. */
static void load_palette(uint32_t *pal, const uint8_t *exe, size_t n) {
    static const uint8_t regs[16] = {0,1,0x10,0x30,4,5,0x14,7,0x38,9,2,0x0B,0x24,0x2D,0x36,0x3F};   /* when the EXE cannot be searched */
    for (int i = 0; i < 16; i++) pal[i] = ega64(regs[i]);
    if (!exe) return;
    static const uint8_t code[] = {0xB8,0x02,0x10,0xCD,0x10};
    static const uint8_t start[] = {0xB4,0x30,0xCD,0x21,0x3C,0x02,0x73,0x02,0xCD,0x20,0xBF};
    const uint8_t *c = find_bytes(exe, n, code, sizeof code), *s = find_bytes(exe, n, start, sizeof start);
    if (!c || c - exe < 4 || !s || (size_t)(s - exe) + 13 > n || c[-4] != 0xC4 || c[-3] != 0x16) return;
    size_t ptr = rd16(s + 11) * 16u + rd16(c - 2);
    if (ptr + 4 > n) return;
    size_t t = rd16(exe + ptr + 2) * 16u + rd16(exe + ptr);
    if (t + 16 > n) return;
    for (int i = 0; i < 16; i++) pal[i] = ega64(exe[t + (size_t)i]);
}

static bool image_new(Image *im, int w, int h) {
    im->w = w; im->h = h;
    im->px = calloc((size_t)w * (size_t)h, 4);
    return im->px != NULL;
}
enum { PLANAR, PACKED, BITS, BYTES };
enum { F_CEGA, F_SEGA, F_TDY, F_CGA, F_MONO, F_MCGA };
typedef struct { const char *prefix; int kind, tw, th, tbytes, skip, fontbytes, mw, mh, mbytes, sx, sy, sw, sh; } Layout;
static const Layout layout[] = {
    {"CEGA", PLANAR, 16, 16, 128, 0, 0,         3, 3, 12, 1, 1, 640, 350},
    {"SEGA", PLANAR,  8,  8,  32, 0, 0,         1, 1,  4, 2, 2, 320, 200},
    {"TDY",  PACKED,  8,  8,  32, 0, 128 * 32,  1, 1,  1, 2, 2, 320, 200},
    {"CGA",  BITS,   16,  7,  14, 0, 0,         2, 2,  1, 1, 2, 640, 0},
    {"MONO", BITS,   16, 16,  32, 0, 128 * 22,  3, 3,  3, 1, 1, 640, 0},
    {"MCGA", BYTES,   8,  8,  64, 768, 128 * 64, 1, 1, 1, 2, 2, 320, 0},
};
static const int mode_format[GFX_COUNT] = {F_CEGA, F_CEGA, F_MCGA, F_SEGA, F_TDY, F_CGA, F_MONO};
const char *const gfx_key[] = {"ega", "vga", "mcga", "ega-low", "tandy", "cga", "mono", NULL};
const char *const gfx_name[] = {"EGA 640x350", "VGA 640x480", "MCGA 256 col", "EGA 320x200", "Tandy", "CGA b/w", "Mono", NULL};
const char *const set_key[] = {"none", "asia", "medieval", "west", "future-usa", "future-europe", "moon", NULL};
const char *const set_name[] = {"Standard", "Ancient Asia", "Medieval", "Wild West", "Future USA", "Future Europe", "Moon Colony", NULL};
static const char *const set_prefix[] = {"", "ASIA", "MEDI", "WEST", "FUSA", "FEUR", "MOON"};
const char *const snd_key[] = {"v107", "v102", "soundblaster", "speaker", NULL};
const char *const snd_name[] = {"Version 1.07", "Version 1.02", "Sound Blaster", "PC speaker", NULL};
int key_index(const char *const *keys, const char *key) {
    for (int i = 0; keys[i]; i++) if (!strcmp(keys[i], key)) return i;
    return -1;
}

static size_t image_size(int kind, int w, int h) {
    size_t bp = kind == BYTES ? (size_t)w : kind == PACKED ? (size_t)(w + 1) / 2 : (size_t)(w + 7) / 8;
    return bp * (size_t)h * (kind == PLANAR ? 4u : 1u);
}
static void decode(const uint32_t *pal, int kind, const uint8_t *d, int w, int h, uint32_t *out, int stride) {
    int bp = (w + 7) / 8;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int s = 7 - (x & 7), b = x >> 3;
        uint32_t c;
        if (kind == PLANAR) {
            const uint8_t *r = d + y * 4 * bp + b;
            c = pal[((r[0] >> s) & 1) << 3 | ((r[bp] >> s) & 1) << 2 | ((r[2 * bp] >> s) & 1) << 1 | ((r[3 * bp] >> s) & 1)];
        } else if (kind == PACKED) {
            uint8_t v = d[y * ((w + 1) / 2) + (x >> 1)];
            c = pal[x & 1 ? v & 15 : v >> 4];
        } else if (kind == BYTES) c = pal[d[y * w + x]];
        else c = (d[y * bp + b] >> s) & 1 ? 0xFFFFFFFFu : 0xFF000000u;
        out[y * stride + x] = c;
    }
}
/* Nearest-neighbour resize, so every mode shares one 640-wide canvas. */
static bool resize(Image *im, int w, int h) {
    if (im->w == w && im->h == h) return true;
    Image n;
    if (!image_new(&n, w, h)) return false;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) n.px[y * w + x] = im->px[(y * im->h / h) * im->w + x * im->w / w];
    free(im->px);
    *im = n;
    return true;
}

/* One graphics file, unpacked: a base xxxDAT.PGF or a graphics set. */
typedef struct {
    uint8_t *buf;
    const uint8_t *tiles, *mini;
    size_t mini_n;
    struct { const uint8_t *p; size_t n; int kind; } ch[SH_COUNT];
    int fmt;
    uint32_t pal[256];
} Art;
/* MCGA files have no mask chunks, so from chunk 11 on they skip every second one. */
static int chunk_slot(int fmt, int k) { return fmt == F_MCGA && k > SH_TRAIN ? SH_TRAIN + (k - SH_TRAIN) * 2 : k; }
static bool old_chunks(Art *a, const uint8_t *d, size_t n, size_t o) {
    const Layout *L = &layout[a->fmt];
    int k = 0, want = a->fmt == F_MCGA ? 17 : SH_COUNT;
    for (; o + 3 <= n && k < want; k++) {
        size_t sz = rd16(d + o + 1);
        if (o + 3 + sz > n) return false;
        int slot = chunk_slot(a->fmt, k);
        a->ch[slot].p = d + o + 3; a->ch[slot].n = sz;
        /* Tandy masks are packed too, and MCGA is one byte per pixel throughout */
        a->ch[slot].kind = L->kind == PACKED || L->kind == BYTES || d[o] == 4 ? L->kind : BITS;
        o += 3 + sz;
    }
    a->mini = a->ch[0].p; a->mini_n = a->ch[0].n;
    return k == want;
}
static bool art_open_base(Art *a, const GameFile *f, int fmt, const uint32_t *pal) {
    const Layout *L = &layout[fmt];
    size_t n = 0;
    memset(a, 0, sizeof *a);
    a->fmt = fmt;
    a->buf = f ? lzss_decode(f->data, f->size, &n) : NULL;
    size_t tiles = (size_t)L->skip + 960u * (size_t)L->tbytes;
    if (!a->buf || n < tiles + (size_t)L->fontbytes) return false;
    memcpy(a->pal, pal, 16 * sizeof *pal);
    if (fmt == F_MCGA) for (int i = 0; i < 256; i++) {
        uint32_t c = 0xFF;
        for (int k = 0; k < 3; k++) { unsigned v = a->buf[i * 3 + k] & 63; c = c << 8 | v << 2 | v >> 4; }
        a->pal[i] = c;
    }
    a->tiles = a->buf + L->skip;
    return old_chunks(a, a->buf, n, tiles + (size_t)L->fontbytes);
}
static bool art_open_set(Art *a, const GameFile *f, int fmt) {
    const Layout *L = &layout[fmt];
    memset(a, 0, sizeof *a);
    a->fmt = fmt;
    if (!f) return false;
    /* banner, 0x1A, name\0, mode letter, three file names\0, then LZSS data */
    size_t p = 0, n = 0;
    while (p < f->size && f->data[p] != 0x1A) p++;
    for (int i = 0; i < 4; i++) {
        p++;
        while (p < f->size && f->data[p]) p++;
        if (i == 0) p++;                                /* the mode letter follows the name */
    }
    p++;
    if (p >= f->size) return false;
    const uint8_t *d = a->buf = lzss_decode(f->data + p, f->size - p, &n);
    if (!d || n < 5) return false;
    int blocks = (int)rd16(d), bpp = d[2], want = fmt == F_MCGA ? 17 : SH_COUNT;
    if (blocks != want || bpp != (fmt == F_MCGA ? 8 : L->kind == BITS ? 1 : 4)) return false;
    size_t o = 5;
    if (o + (3u << bpp) > n) return false;
    for (int i = 0; i < 1 << bpp; i++) a->pal[i] = 0xFF000000u | (uint32_t)d[o + (size_t)i * 3] << 16 | (uint32_t)d[o + (size_t)i * 3 + 1] << 8 | d[o + (size_t)i * 3 + 2];
    o += 3u << bpp;
    for (int k = 0; k < blocks; k++) {
        if (o + 12 > n) return false;
        unsigned w = rd16(d + o), h = rd16(d + o + 2), c = rd16(d + o + 4), type = rd16(d + o + 6);
        size_t sz = rd16(d + o + 8) | (size_t)rd16(d + o + 10) << 16;
        o += 12;
        if (sz > n - o) return false;
        if (!k) {
            if ((int)w != L->tw || (int)h != L->th || c != 960 || sz < 960u * (size_t)L->tbytes) return false;
            a->tiles = d + o;
        } else {
            int slot = chunk_slot(fmt, k);
            a->ch[slot].p = d + o; a->ch[slot].n = sz;
            a->ch[slot].kind = bpp == 8 ? BYTES : type >= 256 ? BITS : L->kind;
        }
        o += sz;
    }
    if (o + 3 > n) return false;
    a->mini = d + o + 3; a->mini_n = rd16(d + o + 1);
    return o + 3 + a->mini_n <= n;
}
static bool load_sheet(Sheet *sh, const Art *a, int c) {
    size_t p = 0;
    const uint8_t *d = a->ch[c].p;
    while (p + 4 <= a->ch[c].n) {
        int w = (int)rd16(d + p), h = (int)rd16(d + p + 2);
        size_t sz = image_size(a->ch[c].kind, w, h);
        p += 4;
        if (w < 1 || h < 1 || w > 640 || h > 480 || p + sz > a->ch[c].n) return false;
        Image *t = realloc(sh->frame, sizeof(Image) * (size_t)(sh->count + 1));
        if (!t) return false;
        sh->frame = t;
        if (!image_new(&sh->frame[sh->count], w, h)) return false;
        decode(a->pal, a->ch[c].kind, d + p, w, h, sh->frame[sh->count++].px, w);
        if (a->fmt == F_MCGA && c >= SH_TRAIN)          /* colour 0 is transparent */
            for (int i = 0; i < w * h; i++) if (!d[p + (size_t)i]) sh->frame[sh->count - 1].px[i] = 0;
        p += sz;
    }
    return true;
}
static void sheet_free(Sheet *s) {
    for (int f = 0; f < s->count; f++) free(s->frame[f].px);
    free(s->frame);
    memset(s, 0, sizeof *s);
}
static bool load_sprite(Assets *a, const Art *art, int c) {
    const Layout *L = &layout[art->fmt];
    sheet_free(&a->sheet[c]); sheet_free(&a->sheet[c + 1]);
    Sheet *s = &a->sheet[c], *m = &a->sheet[c + 1];
    if (!load_sheet(s, art, c) || (art->fmt != F_MCGA && !load_sheet(m, art, c + 1))) return false;
    for (int f = 0; f < s->count; f++) {
        Image *i = &s->frame[f];                        /* AND mask: anything but black = transparent */
        if (f < m->count && i->w == m->frame[f].w && i->h == m->frame[f].h)
            for (int q = 0; q < i->w * i->h; q++) if (m->frame[f].px[q] != 0xFF000000u) i->px[q] = 0;
        if (!resize(i, i->w * L->sx, i->h * L->sy)) return false;
    }
    return true;
}
static bool load_art(Assets *a, const Art *art) {
    const Layout *L = &layout[art->fmt];
    int tw = L->tw, th = L->th;
    if (art->mini_n < 960u * (size_t)L->mbytes || !image_new(&a->tiles, 32 * tw, 30 * th) || !image_new(&a->mini, 32 * L->mw, 30 * L->mh)) return false;
    for (int t = 0; t < 960; t++) {
        decode(art->pal, L->kind, art->tiles + t * L->tbytes, tw, th, a->tiles.px + (t / 32) * th * 32 * tw + (t % 32) * tw, 32 * tw);
        const uint8_t *p = art->mini + t * L->mbytes;
        uint32_t *out = a->mini.px + (t / 32) * L->mh * 32 * L->mw + (t % 32) * L->mw;
        switch (art->fmt) {
        case F_SEGA: *out = art->pal[(p[0] & 1) << 3 | (p[1] & 1) << 2 | (p[2] & 1) << 1 | (p[3] & 1)]; break;
        case F_TDY:  *out = art->pal[p[0] & 15]; break;
        case F_MCGA: *out = art->pal[p[0]]; break;
        case F_CGA:  for (int i = 0; i < 4; i++) out[i / 2 * 64 + i % 2] = (p[0] >> (7 - i)) & 1 ? 0xFFFFFFFFu : 0xFF000000u; break;
        default:     decode(art->pal, L->kind, p, 3, 3, out, 96);
        }
    }
    if (!resize(&a->tiles, 32 * tw * L->sx, 30 * th * L->sy) || !resize(&a->mini, 96, 90)) return false;
    for (int c = 1; c < SH_TRAIN; c++) if (!load_sheet(&a->sheet[c], art, c)) return false;
    for (int c = SH_TRAIN; c < SH_COUNT; c += 2) if (!load_sprite(a, art, c)) return false;
    return true;
}

/* Full screens. Classic's start with a 12-byte header, older ones are raw. */
static void load_screen(const GameFiles *fs, const char *name, const char *group, int fmt, const uint32_t *pal, Image *im, bool *is_new) {
    const Layout *L = &layout[fmt];
    const GameFile *f = files_find_in(fs, group, name);
    if (!f) f = files_find(fs, name);
    size_t n = 0;
    uint8_t *d = f ? lzss_decode(f->data, f->size, &n) : NULL;
    if (!d || n < 12) { free(d); return; }
    int bpp = d[2], w = (int)rd16(d + 8), h = (int)rd16(d + 10), kind = L->kind;
    size_t o = 12;
    bool header = !rd16(d) && (bpp == 1 || bpp == 4 || bpp == 8) && (((w == 320 || w == 640) && h >= 190 && h <= 480) || (w >= 48 && w <= 64 && h >= 100 && h <= 200));
    if (header) kind = bpp == 8 ? BYTES : bpp == 4 ? PLANAR : BITS;
    else {
        o = 0; w = L->sw;
        h = L->sh ? L->sh : (int)(n / image_size(kind, w, 1));
    }
    if (h > 0 && h <= 480 && n - o >= image_size(kind, w, h) && image_new(im, w, h)) {
        decode(pal, kind, d + o, w, h, im->px, w);
        if (w == 320) resize(im, 640, h * 2);
        else if (!header && w == 640) resize(im, 640, h * L->sy);
        *is_new = header;
    }
    free(d);
}
/* Classic's .CIM pictures: u16 w, u16 h, then 04 n = skip n rows, 08 n c = n pixels of colour c,
   0C n ... = n pixels as given, 10 = end of row, 00 = end. */
static void load_cim(const GameFile *f, const uint32_t *pal, Image *im) {
    if (!f || f->size < 5) return;
    int w = (int)rd16(f->data), h = (int)rd16(f->data + 2), x = 0, y = 0;
    if (w < 1 || h < 1 || w > 640 || h > 480 || !image_new(im, w, h)) return;
    for (int i = 0; i < w * h; i++) im->px[i] = pal[0];
    for (size_t p = 4; p + 2 < f->size && y < h;) {
        uint8_t op = f->data[p++];
        if (!op) break;
        if (op == 0x10) { x = 0; y++; continue; }
        int n = f->data[p++];
        if (op == 4) { y += n; continue; }
        if (op != 8 && op != 12) break;
        for (int i = 0; i < n && p < f->size; i++, x++) {
            uint32_t c = pal[f->data[p] & 15];
            if (op == 12) p++;
            if (x < w && y < h) im->px[y * w + x] = c;
        }
        if (op == 8) p++;
    }
}

static void set_message(Assets *a, int i, const uint8_t *p, size_t len) {
    char *m = malloc(len + 1);
    if (!m) return;
    memcpy(m, p, len); m[len] = 0;
    free(a->message[i]);
    a->message[i] = m;
}
static void load_text(Assets *a, const uint8_t *exe, size_t n) {
    /* Up to v1.07 the message table is in the EXE, a run of NUL-terminated strings; find its first entry. */
    static const char key[] = "More residential";
    const uint8_t *p = exe ? find_bytes(exe, n, key, sizeof key - 1) : NULL;
    if (!p) return;
    for (int i = 1; i <= MSG_MAX; i++) {
        size_t left = n - (size_t)(p - exe), len = 0;
        while (len < left && p[len]) len++;
        if (!len || len > 100 || len == left) return;
        set_message(a, i, p, len);
        p += len + 1;
    }
}
/* v1.10 and later: the messages come first in a .PTF file, with FE-code strings between them. */
static void load_ptf(Assets *a, const GameFile *f) {
    size_t n = 0, p = 3;
    uint8_t *d = f ? lzss_decode(f->data, f->size, &n) : NULL;
    if (d && n > 4) while (p < n && d[p - 1]) p++;      /* skip the header string */
    for (int i = 1; d && p < n && i <= MSG_MAX;) {
        size_t len = 0;
        while (p + len < n && d[p + len]) len++;
        if (len && d[p] != 0xFE && len < 100) set_message(a, i++, d + p, len);
        p += len + 1;
    }
    free(d);
}

static bool put_sound(Assets *a, int i, const uint8_t *d, size_t len, int rate, bool nibbles, bool speaker) {
    uint8_t *s = malloc(len * 2 + 1);
    if (!s) return false;
    if (!nibbles) memcpy(s, d, len);
    else {
        for (size_t k = 0; k < len; k++) { s[2 * k] = (uint8_t)((d[k] >> 4) * 17); s[2 * k + 1] = (uint8_t)((d[k] & 15) * 17); }
        len *= 2;
        /* the PC speaker could only be on or off */
        if (speaker) for (size_t k = 0; k < len; k++) s[k] = s[k] >= 8 * 17 ? 200 : 56;
    }
    free(a->pcm[i]);
    a->pcm[i] = s; a->pcm_len[i] = (int)len; a->pcm_rate[i] = rate;
    return true;
}
/* 4-bit bank: SOUNDDAT.V4 is raw, .PSF files are packed. A bank with an impossible length is damaged and refused. */
static bool load_bank(Assets *a, const GameFile *f, bool speaker) {
    size_t n = 0;
    if (!f) return false;
    uint8_t *d = has_ext(f->name, ".V4") ? NULL : lzss_decode(f->data, f->size, &n);
    const uint8_t *p = d ? d : f->data;
    if (!d) n = f->size;
    bool ok = n > 2;
    for (int pass = 0; ok && pass < 2; pass++) {
        size_t o = 2;
        for (int i = 0; ok && i < 8; i++) {
            size_t len = o + 2 <= n ? rd16(p + o) : 0;
            o += 2;
            if (!len || len > 15000 || o + len > n) { ok = false; break; }
            if (pass) put_sound(a, i, p + o, len, SOUND_RATE, true, speaker);
            o += len;
        }
    }
    free(d);
    return ok;
}
/* Creative Voice File, block type 1 (sound) and 2 (more sound), 8-bit PCM only. */
static bool load_voc(Assets *a, const GameFile *f, int i) {
    if (!f || f->size < 32) return false;
    size_t o = rd16(f->data + 20);
    while (o + 6 < f->size && f->data[o]) {
        size_t len = rd16(f->data + o + 1) | (size_t)f->data[o + 3] << 16;
        if (f->data[o] == 1 && len > 2 && o + 4 + len <= f->size && f->data[o + 5] == 0)
            return put_sound(a, i, f->data + o + 6, len - 2, 1000000 / (256 - f->data[o + 4]), false, false);
        o += 4 + len;
    }
    return false;
}
static void load_sounds(Assets *a, const GameFiles *fs) {
    static const char *const voc[8] = {"COPTER", "EXPLODE", "MANGO", "POLICE", "TOOTIT", "BULLLOOP", "PLOP", "HONK"};
    Options *o = &a->opt;
    char name[16];
    int got = 0;
    for (int i = 0; i < 8; i++) { snprintf(name, sizeof name, "%s.VOC", voc[i]); got += load_voc(a, files_find(fs, name), i); }
    if (o->sound == SND_SB && got == 8) return;
    if (o->sound == SND_SB) o->sound = SND_V107;
    bool speaker = o->sound == SND_SPEAKER;
    if (o->set) {
        snprintf(name, sizeof name, "%s_SND.PSF", set_prefix[o->set]);
        if (load_bank(a, files_find(fs, name), speaker)) return;
    }
    if (o->sound == SND_V102 && load_bank(a, files_find(fs, "SOUNDDAT.V4"), speaker)) return;
    if (o->sound == SND_V102) o->sound = SND_V107;
    for (int i = 0; i < fs->count; i++) if (!strcmp(fs->file[i].name, "SOUNDDAT.PSF") && load_bank(a, &fs->file[i], speaker)) return;
    if (!load_bank(a, files_find(fs, "SOUNDDAT.V4"), speaker) && got == 8) o->sound = SND_SB;   /* Classic alone: its 4-bit bank may be damaged */
}

bool assets_load(Assets *a, const GameFiles *fs, const Options *opt, char *err, size_t errlen) {
    memset(a, 0, sizeof *a);
    a->opt = *opt;
    Options *o = &a->opt;
    int fmt = mode_format[o->mode];
    a->mode = o->mode;
    a->bw = layout[fmt].kind == BITS;
    a->th = layout[fmt].th * layout[fmt].sy;

    uint32_t std[256] = {0}, ega[256] = {0};
    for (int i = 0; i < 16; i++) std[i] = ega64(ega_default[i]);
    size_t en = 0, n = 0;
    const GameFile *ef = files_find(fs, "SIMCITY.EXE");
    uint8_t *exe = ef ? unexepack(ef->data, ef->size, &en) : NULL;
    load_palette(ega, exe, en);
    load_text(a, exe, en);
    free(exe);
    if (!a->message[MSG_MAX]) load_ptf(a, files_find(fs, "MESSAGE.PTF"));

    Art art;
    char name[16];
    bool ok;
    if (o->set) {
        int sf = fmt == F_TDY ? F_SEGA : fmt;           /* v1.10's 320x200 sets are for both EGA and Tandy */
        snprintf(name, sizeof name, "%s%s.PGF", set_prefix[o->set], layout[sf].prefix);
        const GameFile *f = files_find_in(fs, o->sets_v110 ? "V110" : "CLASSIC", name);
        if (!f) f = files_find(fs, name);
        ok = sf != F_CGA && art_open_set(&art, f, sf) && load_art(a, &art);
        if (sf == F_CGA) memset(&art, 0, sizeof art);
        if (!ok) snprintf(err, errlen, "%s has no art for %s", set_name[o->set], gfx_name[o->mode]);
        if (ok) {
            snprintf(name, sizeof name, "%s_MSG.PTF", set_prefix[o->set]);
            f = files_find_in(fs, o->sets_v110 ? "V110" : "CLASSIC", name);
            load_ptf(a, f ? f : files_find(fs, name));
        }
    } else {
        snprintf(name, sizeof name, "%sDAT.PGF", layout[fmt].prefix);
        ok = art_open_base(&art, files_find(fs, name), fmt, fmt == F_CEGA ? ega : std) && load_art(a, &art);
        if (!ok) snprintf(err, errlen, "%s is missing or could not be decoded", name);
        if (ok && o->green_monster) {
            Art old;
            const GameFile *f = files_find_in(fs, "V102", name);
            if (!f || !art_open_base(&old, f, fmt, fmt == F_CEGA ? ega : std) || !load_sprite(a, &old, SH_MONSTER)) {
                o->green_monster = false;               /* not in this copy or mode */
                load_sprite(a, &art, SH_MONSTER);
            }
            if (f) free(old.buf);
        }
    }
    if (ok && fmt == F_MCGA) {                          /* the screens use the base game's palette */
        Art base;
        if (o->set && art_open_base(&base, files_find(fs, "MCGADAT.PGF"), fmt, std)) memcpy(art.pal, base.pal, sizeof art.pal);
        if (o->set) free(base.buf);
    }
    if (!ok) { free(art.buf); assets_free(a); return false; }
    const uint32_t *sp = fmt == F_MCGA ? art.pal : fmt == F_CEGA ? ega : std;
    /* The title and scenario screens may use another mode than the game. */
    if (o->title < 0 || o->title > GFX_COUNT) o->title = 0;
    int tmode = o->title ? o->title - 1 : o->mode, tf = mode_format[tmode];
    const uint32_t *tp = tf == F_CEGA ? ega : std;
    Art mp = {0};
    if (tf == F_MCGA) {
        if (fmt == F_MCGA) tp = art.pal;
        else if (art_open_base(&mp, files_find(fs, "MCGADAT.PGF"), F_MCGA, std)) tp = mp.pal;
    }
    const char *sg = o->classic_screens ? "CLASSIC" : tf == F_MCGA ? "V110" : "BASE";
    snprintf(name, sizeof name, "%sNTRO.PPF", layout[tf].prefix);
    if (tmode == GFX_VGA && files_find(fs, "CVGANTRO.PPF")) load_screen(fs, "CVGANTRO.PPF", "CLASSIC", tf, std, &a->intro, &a->intro_new);
    else load_screen(fs, name, sg, tf, tp, &a->intro, &a->intro_new);
    snprintf(name, sizeof name, "%sSCEN.PPF", layout[tf].prefix);
    load_screen(fs, name, sg, tf, tp, &a->scenario, &a->scenario_new);
    free(mp.buf);
    a->intro_mode = a->scenario_mode = tmode;
    if (tmode == GFX_VGA && !a->intro_new) a->intro_mode = GFX_CEGA;
    if (!a->intro.px) { load_screen(fs, "CEGANTRO.PPF", sg, F_CEGA, ega, &a->intro, &a->intro_new); a->intro_mode = GFX_CEGA; }
    if (!a->scenario.px) { load_screen(fs, "CEGASCEN.PPF", sg, F_CEGA, ega, &a->scenario, &a->scenario_new); a->scenario_mode = GFX_CEGA; }
    bool unused;
    snprintf(name, sizeof name, "%sTBAR.PGF", fmt == F_MCGA ? "MCGA" : a->bw ? "MONO" : "CEGA");
    load_screen(fs, name, "CLASSIC", fmt, fmt == F_MCGA ? sp : fmt == F_CEGA ? ega : std, &a->tbar, &unused);
    load_screen(fs, "CEGATE.PPF", "CLASSIC", F_CEGA, ega, &a->edit_title, &unused);
    load_cim(files_find(fs, "MAXIS.CIM"), std, &a->logo);
    load_cim(files_find(fs, "POSTCARD.CIM"), std, &a->postcard);
    free(art.buf);

    static const uint8_t light[16] = {0,0,0,1,0,0,0,1,0,0,1,1,1,1,1,1};
    for (int i = 0; i < 16; i++) a->ui[i] = a->bw ? (light[i] ? 0xFFFFFFFFu : 0xFF000000u) : fmt == F_CEGA && !o->set ? ega[i] : std[i];
    /* All modes share the 8x14 font of the mono set; the EGA and CGA sets have none (they used the video BIOS). */
    const GameFile *mf = files_find(fs, "MONODAT.PGF");
    uint8_t *d = mf ? lzss_decode(mf->data, mf->size, &n) : NULL;
    size_t fo = 960u * 32u + 128u * 8u;
    if (d && n >= fo + 128 * 14) { memcpy(a->font14, d + fo, 128 * 14); a->has_font = true; }
    free(d);
    load_sounds(a, fs);
    return true;
}
void assets_free(Assets *a) {
    free(a->tiles.px); free(a->mini.px); free(a->intro.px); free(a->scenario.px); free(a->tbar.px); free(a->edit_title.px); free(a->logo.px); free(a->postcard.px);
    for (int c = 0; c < SH_COUNT; c++) sheet_free(&a->sheet[c]);
    for (int i = 0; i < 8; i++) free(a->pcm[i]);
    for (int i = 0; i <= MSG_MAX; i++) free(a->message[i]);
    memset(a, 0, sizeof *a);
}
