/* Terrain generator (tools-budget-terrain.md section 5). */
#include "sim.h"
#include <string.h>
static int MapX, MapY, StartX, StartY, Dir, LastDir;
static const char *const BR[9] = {"000333000","003222300","032222230","322222223","322242223","322222223","032222230","003222300","000333000"};
static const char *const SR[6] = {"003300","032230","322223","322223","032230","003300"};

static int EGRand(int n) { int a = ERand(n), b = ERand(n); return a < b ? a : b; }
static void PutOnMap(int t, int xo, int yo) {
    int x = MapX + xo, y = MapY + yo;
    if (!t || !TestBounds(x, y)) return;
    int c = Map[x][y] & LOMASK;
    if (Map[x][y]) { if (c == RIVER && t != CHANNEL) return; if (c == CHANNEL) return; }
    Map[x][y] = (uint16_t)t;
}
static void BRivPlop(void) { for (int x = 0; x < 9; x++) for (int y = 0; y < 9; y++) PutOnMap(BR[y][x] - '0', x, y); }
static void SRivPlop(void) { for (int x = 0; x < 6; x++) for (int y = 0; y < 6; y++) PutOnMap(SR[y][x] - '0', x, y); }
static void MoveMap(int d) {
    static const int dx[8] = {0, 1, 1, 1, 0, -1, -1, -1}, dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    MapX += dx[d & 7]; MapY += dy[d & 7];
}
static void DoBRiv(void) {
    while (TestBounds(MapX + 4, MapY + 4)) {
        BRivPlop();
        if (ERand(10) > 4) Dir++;
        if (ERand(10) > 4) Dir--;
        if (!ERand(10)) Dir = LastDir;
        MoveMap(Dir);
    }
}
static void DoSRiv(void) {
    while (TestBounds(MapX + 3, MapY + 3)) {
        SRivPlop();
        if (ERand(10) > 5) Dir++;
        if (ERand(10) > 5) Dir--;
        if (!ERand(12)) Dir = LastDir;
        MoveMap(Dir);
    }
}
static void DoRivers(void) {
    LastDir = Dir = ERand(3); DoBRiv();
    MapX = StartX; MapY = StartY; LastDir ^= 4; Dir = LastDir; DoBRiv();
    MapX = StartX; MapY = StartY; LastDir = ERand(3); DoSRiv();     /* Dir is carried over */
}
static void MakeLakes(void) {
    int n = ERand(10);
    for (int t = 0; t < n; t++) {
        int x = ERand(99) + 10, y = ERand(80) + 10, m = ERand(12) + 2;
        for (int z = 0; z < m; z++) {
            MapX = ERand(12) + x - 6; MapY = ERand(12) + y - 6;
            if (ERand(4)) SRivPlop(); else BRivPlop();
        }
    }
}
static const int ndx[4] = {-1, 0, 1, 0}, ndy[4] = {0, 1, 0, -1};
static void SmoothRiver(void) {
    static const int ed[16] = {13,13,17,15,5,2,19,17,9,11,2,13,7,9,5,2};
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        if (Map[x][y] != 3) continue;
        int b = 0;
        for (int z = 0; z < 4; z++) { b <<= 1; int i = x + ndx[z], j = y + ndy[z]; if (TestBounds(i, j) && Map[i][j]) b++; }
        int t = ed[b];
        if (t != RIVER) { t |= BULLBIT; if (ERand(1)) t++; }
        Map[x][y] = (uint16_t)t;
    }
}
static void SmoothTrees(void) {
    static const int ed[16] = {0,0,0,34,0,0,36,35,0,32,0,33,30,31,29,37};
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        if ((Map[x][y] & (BURNBIT | BULLBIT)) != (BURNBIT | BULLBIT)) continue;
        int b = 0;
        for (int z = 0; z < 4; z++) { b <<= 1; int i = x + ndx[z], j = y + ndy[z]; if (TestBounds(i, j) && (Map[i][j] & BURNBIT)) b++; }
        int t = ed[b];
        if (t) { if (t != WOODS && ((x + y) & 1)) t -= 8; t |= BURNBIT | BULLBIT; }
        Map[x][y] = (uint16_t)t;
    }
}
static void TreeSplash(int x, int y) {
    int n = ERand(150) + 50;
    MapX = x; MapY = y;
    for (int i = 0; i < n; i++) {
        MoveMap(ERand(7));
        if (!TestBounds(MapX, MapY)) return;
        if (!Map[MapX][MapY]) Map[MapX][MapY] = WOODS | BURNBIT | BULLBIT;
    }
}
static void DoTrees(void) {
    int n = ERand(100) + 50;
    for (int i = 0; i < n; i++) { int x = ERand(119), y = ERand(99); TreeSplash(x, y); }
    SmoothTrees(); SmoothTrees();
}
static void MakeIsland(void) {
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) Map[x][y] = x >= 5 && x < 115 && y >= 5 && y < 95 ? DIRT : RIVER;
    for (int x = 0; x < 115; x += 2) {
        MapX = x;
        MapY = EGRand(18); BRivPlop();
        MapY = 90 - EGRand(18); BRivPlop();
        MapY = 0; SRivPlop();
        MapY = 94; SRivPlop();
    }
    for (int y = 0; y < 95; y += 2) {
        MapY = y;
        MapX = EGRand(18); BRivPlop();
        MapX = 110 - EGRand(18); BRivPlop();
        MapX = 0; SRivPlop();
        MapX = 114; SRivPlop();
    }
    SmoothRiver(); DoTrees();
}
void GenerateMap(uint16_t seed) {
    erand_seed(seed);
    if (!ERand(10)) { MakeIsland(); return; }
    memset(Map, 0, sizeof Map);
    StartX = MapX = ERand(40) + 40; StartY = MapY = ERand(33) + 33;
    DoRivers(); MakeLakes(); SmoothRiver(); DoTrees();
}

/* ---- Classic's terrain editor (tools-budget-terrain.md section 10) ---- */
static uint16_t undo[ED_UNDO][WX][WY];
static int undoN;
static void keep(void) {
    if (undoN == ED_UNDO) { memmove(undo[0], undo[1], sizeof undo - sizeof undo[0]); undoN--; }
    memcpy(undo[undoN++], Map, sizeof Map);
}
void ed_begin(void) { undoN = 0; }
bool ed_undo(void) {
    if (!undoN) return false;
    memcpy(Map, undo[--undoN], sizeof Map);
    return true;
}
bool ed_paint(int x, int y, int tile) {
    if (!TestBounds(x, y) || Map[x][y] == tile) return false;
    keep();
    Map[x][y] = (uint16_t)tile;
    return true;
}
static int kind(int t) { t &= LOMASK; return !t ? 0 : t <= 20 ? 1 : t <= WOODS ? 2 : 3; }
void ed_fill(int x, int y, int tile) {
    static uint16_t stack[WX * WY];
    int n = 0;
    if (!TestBounds(x, y)) return;
    int from = kind(Map[x][y]);
    if (from == 3) { ed_paint(x, y, tile); return; }
    if (from == kind(tile)) return;                     /* filling water with water or trees with trees does nothing */
    keep();
    stack[n++] = (uint16_t)(x * WY + y);
    Map[x][y] = (uint16_t)tile;
    while (n) {
        int at = stack[--n];
        for (int z = 0; z < 4; z++) {
            int i = at / WY + ndx[z], j = at % WY + ndy[z];
            if (!TestBounds(i, j) || kind(Map[i][j]) != from) continue;
            Map[i][j] = (uint16_t)tile;
            stack[n++] = (uint16_t)(i * WY + j);
        }
    }
}
/* Classic's own smoothing (006c:241c and 24ec): it goes by tile number, not by flags. */
static void smooth_kind(bool trees) {
    static const int redge[16] = {13,13,17,15,5,2,19,17,9,11,2,13,7,9,5,2}, tedge[16] = {0,0,0,34,0,0,36,35,0,32,0,33,30,31,29,37};
    int lo = trees ? 21 : 1, hi = trees ? WOODS : 3, nlo = trees ? 21 : 1, nhi = trees ? WOODS : 20;
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        int t = Map[x][y] & LOMASK, b = 0;
        if (t < lo || t > hi) continue;
        for (int z = 0; z < 4; z++) {
            int i = x + ndx[z], j = y + ndy[z];
            b <<= 1;
            if (TestBounds(i, j) && (Map[i][j] & LOMASK) >= nlo && (Map[i][j] & LOMASK) <= nhi) b++;
        }
        if (trees) {
            t = tedge[b];
            if (t) { if (t != WOODS && ((x + y) & 1)) t -= 8; t |= BURNBIT | BULLBIT; }
        } else {
            t = redge[b];
            if (t != RIVER) { if (ERand(1)) t++; t |= BULLBIT; }
        }
        Map[x][y] = (uint16_t)t;
    }
}
void ed_smooth(bool rivers, bool trees) {
    keep();
    for (int i = 0; i < 2; i++) if (rivers) smooth_kind(false);
    for (int i = 0; i < 2; i++) if (trees) smooth_kind(true);
}
void ed_clear(void) { keep(); memset(Map, 0, sizeof Map); }
void ed_clear_unnatural(void) {
    keep();
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) if (kind(Map[x][y]) == 3) Map[x][y] = DIRT;
}
void ed_random(uint16_t seed) { keep(); GenerateMap(seed); }
void ed_island(uint16_t seed) { keep(); erand_seed(seed); MakeIsland(); }
