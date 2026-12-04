/* Building tools and tile animation (tools-budget-terrain.md sections 1, 2, 6). */
#include "sim.h"
const Tool tools[T_COUNT] = {
    {false, 0, 0, 0, 1}, {true, 0, 1, 0, 1}, {true, 0x1000, 10, 66, 1}, {true, 0x5000, 5, 210, 1},
    {true, 0x1000, 20, 226, 1}, {true, 0x1000, 10, 40, 1}, {false, 0x5000, 100, 240, 3}, {false, 0x4000, 100, 423, 3},
    {false, 0x4000, 100, 612, 3}, {false, 0x4000, 500, 770, 3}, {false, 0x4000, 500, 761, 3}, {false, 0x4800, 3000, 779, 4},
    {false, 0xC800, 5000, 811, 4}, {false, 0x4800, 5000, 693, 4}, {false, 0x4800, 10000, 709, 6}, {false, 0x4800, 3000, 745, 4},
};
static int err;

/* Neighbour reads are plain pointer arithmetic in the original, so they run into the next column. */
static int raw(int x, int y) { int i = x * WY + y; return i >= 0 && i < WX * WY ? Map[i / WY][i % WY] : 0; }
static int neutral(int t) { t &= LOMASK; return t >= 64 && t <= 207 ? (t & 15) + 64 : t; }
static int nb(int x, int y) { return neutral(raw(x, y)); }
static bool funds(int cost) { if (TotalFunds >= cost) return true; err = 33; return false; }
static void put(int x, int y, int v, int cost) { Map[x][y] = (uint16_t)v; TotalFunds -= cost; err = 0; }

static void auto_doze(int x, int y) {
    if (!AutoBulldoze || !Map[x][y] || !(Map[x][y] & BULLBIT)) return;
    int t = neutral(Map[x][y]);
    if (t != 867 && t >= 64) return;
    if (funds(1)) put(x, y, 0, 1);
}
static void lay_doze(int x, int y) {
    if (!funds(1)) return;
    if (!(Map[x][y] & BULLBIT)) { err = 46; return; }
    int t = neutral(Map[x][y]);
    bool water = t == 64 || t == 65 || t == 208 || t == 209 || t == 224 || t == 225;
    put(x, y, water ? RIVER : DIRT, 1);
}
static bool road_h(int t) { return t == 238 || (t >= 64 && t <= 77 && t != 65); }
static bool road_v(int t) { return t == 237 || (t >= 65 && t <= 78 && t != 77); }
static void lay_road(int x, int y) {
    err = 0;
    if (!funds(10)) return;
    int t = Map[x][y] & LOMASK;
    if (!t) { put(x, y, 0x3042, 10); return; }
    if (t >= 2 && t <= 4) {
        if (!funds(50)) return;
        err = 45;
        if (road_h(nb(x + 1, y)) || road_h(nb(x - 1, y))) put(x, y, 0x1040, 50);
        else if (road_v(nb(x, y + 1)) || road_v(nb(x, y - 1))) put(x, y, 0x1041, 50);
        return;
    }
    if (t == 210) put(x, y, 0x704E, 10);
    else if (t == 211) put(x, y, 0x704D, 10);
    else if (t == 226) put(x, y, 0x30ED, 10);
    else if (t == 227) put(x, y, 0x30EE, 10);
}
static bool rail_h(int t) { return t == 221 || (t >= 224 && t <= 237 && t != 225); }
static bool rail_v(int t) { return t == 222 || (t >= 225 && t <= 238 && t != 237); }
static void lay_rail(int x, int y) {
    err = 0;
    if (!funds(20)) return;
    int t = neutral(Map[x][y]);
    if (!t) { put(x, y, 0x30E2, 20); return; }
    if (t >= 2 && t <= 4) {
        if (!funds(100)) return;
        err = 45;
        if (rail_h(nb(x + 1, y)) || rail_h(nb(x - 1, y))) put(x, y, 0x10E0, 100);
        else if (rail_v(nb(x, y + 1)) || rail_v(nb(x, y - 1))) put(x, y, 0x10E1, 100);
        return;
    }
    if (t == 210) put(x, y, 0x70DE, 20);
    else if (t == 211) put(x, y, 0x70DD, 20);
    else if (t == 66) put(x, y, 0x30EE, 20);
    else if (t == 67) put(x, y, 0x30ED, 20);
}
static bool wire_h(int x, int y) { int t = nb(x, y); return (raw(x, y) & CONDBIT) && t != 77 && t != 221 && t != 208; }
static bool wire_v(int x, int y) { int t = nb(x, y); return (raw(x, y) & CONDBIT) && t != 78 && t != 222 && t != 209; }
static void lay_wire(int x, int y) {
    err = 0;
    if (!funds(5)) return;
    int t = neutral(Map[x][y]);
    if (!t) { put(x, y, 0x70D2, 5); return; }
    if (t >= 2 && t <= 4) {
        if (!funds(25)) return;
        err = 45;
        if (wire_h(x + 1, y) || wire_h(x - 1, y)) put(x, y, 0x50D1, 25);
        else if (wire_v(x, y - 1) || wire_v(x, y + 1)) put(x, y, 0x50D0, 25);
        return;
    }
    if (t == 66) put(x, y, 0x704D, 5);
    else if (t == 67) put(x, y, 0x704E, 0);              /* BUG kept: this crossing is free */
    else if (t == 226) put(x, y, 0x70DD, 5);
    else if (t == 227) put(x, y, 0x70DE, 5);
}
static void fix_single(int x, int y) {
    /* Indexed by N=1 E=2 S=4 W=8, added to 66 (road), 226 (rail) or 210 (wire). */
    static const int tab[16] = {0, 1, 0, 2, 1, 1, 3, 7, 0, 5, 0, 6, 4, 9, 8, 10};
    int t = neutral(Map[x][y]), b = 0;
    int n[4] = {nb(x, y - 1), nb(x + 1, y), nb(x, y + 1), nb(x - 1, y)};
    bool edge[4] = {y > 0, x < WX - 1, y < WY - 1, x > 0};
    if (t >= 66 && t <= 76) {
        for (int i = 0; i < 4; i++) {
            int a = n[i]; bool v = !(i & 1);
            if (a != (v ? 237 : 238) && (a < 64 || a > 78)) continue;
            if (a == (v ? 77 : 78) || a == (v ? 238 : 237) || a == (v ? 64 : 65)) continue;
            if (edge[i]) b |= 1 << i;
        }
        Map[x][y] = (uint16_t)((66 + tab[b]) | 0x3000);
    } else if (t >= 226 && t <= 236) {
        for (int i = 0; i < 4; i++) {
            int a = n[i]; bool v = !(i & 1);
            if (a < 221 || a > 238 || a == (v ? 221 : 222) || a == (v ? 237 : 238) || a == (v ? 224 : 225)) continue;
            if (edge[i]) b |= 1 << i;
        }
        Map[x][y] = (uint16_t)((226 + tab[b]) | 0x3000);
    } else if (t >= 210 && t <= 220) {
        static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
        for (int i = 0; i < 4; i++)
            if (edge[i] && (i & 1 ? wire_h : wire_v)(x + dx[i], y + dy[i])) b |= 1 << i;
        Map[x][y] = (uint16_t)((210 + tab[b]) | 0x7000);
    }
}
static int connect_tile(int x, int y, int cmd) {        /* 0 fix only, 1 bulldoze, 2 road, 3 wire, 4 rail */
    if (!TestBounds(x, y)) return 0;
    err = 0;
    if (cmd == 1) lay_doze(x, y);
    else if (cmd) {
        auto_doze(x, y);
        if (err) return err;
        if (cmd == 2) lay_road(x, y); else if (cmd == 3) lay_wire(x, y); else lay_rail(x, y);
    }
    fix_single(x, y);
    if (y > 0) fix_single(x, y - 1);
    if (x < WX - 1) fix_single(x + 1, y);
    if (y < WY - 1) fix_single(x, y + 1);
    if (x > 0) fix_single(x - 1, y);
    return err;
}
static int zone_size(int t) {
    if ((t >= 239 && t <= 692) || (t >= 761 && t <= 778)) return 3;
    if ((t >= 693 && t <= 708) || (t >= 745 && t <= 760) || (t >= 779 && t <= 826)) return 4;
    return 0;
}
static void bulldoze(int x, int y) {
    int c = Map[x][y], t = c & LOMASK;
    if (!(c & ZONEBIT)) {
        if (t >= 2 && t <= 4) {
            if (TotalFunds < 6) return;
            connect_tile(x, y, 1);
            if (Map[x][y] != t) TotalFunds -= 5;
        } else connect_tile(x, y, 1);
        return;
    }
    if (TotalFunds <= 0) return;
    TotalFunds--;
    int s = zone_size(t), dx, dy;
    if (s) dx = dy = (1 - s) / 2;
    else if (t >= 709 && t <= 744) { s = 6; dx = (709 - t) % 6; dy = (709 - t) / 6; }
    else dx = dy = 0;
    for (int i = x + dx; i < x + dx + s; i++) for (int j = y + dy; j < y + dy + s; j++) {
        if (!TestBounds(i, j)) continue;
        int z = Map[i][j] & LOMASK;
        if (z != RADTILE && z && z != FIRE) Map[i][j] = (uint16_t)((TRand(2) + ANIMBIT) | 0x135C);
    }
    if (t == CHURCH) MenuDisaster = 0x10;               /* knocking down a church brings a tornado */
}
static bool auto_dozable(int t) { return (t >= 5 && t <= 47) || (t >= 210 && t <= 220) || (t >= 861 && t <= 869); }

int PlaceTool(int tool, int cx, int cy, bool dragging) {
    const Tool *tl = &tools[tool];
    int off = (tl->size - 1) / 2, x0 = cx - off, y0 = cy - off, n = tl->size;
    if (x0 < 0 || y0 < 0 || x0 + n > WX || y0 + n > WY || tool == T_QUERY) return 0;
    int base = tl->base, flags = tl->flags & ~ANIMBIT, doze = 0;
    bool anim = tl->flags & ANIMBIT;
    if (tool == T_BULLDOZER) { bulldoze(x0, y0); CityChanged = true; return 1; }
    if (tool == T_ROAD || tool == T_WIRE || tool == T_RAIL) {
        int r = connect_tile(x0, y0, tool);
        if (r) { if (!dragging) sound(SND_ERROR); return r; }
        CityChanged = true;
        return 1;
    }
    if (tool == T_PARK) {
        int t = Map[x0][y0] & LOMASK;
        if (t == 840 || (t >= 40 && t <= 42)) return 1;
        int z = TRand(4);
        flags = 0;
        base = z == 4 ? 0x3B48 : 0x3028 + z;
    }
    for (int y = y0; y < y0 + n; y++) for (int x = x0; x < x0 + n; x++) {
        int t = Map[x][y] & LOMASK;
        if (t >= 2 && t <= 4) return 44;
        if (!t) continue;
        if (!AutoBulldoze || !auto_dozable(t)) return 34;
        doze++;
    }
    if (TotalFunds - doze - tl->cost < 0) { sound(SND_ERROR); return 33; }
    TotalFunds -= tl->cost + doze;
    for (int y = 0, i = 0; y < n; y++) for (int x = 0; x < n; x++, i++) {
        int v = base + i + flags;
        if (x == 1 && y == 1 && n > 1) v = (v + ZONEBIT) | BULLBIT;
        else if (x == 1 && y == 2 && anim) v += ANIMBIT;        /* one tile only: the EXE tests x == 1 first */
        Map[x0 + x][y0 + y] = (uint16_t)v;
    }
    /* reconnect roads, rails and wires around the edge */
    int px = x0, py = y0 - 1;
    for (int i = 0; i < n; i++) connect_tile(px++, py, 0);
    py++;
    for (int i = 0; i < n; i++) connect_tile(px, py++, 0);
    px--;
    for (int i = 0; i < n; i++) connect_tile(px--, py, 0);
    py--;
    for (int i = 0; i < n; i++) connect_tile(px, py--, 0);
    CityChanged = true;
    return 1;
}

/* The map explosion and fountain tiles advance in the map itself, and only while they are on screen. */
void AnimateTiles(int x0, int y0, int w, int h) {
    for (int x = x0; x < x0 + w; x++) for (int y = y0; y < y0 + h; y++) {
        if (!TestBounds(x, y) || !(Map[x][y] & ANIMBIT)) continue;
        int t = Map[x][y] & LOMASK;
        if (t < 860 || t > 883) continue;
        int n = t == 867 ? 867 : t == 871 ? 868 : t == 883 ? 872 : t + 1;
        Map[x][y] = (uint16_t)((Map[x][y] & ~LOMASK) | n);
    }
}

int TileShown(int x, int y) {
    unsigned f = AnimFrame;
    int c = Map[x][y], t = c & LOMASK;
    if (t == CHANNEL) t = RIVER;
    if ((c & ZONEBIT) && !(c & PWRBIT) && SimSpeed) return f & 2 ? LIGHTNING : t;
    if (!(c & ANIMBIT)) return t;
    int g = t & 0xFF0;
    if (g == 0x50 || g == 0x90) return t + (int)(f & 3) * 16;
    if (g == 0x30) {
        if ((t & 0x38) == 0x38) return 0x38 + (int)((t + f) & 7);
        return (t & 0x38) + (int)(((t & 7) + f) & 3);
    }
    if (t >= 884) {
        if (t >= 932 && t <= 947) return ((t - 4) & ~7) + 4 + (int)(f & 7);
        return (t & ~3) + (int)(f & 3);
    }
    if (t >= 860 || t < 832) return t;
    if (t >= 852) return 852 + (int)((t - 852 + f) & 7);
    int m = t < 840 ? 7 : 3;
    return (t & ~m) + (int)((t + f) & (unsigned)m);
}
