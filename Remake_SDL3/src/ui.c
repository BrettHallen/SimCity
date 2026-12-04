#include "ui.h"
#include "sim.h"
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
uint32_t canvas[CW * CH];
static const Assets *as;
static int cx0, cy0, cx1 = CW, cy1 = CH;

void ui_init(const Assets *a) { as = a; }
void ui_clip(int x, int y, int w, int h) {
    cx0 = x < 0 ? 0 : x; cy0 = y < 0 ? 0 : y;
    cx1 = x + w > CW ? CW : x + w; cy1 = y + h > CH ? CH : y + h;
}
void ui_fill(int x, int y, int w, int h, int colour) {
    uint32_t c = as->ui[colour & 15] | 0xFF000000u;
    int xe = x + w < cx1 ? x + w : cx1, ye = y + h < cy1 ? y + h : cy1;
    if (x < cx0) x = cx0;
    if (y < cy0) y = cy0;
    for (; y < ye; y++) for (int i = x; i < xe; i++) canvas[y * CW + i] = c;
}
void ui_invert(int x, int y, int w, int h) {
    for (int r = y; r < y + h; r++) for (int i = x; i < x + w; i++)
        if (i >= cx0 && i < cx1 && r >= cy0 && r < cy1) canvas[r * CW + i] ^= 0xFFFFFF;
}
void ui_outline(int x, int y, int w, int h, int c) {
    ui_fill(x, y, w, 1, c); ui_fill(x, y + h - 1, w, 1, c);
    ui_fill(x, y, 1, h, c); ui_fill(x + w - 1, y, 1, h, c);
}
void ui_frame(int x, int y, int w, int h) {
    ui_fill(x, y, w, h, LGREY);
    ui_outline(x, y, w, h, BLACK);
    ui_outline(x + 1, y + 1, w - 2, h - 2, WHITE);
}
void ui_text(int x, int y, int colour, const char *fmt, ...) {
    char s[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    if (!as->has_font) return;
    uint32_t c = as->ui[colour & 15] | 0xFF000000u;
    for (const char *p = s; *p; p++, x += 8)
        for (int r = 0; r < 14; r++) {
            uint8_t b = as->font14[(unsigned char)*p & 127][r];
            for (int i = 0; i < 8; i++)
                if (b & (0x80 >> i) && x + i >= cx0 && x + i < cx1 && y + r >= cy0 && y + r < cy1) canvas[(y + r) * CW + x + i] = c;
        }
}
void ui_blit_part(const Image *m, int sx, int sy, int w, int h, int x, int y) {
    for (int r = 0; r < h; r++) {
        if (y + r < cy0 || y + r >= cy1 || sy + r >= m->h) continue;
        const uint32_t *s = m->px + (sy + r) * m->w + sx;
        uint32_t *d = canvas + (y + r) * CW;
        for (int i = 0; i < w && sx + i < m->w; i++)
            if (x + i >= cx0 && x + i < cx1 && s[i] >> 24) d[x + i] = s[i];
    }
}
void ui_blit(const Image *m, int x, int y) { if (m->px) ui_blit_part(m, 0, 0, m->w, m->h, x, y); }
