/* Zones, power (simulation.md sections 5 and 7). */
#include "sim.h"
#include <string.h>
#include <stdlib.h>

/* ---------------- power ---------------- */
int TestCurPower(void) {
    if (CChr9 == NUCLEAR || CChr9 == POWERPLANT) return 1;
    int w = (SMapX >> 4) + (SMapY << 3);
    return w < 800 && (PowerMap[w] & (1u << (SMapX & 15)));
}
/* BUG kept: the bit index is x % 15, where every other user has x & 15. */
int TestPowerBit(int x, int y) {
    int w = (x >> 4) + (y << 3);
    return w >= 0 && w < 800 && (PowerMap[w] & (1u << (x % 15))) ? PWRBIT : 0;
}
void PushPowerStack(void) {
    if (PowerStackN >= 2998) return;
    PowerStackN++;
    PowerStackX[PowerStackN] = (uint8_t)SMapX;
    PowerStackY[PowerStackN] = (uint8_t)SMapY;
}
static bool step(int dir) {
    switch (dir) {
    case 0: if (SMapY > 0) { SMapY--; return true; } break;
    case 1: if (SMapX < WX - 1) { SMapX++; return true; } break;
    case 2: if (SMapY < WY - 1) { SMapY++; return true; } break;
    case 3: if (SMapX > 0) { SMapX--; return true; } break;
    }
    return false;
}
void DoPowerScan(void) {
    memset(PowerMap, 0, sizeof PowerMap);
    MaxPower = NuclearPop * 2000 + CoalPop * 700;
    NumPower = 0;
    while (PowerStackN) {
        SMapX = PowerStackX[PowerStackN];
        SMapY = PowerStackY[PowerStackN];
        PowerStackN--;
        int adir = 4, con;
        do {
            if (++NumPower > MaxPower) { SendMes(40); return; }
            if (step(adir)) PowerMap[(SMapX >> 4) + (SMapY << 3)] |= (uint16_t)(1u << (SMapX & 15));
            con = 0;
            for (int dir = 0; dir < 4 && con < 2; dir++) {
                if (!step(dir)) continue;
                bool p = PowerMap[(SMapX >> 4) + (SMapY << 3)] & (1u << (SMapX & 15));
                if (!p && (Map[SMapX][SMapY] & CONDBIT)) { con++; adir = dir; }
                step(dir ^ 2);
            }
            if (con > 1) PushPowerStack();
        } while (con);
    }
}
int SetZPower(void) {
    int p = TestCurPower();
    Map[SMapX][SMapY] = (uint16_t)(p ? CChr | PWRBIT : CChr & ~PWRBIT);
    return p != 0;
}
void DoAllZonePower(void) {
    for (SMapX = 0; SMapX < WX; SMapX++) for (SMapY = 0; SMapY < WY; SMapY++) {
        uint16_t t = Map[SMapX][SMapY];
        if (t & ZONEBIT) { CChr = t; SetZPower(); }       /* CChr9 is left stale, as in the original */
    }
}

/* ---------------- placing zones ---------------- */
static void IncROG(int amount) { int16_t *r = &RateOGMem[SMapX >> 3][SMapY >> 3]; *r = (int16_t)(*r + amount * 4); }

static void ZonePlop(int base) {
    for (int i = 0; i < 9; i++) {
        int x = SMapX + i % 3 - 1, y = SMapY + i / 3 - 1;
        if (!TestBounds(x, y)) return;
        int t = Map[x][y] & LOMASK;
        if (t >= FLOOD && t < ROADBASE) return;
    }
    for (int i = 0; i < 9; i++) {
        int x = SMapX + i % 3 - 1, y = SMapY + i / 3 - 1;
        Map[x][y] = (uint16_t)((base + i + BURNBIT + CONDBIT) | TestPowerBit(x, y));
    }
    CChr = Map[SMapX][SMapY];
    SetZPower();
    Map[SMapX][SMapY] |= ZONEBIT | BULLBIT;
}
static void ResPlop(int den, int value) { ZonePlop((value * 4 + den) * 9 + 261); }
static void ComPlop(int den, int value) { ZonePlop((value * 5 + den) * 9 + 432); }
static void IndPlop(int den, int value) { ZonePlop((value * 4 + den) * 9 + 621); }

int RZPop(int t) { return ((t - 265) / 9 % 4) * 8 + 16; }
int CZPop(int t) { return t == 427 ? 0 : (t - 436) / 9 % 5 + 1; }
int IZPop(int t) { return t == 616 ? 0 : (t - 625) / 9 % 4 + 1; }
int DoFreePop(void) {
    int n = 0;
    for (int x = SMapX - 1; x <= SMapX + 1; x++) for (int y = SMapY - 1; y <= SMapY + 1; y++) {
        if (!TestBounds(x, y)) continue;
        int t = Map[x][y] & LOMASK;
        if (t >= 249 && t <= 260) n++;
    }
    return n;
}
static int GetCRVal(void) {
    int v = LandValueMem[SMapX >> 1][SMapY >> 1] - PollutionMem[SMapX >> 1][SMapY >> 1];
    return v < 30 ? 0 : v < 80 ? 1 : v < 150 ? 2 : 3;
}
static int EvalLot(int x, int y) {
    static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
    if (!TestBounds(x, y)) return -1;
    int t = Map[x][y] & LOMASK, score = 1;
    if (t && (t < RESBASE || t > RESBASE + 8)) return -1;
    for (int z = 0; z < 4; z++) {
        int xx = x + dx[z], yy = y + dy[z];
        if (TestBounds(xx, yy) && Map[xx][yy] && (Map[xx][yy] & LOMASK) < 207) score++;
    }
    return score;
}
static void BuildHouse(int value) {
    static const int zx[9] = {0, -1, 0, 1, -1, 1, -1, 0, 1}, zy[9] = {0, -1, -1, -1, 0, 0, 1, 1, 1};
    int best = 0, loc = 0;
    for (int z = 1; z < 9; z++) {
        int s = EvalLot(SMapX + zx[z], SMapY + zy[z]);
        if (!s) continue;
        if (s > best) { best = s; loc = z; }
        if (s == best && !Rand(7)) loc = z;
    }
    if (!loc) return;
    int x = SMapX + zx[loc], y = SMapY + zy[loc];
    int p = TestPowerBit(x, y);
    Map[x][y] = (uint16_t)((0x70F9 + value * 3 + Rand(2)) | p);
}
static void DoResIn(int pop, int value) {
    if (PollutionMem[SMapX >> 1][SMapY >> 1] > 128) return;
    if (CChr9 == FREEZ) {
        if (pop < 8) { BuildHouse(value); IncROG(1); }
        else if (PopDensity[SMapX >> 1][SMapY >> 1] > 64) { ResPlop(0, value); IncROG(8); }
    } else if (pop < 40) { ResPlop(pop / 8 - 1, value); IncROG(8); }
}
static void DoResOut(int pop, int value) {
    static const int brdr[9] = {0, 3, 6, 1, 4, 7, 2, 5, 8};
    if (!pop) return;
    if (pop > 16) { ResPlop((pop - 24) / 8, value); IncROG(-8); return; }
    if (pop == 16) {
        IncROG(-8);
        Map[SMapX][SMapY] = (uint16_t)(0x74F4 | TestPowerBit(SMapX, SMapY));
        for (int x = SMapX - 1; x <= SMapX + 1; x++) for (int y = SMapY - 1; y <= SMapY + 1; y++) {
            if (!TestBounds(x, y) || (Map[x][y] & LOMASK) == FREEZ) continue;
            int p = TestPowerBit(x, y);
            Map[x][y] = (uint16_t)((0x70F9 + value + Rand(2)) | p);     /* value is not *3 here (DOS) */
        }
    }
    if (pop < 16) {
        IncROG(-1);
        int z = 0;
        for (int x = SMapX - 1; x <= SMapX + 1; x++) for (int y = SMapY - 1; y <= SMapY + 1; y++, z++) {
            if (!TestBounds(x, y)) continue;
            int t = Map[x][y] & LOMASK;
            if (t >= 249 && t <= 260) { Map[x][y] = (uint16_t)((0x70F0 + brdr[z]) | TestPowerBit(x, y)); return; }
        }
    }
}
static void DoComIn(int pop, int value) {
    if (pop <= LandValueMem[SMapX >> 1][SMapY >> 1] >> 5 && pop < 5) { ComPlop(pop, value); IncROG(8); }
}
static void DoComOut(int pop, int value) {
    if (pop > 1) ComPlop(pop - 2, value); else if (pop == 1) ZonePlop(COMBASE); else return;
    IncROG(-8);
}
static void DoIndIn(int pop, int value) { if (pop < 4) { IndPlop(pop, value); IncROG(8); } }
static void DoIndOut(int pop, int value) {
    if (pop > 1) IndPlop(pop - 2, value); else if (pop == 1) ZonePlop(INDBASE); else return;
    IncROG(-8);
}
/* scores are 16-bit signed compares against a raw random word */
static bool grows(int z)   { return z > -350 && z - 26380 > Rand16(); }
static bool shrinks(int z) { return z < 350 && z + 26380 < Rand16(); }

static void MakeHosp(void) {
    if (NeedHosp > 0) { ZonePlop(HOSPITAL - 4); NeedHosp = 0; }
    else if (NeedChurch > 0) { ZonePlop(CHURCH - 4); NeedChurch = 0; }
}
static void DoResidential(int pwr) {
    ResZPop++;
    int pop = CChr9 == FREEZ ? DoFreePop() : RZPop(CChr9);
    ResPop += pop;
    int traf = pop > Rand(35) ? MakeTraf(0) : 1;
    if (traf == -1) { DoResOut(pop, GetCRVal()); return; }
    if (CChr9 != FREEZ && (Rand16() & 7)) return;
    int v = LandValueMem[SMapX >> 1][SMapY >> 1] - PollutionMem[SMapX >> 1][SMapY >> 1];
    v = v < 0 ? 0 : v * 32;
    if (v > 6000) v = 6000;
    int z = RValve + v - 3000, r = Rand16();
    if (!pwr) z = -500;
    if (z > -350 && z - 26380 > r) {
        if (!pop && !Rand(3)) { MakeHosp(); return; }
        DoResIn(pop, GetCRVal());
    } else if (shrinks(z)) DoResOut(pop, GetCRVal());
}
static void DoCommercial(int pwr) {
    ComZPop++;
    int pop = CZPop(CChr9);
    ComPop += pop;
    int traf = pop > Rand(5) ? MakeTraf(1) : 1;
    if (traf == -1) { DoComOut(pop, GetCRVal()); return; }
    if (Rand16() & 7) return;
    int z = CValve + ComRate[SMapX >> 3][SMapY >> 3];
    if (!pwr) z = -500;
    if (traf && grows(z)) DoComIn(pop, GetCRVal());
    else if (shrinks(z)) DoComOut(pop, GetCRVal());
}
static void SetSmoke(int pwr) {
    static const int on[8] = {1, 0, 1, 1, 0, 0, 1, 1};
    static const int dx1[8] = {-1, 0, 1, 0, 0, 0, 0, 1}, dy1[8] = {-1, 0, -1, -1, 0, 0, -1, -1};
    static const int dx2[8] = {-1, 0, 1, 1, 0, 0, 1, 1}, dy2[8] = {-1, 0, 0, -1, 0, 0, -1, 0};
    static const int an1[8] = {0, 0, 32, 40, 0, 0, 48, 56}, an2[8] = {0, 0, 36, 44, 0, 0, 52, 60};
    static const int st1[8] = {621, 0, 641, 649, 0, 0, 676, 686}, st2[8] = {621, 0, 644, 650, 0, 0, 677, 689};
    if (CChr9 < 625) return;
    int z = (CChr9 - 625) >> 3 & 7;
    if (!on[z]) return;
    int x1 = SMapX + dx1[z], y1 = SMapY + dy1[z], x2 = SMapX + dx2[z], y2 = SMapY + dy2[z];
    if (!TestBounds(x1, y1) || !TestBounds(x2, y2)) return;
    int t = Map[x1][y1] & LOMASK;
    if (pwr) {
        if (t != st1[z]) return;
        Map[x1][y1] = (uint16_t)(0xEB54 + an1[z]);
        Map[x2][y2] = (uint16_t)(0xEB54 + an2[z]);
    } else if (t > st1[z]) {
        Map[x1][y1] = (uint16_t)(0x6000 + st1[z]);
        Map[x2][y2] = (uint16_t)(0x6000 + st2[z]);
    }
}
static void DoIndustrial(int pwr) {
    IndZPop++;
    SetSmoke(pwr);
    int pop = IZPop(CChr9);
    IndPop += pop;
    int traf = pop > Rand(5) ? MakeTraf(2) : 1;
    if (traf == -1) { DoIndOut(pop, Rand(1)); return; }
    if (Rand16() & 7) return;
    int z = pwr ? IValve : -500;
    if (grows(z)) DoIndIn(pop, Rand(1));
    else if (shrinks(z)) DoIndOut(pop, Rand(1));
}
static void DoHospChur(void) {
    if (CChr9 == HOSPITAL) {
        HospPop++;
        if (!(CityTime & 15)) RepairZone(HOSPITAL, 3);
        if (NeedHosp == -1 && !Rand(20)) ZonePlop(RESBASE);
    }
    if (CChr9 == CHURCH) {
        ChurchPop++;
        if (!(CityTime & 15)) RepairZone(CHURCH, 3);
        if (NeedChurch == -1 && !Rand(20)) ZonePlop(RESBASE);
    }
}

/* ---------------- special zones ---------------- */
static void setmap(int x, int y, int v) { if (TestBounds(x, y)) Map[x][y] = (uint16_t)v; }
static void DrawStadium(int z) {
    z -= 5;
    for (int y = SMapY - 1; y < SMapY + 3; y++) for (int x = SMapX - 1; x < SMapX + 3; x++) setmap(x, y, z++ | 0xE000);
    Map[SMapX][SMapY] |= ZONEBIT | PWRBIT;
}
static void station(int effect, int pwr, int16_t map[SX][SY]) {
    int e = pwr ? effect : effect >> 1;
    if (!FindPRoad()) e >>= 1;                 /* moves SMapX/SMapY to the road, as in the original */
    int16_t *m = &map[SMapX >> 3][SMapY >> 3];
    *m = (int16_t)(*m + e);
}
static void DoSPZone(int pwr) {
    static const int meltdown[3] = {30000, 15000, 9000};
    switch (CChr9) {
    case POWERPLANT: {
        static const int dx[4] = {1, 2, 1, 2}, dy[4] = {-1, -1, 0, 0}, sm[4] = {916, 920, 924, 928};
        CoalPop++;
        if (!(CityTime & 15)) RepairZone(POWERPLANT, 4);
        PushPowerStack();
        for (int i = 0; i < 4; i++) setmap(SMapX + dx[i], SMapY + dy[i], sm[i] + 0xC800);
        break; }
    case NUCLEAR:
        if (!Rand(meltdown[GameLevel]) && DisastersOn) { DoMeltdown(SMapX, SMapY); return; }
        NuclearPop++;
        if (!(CityTime & 7)) RepairZone(NUCLEAR, 4);
        PushPowerStack();
        setmap(SMapX, SMapY + 1, 0xCBB8);
        break;
    case FIRESTATION:
        FireStPop++;
        if (!(CityTime & 7)) RepairZone(FIRESTATION, 3);
        station(FireEffect, pwr, FireStMap);
        break;
    case POLICESTATION:
        PolicePop++;
        if (!(CityTime & 7)) RepairZone(POLICESTATION, 3);
        station(PoliceEffect, pwr, PoliceMap);
        break;
    case STADIUM:
        StadiumPop++;
        if (!(CityTime & 15)) RepairZone(STADIUM, 4);
        if (pwr && !(CityTime & 31)) {
            DrawStadium(FULLSTADIUM);
            setmap(SMapX + 1, SMapY, 0x8BA4);
            setmap(SMapX + 1, SMapY + 1, 0x8BAC);
        }
        break;
    case FULLSTADIUM:
        StadiumPop++;
        if (!(CityTime & 7)) DrawStadium(STADIUM);
        break;
    case AIRPORT:
        APortPop++;
        if (!(CityTime & 7)) RepairZone(AIRPORT, 6);
        if (TestBounds(SMapX + 1, SMapY - 1)) {
            uint16_t *r = &Map[SMapX + 1][SMapY - 1];
            if (!pwr) *r = 0x62C7; else if ((*r & LOMASK) == 711) *r = 0xEB40;
        }
        if (pwr) {
            if (!Rand(5)) GeneratePlane(SMapX, SMapY);
            else if (!Rand(12)) GenerateCopter(SMapX, SMapY);
        }
        break;
    case PORT:
        PortPop++;
        if (!(CityTime & 7)) RepairZone(PORT, 4);
        if (!SpFrame[SP_SHIP] && pwr) GenerateShip();
        break;
    }
}
void DoZone(void) {
    ZoneCnt++;
    int pwr = SetZPower();
    if (pwr) PwrdZoneCnt++;
    if (CChr9 > PORTBASE) DoSPZone(pwr);
    else if (CChr9 < HOSPITAL) DoResidential(pwr);
    else if (CChr9 < COMBASE) DoHospChur();
    else if (CChr9 < INDBASE) DoCommercial(pwr);
    else DoIndustrial(pwr);
}
