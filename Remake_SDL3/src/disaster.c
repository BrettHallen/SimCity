/* Roads, rails, fire, flood and disasters (simulation.md 4, sprites-disasters.md 9). */
#include "sim.h"
#include <stdlib.h>
static const int D4x[4] = {0, 1, 0, -1}, D4y[4] = {-1, 0, 1, 0};
static uint16_t fire_tile(int r) { return (uint16_t)((Rand(r) + FIRE) | ANIMBIT); }
static uint16_t rubble(void) { return (uint16_t)((Rand(3) + RUBBLE) | BULLBIT); }

void FireZone(int x0, int y0, int ch) {
    int16_t *r = &RateOGMem[x0 >> 3][y0 >> 3];
    *r = (int16_t)(*r - 20);
    ch &= LOMASK;
    int n = ch < PORTBASE ? 2 : ch == AIRPORT ? 5 : 4;
    for (int x = -1; x < n; x++) for (int y = -1; y < n; y++)
        if (TestBounds(x0 + x, y0 + y) && (Map[x0 + x][y0 + y] & LOMASK) >= ROADBASE) Map[x0 + x][y0 + y] |= BULLBIT;
}
void DoFire(void) {
    static const int dx[4] = {-1, 0, 1, 0}, dy[4] = {0, -1, 0, 1};
    for (int i = 0; i < 4; i++) {
        if (Rand(8)) continue;
        int x = SMapX + dx[i], y = SMapY + dy[i];
        if (!TestBounds(x, y)) continue;
        int c = Map[x][y];
        if (!(c & BURNBIT)) continue;
        if (c & ZONEBIT) { FireZone(x, y, c); if ((c & LOMASK) > 625) MakeExplosion(x * 16, y * 16); }
        Map[x][y] = fire_tile(3);
    }
    int f = FireRate[SMapX >> 3][SMapY >> 3], rate = !f ? 10 : f > 100 ? 1 : f > 20 ? 2 : 3;
    if (!Rand(rate)) Map[SMapX][SMapY] = rubble();
}
void DoFlood(void) {
    if (!FloodCnt) { if (!(Rand16() & 7)) Map[SMapX][SMapY] = DIRT; return; }
    FloodCnt--;
    for (int i = 0; i < 4; i++) {
        if (Rand16() & 7) continue;
        int x = SMapX + D4x[i], y = SMapY + D4y[i];
        if (!TestBounds(x, y)) continue;
        int c = Map[x][y], t = c & LOMASK;
        if (!(c & BURNBIT) && c && !(t >= 43 && t < FLOOD)) continue;
        if (c & ZONEBIT) FireZone(x, y, c);
        Map[x][y] = (uint16_t)((Rand(3) + FLOOD) | ANIMBIT);
    }
}
void DoRadTile(void) { if (!Rand(4000)) Map[SMapX][SMapY] = DIRT; }

static bool bridge(void) {
    static const int hx[7] = {-2, 2, -2, -1, 0, 1, 2}, hy[7] = {-1, -1, 0, 0, 0, 0, 0};
    static const int hopen[7] = {829, 831, 828, 2, 79, 2, 830}, hshut[7] = {2, 2, 4160, 4160, 4160, 4160, 4160};
    static const int vx[7] = {0, 1, 0, 0, 0, 0, 1}, vy[7] = {-2, -2, -1, 0, 1, 2, 2};
    static const int vopen[7] = {948, 949, 2, 95, 2, 950, 951}, vshut[7] = {4161, 2, 4161, 4161, 4161, 4161, 2};
    if (CChr9 == 95 || CChr9 == 79) {                   /* open: close it once the ship is gone */
        bool v = CChr9 == 95;
        if ((Rand16() & 3) || GetBoatDis() <= 340) return true;
        for (int z = 0; z < 7; z++) {
            int x = SMapX + (v ? vx : hx)[z], y = SMapY + (v ? vy : hy)[z];
            if (TestBounds(x, y) && Map[x][y] == (v ? vopen : hopen)[z]) Map[x][y] = (uint16_t)(v ? vshut : hshut)[z];
        }
        return true;
    }
    if (GetBoatDis() >= 300 && (Rand16() & 7)) return false;
    bool v = CChr9 & 1;
    if (v ? (SMapX >= WX - 1 || Map[SMapX + 1][SMapY] != CHANNEL) : (!SMapY || Map[SMapX][SMapY - 1] != CHANNEL)) return false;
    for (int z = 0; z < 7; z++) {
        int x = SMapX + (v ? vx : hx)[z], y = SMapY + (v ? vy : hy)[z];
        if (!TestBounds(x, y)) continue;
        int16_t m = (int16_t)Map[x][y];
        if (m == CHANNEL || m % 16 == (v ? vshut : hshut)[z] % 16) Map[x][y] = (uint16_t)(v ? vopen : hopen)[z];
    }
    return true;
}
void DoRoad(void) {
    static const int den[3] = {64, 80, 144};
    RoadTotal++;
    if (RoadEffect < 30 && !(Rand16() & 511) && !(CChr & CONDBIT) && RoadEffect < (Rand16() & 63)) {
        Map[SMapX][SMapY] = (CChr9 & 15) < 2 || (CChr9 & 15) == 15 ? RIVER : rubble();
        return;
    }
    if (!(CChr & BURNBIT)) { RoadTotal += 4; if (bridge()) return; }
    int now = CChr9 < 80 ? 0 : CChr9 < 144 ? 1 : (RoadTotal++, 2);
    int want = TrfDensity[SMapX >> 1][SMapY >> 1] >> 6;
    if (want > 1) want--;
    if (now == want) return;
    int t = (CChr9 - ROADBASE) % 16 + den[want] + (CChr & 0xF400);
    if (want) t += ANIMBIT;
    Map[SMapX][SMapY] = (uint16_t)t;
}
void DoRail(void) {
    RailTotal++;
    if (!SpFrame[SP_TRAIN]) GenTrain(SMapX, SMapY);
    if (RoadEffect < 30 && !(Rand16() & 511) && !(CChr & CONDBIT) && RoadEffect < (Rand16() & 31))
        Map[SMapX][SMapY] = CChr9 < 226 ? RIVER : rubble();
}

static bool is_bridge(int t) { return t == 208 || t == 209 || t == 224 || t == 225 || t == 79 || t == 95; }
void Destroy(int px, int py) {
    int x = px / 16, y = py / 16;
    if (!TestBounds(x, y)) return;
    int c = Map[x][y], t = c & LOMASK;
    if (t < 21) return;
    if (!(c & BURNBIT)) { if (t >= 64 && t < 101) Map[x][y] = RIVER; return; }
    if (c & ZONEBIT) { FireZone(x, y, c); if (t > 265) MakeExplosion(px, py); }
    Map[x][y] = is_bridge(t) ? RIVER : 0x1B5C;
}

void DoMeltdown(int x0, int y0) {
    SpFrame[SP_EXPLOSION] = 1; SpX[SP_EXPLOSION] = (int16_t)(x0 * 16 - 48); SpY[SP_EXPLOSION] = (int16_t)(y0 * 16);
    for (int x = x0 - 1; x < x0 + 3; x++) for (int y = y0 - 1; y < y0 + 3; y++) {
        uint16_t f = fire_tile(3);
        if (TestBounds(x, y)) Map[x][y] = f;
    }
    for (int i = 0; i < 200; i++) {
        int x = Rand(40) + x0 - 20, y = Rand(30) + y0 - 15;
        if (x < 0 || x >= 118 || y < 0 || y >= 98) continue;
        int t = Map[x][y];
        if (!(t & ZONEBIT) && ((t & BURNBIT) || !t)) Map[x][y] = RADTILE;
    }
    CrashX = x0; CrashY = y0;
    SendMesForce(-43);
}
static void MakeMeltdown(void) {
    for (int x = 0; x < 119; x++) for (int y = 0; y < 99; y++) if ((Map[x][y] & LOMASK) == NUCLEAR) { DoMeltdown(x, y); return; }
}
static void MakeEarthquake(void) {
    QuakeShake = true;
    SendMes(23);
    CrashX = CCx; CrashY = CCy;
    int n = Rand(700) + 300;
    for (int i = 0; i < n; i++) {
        int x = Rand(119), y = Rand(99), c = Map[x][y], t = c & LOMASK;
        if (t < 240 || t > 826 || (c & ZONEBIT)) continue;
        Map[x][y] = i & 3 ? rubble() : fire_tile(7);
    }
    SendMes(23);
}
static void set_fire(bool menu) {
    for (int i = 0; i < (menu ? 40 : 20); i++) {
        int x = Rand(119), y = Rand(99), c = Map[x][y], t = c & LOMASK;
        if ((c & ZONEBIT) || t >= 826) continue;
        if (menu ? (!(c & BURNBIT) || t <= 21) : t <= 249) continue;
        Map[x][y] = fire_tile(7);
        SendMesAt(20, x, y);
        return;
    }
}
static void MakeFlood(void) {
    for (int i = 0; i < 300; i++) {
        int x = Rand(119), y = Rand(99), t = Map[x][y] & LOMASK;
        if (t <= 4 || t >= 21) continue;
        for (int d = 0; d < 4; d++) {
            int xx = x + D4x[d], yy = y + D4y[d];
            if (!TestBounds(xx, yy)) continue;
            int c = Map[xx][yy];
            if (c && (c & (BULLBIT | BURNBIT)) != (BULLBIT | BURNBIT)) continue;
            Map[xx][yy] = 0x830;
            FloodCnt = 30;
            SendMesAt(42, x, y);
            return;
        }
    }
}

/* Hamburg drops four bombs, each waiting for the previous explosion to finish. */
static int bombs, bombX, bombY;
static bool drop_bombs(void) {
    while (bombs) {
        if (SpFrame[SP_EXPLOSION]) return false;
        bombs--;
        int x = Rand(15) + bombX - 7, y = Rand(10) + bombY - 5;
        if (TestBounds(x, y)) MakeExplosion(x * 16, y * 16);
    }
    return true;
}
static void rest(void) {
    static const int chance[3] = {480, 240, 60};
    if (!DisastersOn) return;
    if (MenuDisaster) {
        int m = MenuDisaster;
        if (m & 0x02) set_fire(true);
        if (m & 0x04) MakeFlood();
        if (m & 0x08) MakeAirCrash();
        if (m & 0x10) MakeTornado();
        if (m & 0x20) MakeEarthquake();
        if (m & 0x40) MakeMonster();
        MenuDisaster = 0;
        return;
    }
    if (Rand(chance[GameLevel])) return;
    switch (Rand(63) >> 3) {
    case 0: case 1: set_fire(false); break;
    case 2: case 3: MakeFlood(); break;
    case 4: case 7: if (PolluteAverage > 80) MakeMonster(); break;
    case 5: MakeTornado(); break;
    case 6: MakeEarthquake(); break;
    }
}
static void scenario_tail(void) { if (DisasterWait) DisasterWait--; else DisasterEvent = 0; }
bool DoDisasters(void) {
    if (QuakeCounter >= 5) { MakeEarthquake(); QuakeCounter = 0; }
    if (DisasterEvent) {
        switch (DisasterEvent) {
        case 2: if (DisasterWait == 1) MakeEarthquake(); break;
        case 3:
            bombX = Rand(100) + 10; bombY = Rand(90) + 5; bombs = 4;
            return DoDisastersResume();
        case 5: if (DisasterWait == 1) MakeMonster(); break;
        case 7: if (DisasterWait == 1) MakeMeltdown(); break;
        case 8: if (!(DisasterWait % 24)) MakeFlood(); break;
        }
        scenario_tail();
    }
    rest();
    return true;
}
bool DoDisastersResume(void) {
    if (!drop_bombs()) return false;
    scenario_tail();
    rest();
    return true;
}
