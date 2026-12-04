/* Traffic (simulation.md section 6). */
#include "sim.h"
static int stackX[32], stackY[32], stackN, ldir;

static bool RoadTest(int t) { t &= LOMASK; return t >= ROADBASE && t <= 238 && !(t >= POWERBASE && t < RAILBASE); }
bool FindPRoad(void) {
    static const int px[12] = {-1, 0, 1, 2, 2, 2, 1, 0, -1, -2, -2, -2}, py[12] = {-2, -2, -2, -1, 0, 1, 2, 2, 2, 1, 0, -1};
    for (int i = 0; i < 12; i++) {
        int x = SMapX + px[i], y = SMapY + py[i];
        if (TestBounds(x, y) && RoadTest(Map[x][y])) { SMapX = x; SMapY = y; return true; }
    }
    return false;
}
static int GetFromMap(int dir) {
    switch (dir) {
    case 0: return SMapY > 0 ? Map[SMapX][SMapY - 1] & LOMASK : 0;
    case 1: return SMapX < WX - 1 ? Map[SMapX + 1][SMapY] & LOMASK : 0;
    case 2: return SMapY < WY - 1 ? Map[SMapX][SMapY + 1] & LOMASK : 0;
    default: return SMapX > 0 ? Map[SMapX - 1][SMapY] & LOMASK : 0;
    }
}
static bool TryGo(int z) {
    int r = Rand(3);
    for (int i = r; i < r + 4; i++) {
        int d = i & 3;
        if (d == ldir || !RoadTest(GetFromMap(d))) continue;
        switch (d) { case 0: SMapY--; break; case 1: SMapX++; break; case 2: SMapY++; break; default: SMapX--; }
        ldir = (d + 2) & 3;
        if ((z & 1) && stackN < 31) { stackN++; stackX[stackN] = SMapX; stackY[stackN] = SMapY; }
        return true;
    }
    return false;
}
static bool DriveDone(int src) {
    static const int lo[3] = {423, 249, 249}, hi[3] = {816, 698, 423};
    for (int d = 0; d < 4; d++) { int t = GetFromMap(d); if (t >= lo[src] && t <= hi[src]) return true; }
    return false;
}
static bool TryDrive(int src) {
    ldir = 5;
    for (int z = 0; z < 30; z++) {
        if (TryGo(z)) { if (DriveDone(src)) return true; }
        else if (stackN) { stackN--; z += 3; }
        else return false;
    }
    return false;
}
static void SetTrafMem(void) {
    for (int n = stackN; n > 0; n--) {
        SMapX = stackX[stackN]; SMapY = stackY[stackN]; stackN--;
        if (!TestBounds(SMapX, SMapY)) return;
        int t = Map[SMapX][SMapY] & LOMASK;
        if (t < ROADBASE || t >= POWERBASE) continue;
        int d = TrfDensity[SMapX >> 1][SMapY >> 1] + 50;
        if (d > 240) { d = 240; TrafMaxX = SMapX << 4; TrafMaxY = SMapY << 4; }
        TrfDensity[SMapX >> 1][SMapY >> 1] = (uint8_t)d;
    }
}
int MakeTraf(int src) {
    int x = SMapX, y = SMapY, r;
    stackN = 0;
    if (!FindPRoad()) return -1;
    r = TryDrive(src);
    if (r) SetTrafMem();
    SMapX = x; SMapY = y;
    return r;
}
void DecTrafficMem(void) {
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) {
        uint8_t *p = &TrfDensity[x][y];
        *p = (uint8_t)(*p > 200 ? *p - 34 : *p > 24 ? *p - 24 : 0);
    }
}
