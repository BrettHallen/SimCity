/* Overlay scans (simulation.md section 8). */
#include "sim.h"
#include <stdlib.h>
#include <string.h>
static uint8_t tem[HX][HY], tem2[HX][HY], Qtem[QX][QY];

static void smooth(uint8_t s[HX][HY], uint8_t d[HX][HY]) {
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) {
        unsigned z = s[x][y];
        if (x > 0) z += s[x - 1][y];
        if (x < HX - 1) z += s[x + 1][y];
        if (y > 0) z += s[x][y - 1];
        if (y < HY - 1) z += s[x][y + 1];
        d[x][y] = (uint8_t)(z >> 2);                   /* no cap: wraps like the original */
    }
}
static void smooth_st(int16_t m[SX][SY]) {
    int16_t t[SX][SY];
    for (int x = 0; x < SX; x++) for (int y = 0; y < SY; y++) {
        int e = 0;
        if (x) e += m[x - 1][y];
        if (x < SX - 1) e += m[x + 1][y];
        if (y) e += m[x][y - 1];
        if (y < SY - 1) e += m[x][y + 1];
        t[x][y] = (int16_t)(((int16_t)(m[x][y] + ((int16_t)e >> 2))) >> 1);
    }
    memcpy(m, t, sizeof t);
}
void FireAnalysis(void) {
    for (int i = 0; i < 3; i++) smooth_st(FireStMap);
    memcpy(FireRate, FireStMap, sizeof FireRate);
}
static int GetPDen(int t) {
    if (t == FREEZ) return DoFreePop();
    if (t < COMBASE) return RZPop(t);
    if (t < INDBASE) return CZPop(t) << 3;
    if (t < PORTBASE) return IZPop(t) << 3;
    return 0;
}
static void DistIntMarket(void) {
    for (int x = 0; x < SX; x++) for (int y = 0; y < SY; y++) {
        int m = ResPop / 300; if (m > 30) m = 30;
        int z = (15 - abs(CCx - x)) * m;               /* BUG kept: block x against tile CCx, y ignored */
        ComRate[x][y] = (int16_t)(z > 500 ? 500 : z);
    }
}
void PopDenScan(void) {
    long xt = 0, yt = 0, n = 0;
    memset(tem, 0, sizeof tem);
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        if (!(Map[x][y] & ZONEBIT)) continue;
        SMapX = x; SMapY = y;
        int z = GetPDen(Map[x][y] & LOMASK) * 8;
        tem[x >> 1][y >> 1] = (uint8_t)(z > 254 ? 254 : z);
        xt += x; yt += y; n++;
    }
    smooth(tem, tem2); smooth(tem2, tem); smooth(tem, tem2);
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) PopDensity[x][y] = (uint8_t)(tem2[x][y] << 1);
    DistIntMarket();                                   /* uses the previous city centre */
    CCx = n ? (int)(xt / n) : 60; CCy = n ? (int)(yt / n) : 50;
    CCx2 = CCx >> 1; CCy2 = CCy >> 1;
}
static int GetPValue(int t) {
    if (t < POWERBASE) return t >= 144 ? 25 : t >= 80 ? 10 : t >= ROADBASE ? 0 : t >= FIRE ? 60 : t >= RADTILE ? -40 : 0;
    if (t < 621) return 0;
    if (t < PORTBASE) return 50;
    return t < 761 ? 60 : 0;
}
static int GetDisCC(int x, int y) { int d = abs(x - CCx2) + abs(y - CCy2); return d > 32 ? 32 : d; }
void PTLScan(void) {
    long lvt = 0, pt = 0; int lvn = 0, pn = 0, pmax = 0;
    memset(Qtem, 0, sizeof Qtem);
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) {
        int pl = 0, dev = 0;
        for (int mx = x * 2; mx <= x * 2 + 1; mx++) for (int my = y * 2; my <= y * 2 + 1; my++) {
            int t = Map[mx][my] & LOMASK;
            if (!t) continue;
            if (t < RUBBLE) { Qtem[x >> 1][y >> 1] = (uint8_t)(Qtem[x >> 1][y >> 1] + 15); continue; }
            pl += GetPValue(t);
            if (t >= ROADBASE) dev++;
        }
        if (pl < 0) pl = 250;
        tem[x][y] = (uint8_t)pl;                       /* no cap at 255 */
        if (dev) {
            int d = (34 - GetDisCC(x, y)) * 4 + TerrainMem[x >> 1][y >> 1] - PollutionMem[x][y];
            if (CrimeMem[x][y] > 190) d -= 20;
            d = d > 250 ? 250 : d < 1 ? 1 : d;
            LandValueMem[x][y] = (uint8_t)d;
            lvt += d; lvn++;
        } else LandValueMem[x][y] = 0;
    }
    LVAverage = lvn ? (int)(lvt / lvn) : 0;
    smooth(tem, tem2); smooth(tem2, tem);
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) {
        int z = tem[x][y];
        PollutionMem[x][y] = (uint8_t)z;
        if (!z) continue;
        pn++; pt += z;
        if (z > pmax) { pmax = z; PolMaxX = x << 1; PolMaxY = y << 1; }
    }
    PolluteAverage = pn ? (int)(pt / pn) : 0;
    for (int x = 0; x < QX; x++) for (int y = 0; y < QY; y++) {
        int z = 0;
        if (x > 0) z += Qtem[x - 1][y];
        if (x < QX - 1) z += Qtem[x + 1][y];
        if (y > 0) z += Qtem[x][y - 1];
        if (y < QY - 1) z += Qtem[x][y + 1];
        TerrainMem[x][y] = (uint8_t)((Qtem[x][y] + (z >> 2)) >> 1);
    }
}
void CrimeScan(void) {
    long tot = 0; int n = 0;
    for (int i = 0; i < 3; i++) smooth_st(PoliceMap);
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) {
        int z = LandValueMem[x][y];
        if (!z) { CrimeMem[x][y] = 0; continue; }
        n++;
        z = 128 - z + PopDensity[x][y];
        if (z > 300) z = 300;
        z -= PoliceMap[x >> 2][y >> 2];
        z = z > 250 ? 250 : z < 0 ? 0 : z;
        CrimeMem[x][y] = (uint8_t)z;
        tot += z;
    }
    CrimeAverage = n ? (int)(tot / n) : 0;
    memcpy(PoliceMapEffect, PoliceMap, sizeof PoliceMapEffect);
}
