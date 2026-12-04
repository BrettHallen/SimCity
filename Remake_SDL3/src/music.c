/* Plays Classic's SCTUNE.XMI with a small two-operator FM synthesiser, using the AdLib instruments in SIMTIMBR.AD.
   It follows how the Yamaha OPL2 chip works but is not an exact copy of it. No SDL here. */
#include "music.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { VOICES = 18, TICKS = 120 };      /* XMIDI always runs at 120 ticks a second */
typedef struct { double phase, level; int stage; float out, out2; const uint8_t *reg; double atk, dec, rel, sus, tl, mult; } Op;
typedef struct { bool on, held; int ch, note; long off_at, age; Op op[2]; const uint8_t *t; double hz, vol; } Voice;
static const uint8_t *ev, *evend, *timbre;
static size_t timbre_n;
static const uint8_t *pc;
static int rate;
static long tick, delay;
static double frac;
static Voice v[VOICES];
static struct { int program, volume, expression, bend; } ch[16];

static unsigned be32(const uint8_t *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static const uint8_t *find_timbre(int patch, int bank) {
    for (size_t o = 0; o + 6 <= timbre_n && timbre[o + 1] != 0xFF; o += 6) {
        if (timbre[o] != patch || timbre[o + 1] != bank) continue;
        size_t at = timbre[o + 2] | (size_t)timbre[o + 3] << 8 | (size_t)timbre[o + 4] << 16;
        return at + 14 <= timbre_n ? timbre + at + 2 : NULL;     /* u16 size, then transpose and 11 registers */
    }
    return NULL;
}
static void restart(void) {
    pc = ev; tick = 0; delay = 0;
    memset(v, 0, sizeof v);
    for (int i = 0; i < 16; i++) { ch[i].program = 0; ch[i].volume = 127; ch[i].expression = 127; ch[i].bend = 0; }
}
bool music_open(const uint8_t *xmi, size_t n, const uint8_t *tim, size_t tn, int sample_rate) {
    ev = NULL;
    if (!xmi || !tim) return false;
    for (size_t i = 0; i + 8 < n; i++) if (!memcmp(xmi + i, "EVNT", 4)) {
        size_t len = be32(xmi + i + 4);
        if (len > n - i - 8) len = n - i - 8;
        ev = xmi + i + 8; evend = ev + len;
        break;
    }
    timbre = tim; timbre_n = tn; rate = sample_rate;
    if (ev) restart();
    return ev != NULL;
}

/* rate 0..15 plus key scaling; seconds for the full range, halving every four steps */
static double speed(int r, int ks, double slowest) {
    if (!r) return 0;
    int e = r * 4 + ks;
    if (e > 60) e = 60;
    return 96.0 / (slowest / pow(2, (e - 4) / 4.0)) / rate;      /* dB per sample */
}
static void op_start(Op *o, const uint8_t *r, double hz, bool carrier) {
    static const double mult[16] = {.5,1,2,3,4,5,6,7,8,9,10,10,12,12,15,15};
    static const double ksl[4] = {0, 3, 1.5, 6};                 /* dB per octave */
    int octave = (int)floor(log2(hz / 32.7)), ks;
    if (octave < 0) octave = 0;
    if (octave > 7) octave = 7;
    ks = r[0] & 0x10 ? octave * 2 : octave / 2;
    memset(o, 0, sizeof *o);
    o->reg = r;
    o->level = 96; o->stage = 1;
    o->mult = mult[r[0] & 15];
    o->tl = (r[1] & 63) * .75 + ksl[r[1] >> 6] * (octave > 1 ? octave - 1 : 0);
    o->atk = speed(r[2] >> 4, ks, 2.826);
    o->dec = speed(r[2] & 15, ks, 39.28);
    o->sus = (r[3] >> 4) == 15 ? 93 : (r[3] >> 4) * 3;
    o->rel = speed(r[3] & 15, ks, 39.28);
    (void)carrier;
}
static void note_on(int c, int note, int vel, long dur) {
    const uint8_t *t = c == 9 ? find_timbre(note, 127) : find_timbre(ch[c].program, 0);
    if (!t || !vel) return;
    Voice *b = &v[0];
    for (int i = 0; i < VOICES; i++) {
        if (!v[i].on) { b = &v[i]; break; }
        if ((!v[i].held && b->held) || (v[i].held == b->held && v[i].age < b->age)) b = &v[i];
    }
    int n = c == 9 ? t[0] : note + (int8_t)t[0];
    memset(b, 0, sizeof *b);
    b->on = b->held = true;
    b->ch = c; b->note = note; b->t = t; b->age = tick; b->off_at = tick + dur;
    b->hz = 440 * pow(2, (n - 69) / 12.0);
    b->vol = pow(vel / 127.0, 1.2);
    op_start(&b->op[0], t + 1, b->hz, false);                    /* modulator: 5 bytes, feedback byte, carrier: 5 bytes */
    op_start(&b->op[1], t + 7, b->hz, true);
}
static long vlq(void) {
    long n = 0;
    while (pc < evend) { uint8_t b = *pc++; n = n << 7 | (b & 127); if (!(b & 128)) break; }
    return n;
}
static void run_tick(void) {
    for (int i = 0; i < VOICES; i++) if (v[i].on && v[i].held && tick >= v[i].off_at) { v[i].held = false; v[i].op[0].stage = v[i].op[1].stage = 4; }
    if (delay > 0) delay--;
    for (int guard = 0; !delay && guard < 4096; guard++) {
        if (pc >= evend) { restart(); return; }
        uint8_t b = *pc;
        if (b < 0x80) { pc++; delay = b; if (b) { delay--; break; } continue; }
        pc++;
        int c = b & 15;
        if (b == 0xFF) { int type = pc < evend ? *pc++ : 0x2F; long len = vlq(); if (type == 0x2F || len > evend - pc) { restart(); return; } pc += len; continue; }
        if (b >= 0xF0) { long len = vlq(); if (len > evend - pc) { restart(); return; } pc += len; continue; }
        if (evend - pc < 2) { restart(); return; }
        int d1 = *pc++;
        switch (b >> 4) {
        case 9: { int vel = *pc++; note_on(c, d1, vel, vlq()); break; }
        case 12: ch[c].program = d1; break;
        case 13: break;
        case 11: { int x = *pc++; if (d1 == 7) ch[c].volume = x; if (d1 == 11) ch[c].expression = x; break; }
        case 14: ch[c].bend = (d1 | *pc++ << 7) - 8192; break;
        default: pc++;
        }
    }
    tick++;
}
static float run_op(Op *o, double hz, double pm, double extra) {
    switch (o->stage) {
    case 1:
        if ((o->reg[2] >> 4) == 15) o->level = 0; else o->level -= o->atk * (0.15 + o->level / 24);   /* fast, then slower */
        if (o->level <= 0.1) { o->level = 0; o->stage = 2; }
        break;
    case 2: o->level += o->dec; if (o->level >= o->sus) { o->level = o->sus; o->stage = 3; } break;
    case 3: if (!(o->reg[0] & 0x20)) o->level += o->rel; break;   /* not a sustained sound */
    case 4: o->level += o->rel; break;
    }
    if (o->level > 96) o->level = 96;
    o->phase += hz * o->mult / rate;
    if (o->phase > 1e6) o->phase = fmod(o->phase, 1);
    double p = o->phase + pm, s;
    p -= floor(p);
    s = sin(p * 6.283185307179586);
    switch (o->reg[4] & 3) {
    case 1: if (s < 0) s = 0; break;
    case 2: s = fabs(s); break;
    case 3: s = fmod(p, .5) < .25 ? fabs(s) : 0; break;
    }
    if (o->level >= 96) return 0;
    return (float)(s * pow(10, -(o->level + o->tl + extra) / 20));
}
void music_render(float *out, int frames) {
    memset(out, 0, sizeof *out * (size_t)frames);
    if (!ev) return;
    for (int f = 0; f < frames; f++) {
        frac += (double)TICKS / rate;
        if (frac >= 1) { frac -= 1; run_tick(); }
        double mix = 0;
        for (int i = 0; i < VOICES; i++) {
            Voice *x = &v[i];
            if (!x->on) continue;
            double hz = x->hz;
            if (ch[x->ch].bend) hz *= pow(2, ch[x->ch].bend / 8192.0 * 2 / 12);
            int fb = (x->t[6] >> 1) & 7;
            bool additive = x->t[6] & 1;
            double back = fb ? (x->op[0].out + x->op[0].out2) * 4 / (1 << (9 - fb)) : 0;
            float m = run_op(&x->op[0], hz, back, 0);
            x->op[0].out2 = x->op[0].out; x->op[0].out = m;
            float c = run_op(&x->op[1], hz, additive ? 0 : m * 4, 0);
            mix += (additive ? c + m : c) * x->vol * ch[x->ch].volume / 127 * ch[x->ch].expression / 127;
            if (x->op[1].level >= 96 && x->op[1].stage > 1 && (!additive || x->op[0].level >= 96)) x->on = false;
        }
        out[f] = (float)tanh(mix * .22);
    }
}
