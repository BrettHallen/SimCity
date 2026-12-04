/* Moving objects (sprites-disasters.md sections 1-8). Positions are in 16-pixel-tile map pixels. */
#include "sim.h"
#include <stdlib.h>
#include <string.h>
int16_t SpFrame[SP_COUNT], SpX[SP_COUNT], SpY[SP_COUNT];
static unsigned cycle;
static int dist;                                    /* GlobalSpriteDist: shared by all, as in the original */
static int trainDir, shipDir, shipNewDir, shipCount, shipSound;
static int copLife, copReport, copHomeX, copHomeY, planeX, planeY;
static int monCount, monX, monY, monHomeX, monHomeY, monRoar, monStep, torCount;
static bool monReturned;
bool Train8;

void ClearSprites(void) { memset(SpFrame, 0, sizeof SpFrame); }
static bool at(int i, int f, int x, int y) { SpFrame[i] = (int16_t)f; SpX[i] = (int16_t)x; SpY[i] = (int16_t)y; return true; }
static void move(int i, int dx, int dy) { SpX[i] = (int16_t)(SpX[i] + dx); SpY[i] = (int16_t)(SpY[i] + dy); }
static int tile_at(int px, int py) { int x = px / 16, y = py / 16; return TestBounds(x, y) ? Map[x][y] & LOMASK : -1; }
static int get_dir(int x, int y, int tx, int ty) {
    static const int tab[13] = {0, 3, 2, 1, 3, 4, 5, 7, 6, 5, 7, 8, 1};
    int dx = tx - x, dy = ty - y, z = dx < 0 ? (dy < 0 ? 11 : 8) : (dy < 0 ? 2 : 5);
    dx = abs(dx); dy = abs(dy);
    dist = dx + dy;
    if (dx * 2 < dy) z++;
    else if (dy * 2 < dy) z--;                      /* BUG kept: never true */
    return tab[z < 0 || z > 12 ? 0 : z];
}
static int turn_to(int p, int d) {
    if (p == d) return p;
    if (p < d) { if (d - p < 4) p++; else p--; } else { if (p - d < 4) p--; else p++; }
    return p > 8 ? 1 : p < 1 ? 8 : p;
}
static bool collide(int a, int b) { return SpFrame[a] && SpFrame[b] && abs(SpX[a] - SpX[b]) + abs(SpY[a] - SpY[b]) < 30; }

void MakeExplosion(int px, int py) { at(SP_EXPLOSION, 1, px, py); }
void CrashSprite(int i) {
    SpFrame[i] = 0;
    at(SP_EXPLOSION, 2, SpX[i], SpY[i]);
    int x = SpX[i] / 16, y = SpY[i] / 16;
    if (i == SP_PLANE) SendMesAt(24, x, y);
    if (i == SP_SHIP) SendMesAt(25, x, y);
    if (i == SP_TRAIN) SendMesAt(26, x, y);
    if (i == SP_COPTER) SendMesAt(27, x, y);
    sound(SND_EXPLOSION);
}
static void crash_all(int i) {
    if (collide(i, SP_PLANE)) CrashSprite(SP_PLANE);
    if (collide(i, SP_COPTER)) CrashSprite(SP_COPTER);
    if (collide(i, SP_SHIP)) CrashSprite(SP_SHIP);
    if (collide(i, SP_TRAIN)) CrashSprite(SP_TRAIN);
}

/* ---- spawning ---- */
void GenTrain(int x, int y) { if (!SpFrame[SP_TRAIN] && TotalPop > 20) { trainDir = 4; at(SP_TRAIN, 1, x * 16, y * 16); } }
void GenerateCopter(int x, int y) {
    if (SpFrame[SP_COPTER]) return;
    at(SP_COPTER, 5, x * 16, y * 16 + 30);
    TrafMaxX = SRand(1000); TrafMaxY = SRand(800);
    copLife = 1500; copReport = 0; copHomeX = x * 16; copHomeY = y * 16;
}
void GeneratePlane(int x, int y) {
    if (SpFrame[SP_PLANE]) return;
    if (x > 100) { at(SP_PLANE, 7, x * 16 - 100, y * 16 + 12); planeX = SpX[SP_PLANE] - 200; }
    else { at(SP_PLANE, 3, x * 16, y * 16 + 12); planeX = SpX[SP_PLANE] + 200; }
    planeY = SpY[SP_PLANE];
}
static void make_ship(int x, int y, int d) { at(SP_SHIP, d, x * 16, y * 16); shipDir = d; shipSound = 0; shipNewDir = 10; shipCount = 1; }
void GenerateShip(void) {
    if (!Rand(3)) for (int x = 4; x < 118; x++) if (Map[x][0] == CHANNEL) { make_ship(x, 0, 5); return; }
    if (!Rand(3)) for (int y = 1; y < 98; y++) if (Map[0][y] == CHANNEL) { make_ship(0, y, 3); return; }
    if (!Rand(3)) for (int x = 4; x < 118; x++) if (Map[x][99] == CHANNEL) { make_ship(x, 99, 1); return; }
    if (!Rand(3)) for (int y = 1; y < 98; y++) if (Map[119][y] == CHANNEL) { make_ship(119, y, 7); return; }
}
int GetBoatDis(void) { return abs(SpX[SP_SHIP] - SMapX * 16) + abs(SpY[SP_SHIP] - SMapY * 16); }
void MakeTornado(void) {
    if (SpFrame[SP_TORNADO]) return;
    int x = SRand(64) + 25, y = SRand(70) + 7;
    at(SP_TORNADO, 1, x * 16, y * 16);
    torCount = 200;
    SendMesAtXY(22, x, y);
}
void MakeAirCrash(void) {
    if (SpFrame[SP_PLANE]) { CrashSprite(SP_PLANE); return; }
    int x = 12 * 16 + SRand(95 * 16), y = 12 * 16 + SRand(75 * 16);
    at(SP_EXPLOSION, 1, x, y);
    SendMesAtXY(24, x / 16, y / 16);
}
void MakeMonster(void) {
    if (SpFrame[SP_MONSTER]) return;
    for (int i = 0; i < 300; i++) {
        int x = Rand(100) + 10, y = Rand(90) + 5;
        if (i != 299 && Map[x][y] != RIVER && Map[x][y] != (RIVER | BULLBIT)) continue;
        at(SP_MONSTER, x > 60 ? (y > 50 ? 10 : 7) : (y > 50 ? 1 : 4), x * 16, y * 16);
        monCount = 1000; monRoar = 0; monReturned = false;
        monX = PolMaxX * 16; monY = PolMaxY * 16;
        monHomeX = x * 16; monHomeY = y * 16;
        SendMesAtXY(-21, x, y);
        return;
    }
}

/* ---- movers ---- */
static bool is_rail(int t) { return (t >= 224 && t < 240) || t == 221 || t == 222; }
static void DoTrain(void) {
    static const int cx[4] = {0, 16, 0, -16}, cy[4] = {-16, 0, 16, 0};
    static const int dx[5] = {0, 4, 0, -4, 0}, dy[5] = {-4, 0, 4, 0, 0}, pic[5] = {1, 2, 1, 2, 5};
    static const int turn8[4][4] = {{1, 2, 1, 9}, {2, 3, 4, 3}, {6, 4, 6, 7}, {9, 8, 7, 8}};    /* [old][new] */
    if (SpFrame[SP_TRAIN] > 2 && SpFrame[SP_TRAIN] != 5) SpFrame[SP_TRAIN] = (int16_t)pic[trainDir];
    move(SP_TRAIN, dx[trainDir], dy[trainDir]);
    if (cycle & 3) return;
    int r = SRand(3);
    for (int i = r; i < r + 4; i++) {
        int d = i & 3;
        if (trainDir != 4 && d == ((trainDir + 2) & 3)) continue;
        int t = tile_at(SpX[SP_TRAIN] + cx[d], SpY[SP_TRAIN] + cy[d]);
        if (!is_rail(t)) continue;
        if (trainDir == d || trainDir == 4) SpFrame[SP_TRAIN] = (int16_t)pic[d];
        else if (Train8) SpFrame[SP_TRAIN] = (int16_t)turn8[trainDir][d];
        else SpFrame[SP_TRAIN] = trainDir + d == 3 ? 3 : 4;
        if (t == 224 || t == 225) SpFrame[SP_TRAIN] = 5;       /* hidden: in the tunnel */
        trainDir = d;
        return;
    }
    if (trainDir == 4) SpFrame[SP_TRAIN] = 0;
    trainDir = 4;
}
static void DoCopter(void) {
    static const int dx[9] = {0, 0, 3, 5, 3, 0, -3, -5, -3}, dy[9] = {0, -5, -3, 0, 3, 5, 3, 0, -3};
    if (copReport) copReport--;
    if (copLife) copLife--;
    if (!copLife) { TrafMaxX = copHomeX; TrafMaxY = copHomeY; }
    if (dist < 30 && !copLife) { SpFrame[SP_COPTER] = 0; return; }
    if (!copReport) {
        int x = SpX[SP_COPTER] / 16 / 2, y = SpY[SP_COPTER] / 16 / 2;
        if (x < 0 || x > 59) x = 0;
        if (y < 0 || y > 49) y = 0;
        if (TrfDensity[x][y] > 160) { SendMesAt(41, x * 2, y * 2); sound(SND_TRAFFIC); copReport = 400; }
    }
    int f = SpFrame[SP_COPTER];
    if (!(cycle & 3)) SpFrame[SP_COPTER] = (int16_t)(f = turn_to(f, get_dir(SpX[SP_COPTER], SpY[SP_COPTER], TrafMaxX, TrafMaxY)));
    move(SP_COPTER, dx[f], dy[f]);
}
static void DoPlane(void) {
    static const int dx[12] = {0, 0, 6, 8, 6, 0, -6, -8, -6, 8, 8, 8}, dy[12] = {0, -8, -6, 0, 6, 8, 6, 0, -6, 0, 0, 0};
    int f = SpFrame[SP_PLANE];
    if (!(cycle % 5)) {
        if (f > 8) { if (--f < 9) f = 3; }
        else f = turn_to(f, get_dir(SpX[SP_PLANE], SpY[SP_PLANE], planeX, planeY));
        SpFrame[SP_PLANE] = (int16_t)f;
    }
    if (dist < 50) { planeX = SRand(2200); planeY = SRand(2000); }
    if (DisastersOn && collide(SP_COPTER, SP_PLANE)) { CrashSprite(SP_PLANE); SpFrame[SP_COPTER] = 0; return; }
    move(SP_PLANE, dx[f], dy[f]);
    if (tile_at(SpX[SP_PLANE], SpY[SP_PLANE]) < 0) SpFrame[SP_PLANE] = 0;
}
static bool try_other(int t, int old, int nw) {
    int z = old + 4;
    if (z > 8) z -= 8;
    return nw == z && (t == 208 || t == 209 || t == 224 || t == 225);
}
static void DoShip(void) {
    static const int bx[9] = {0, 0, 1, 1, 1, 0, -1, -1, -1}, by[9] = {0, -1, -1, 0, 1, 1, 1, 0, -1};
    static const int px[9] = {0, 0, 2, 2, 2, 0, -2, -2, -2}, py[9] = {0, -2, -2, 0, 2, 2, 2, 0, -2};
    static const int ok[8] = {2, 4, 208, 209, 224, 225, 79, 95};
    if (!shipSound) { sound(SND_SHIP); shipSound = 1200; } else shipSound--;
    if (!shipCount) {
        shipCount = 8;
        if (SpFrame[SP_SHIP] != shipDir) { SpFrame[SP_SHIP] = (int16_t)turn_to(SpFrame[SP_SHIP], shipDir); return; }
        int r = SRand(7), i;
        for (i = r; i < r + 8; i++) {
            int z = (i & 7) + 1;
            if (z == shipNewDir) continue;
            int x = SpX[SP_SHIP] / 16 + bx[z], y = SpY[SP_SHIP] / 16 + by[z];
            if (!TestBounds(x, y)) continue;
            int t = Map[x][y] & LOMASK;
            if (t != CHANNEL && t != 79 && t != 95 && !try_other(t, shipNewDir, z)) continue;
            shipDir = z;
            SpFrame[SP_SHIP] = (int16_t)turn_to(SpFrame[SP_SHIP], z);
            shipNewDir = z + 4 > 8 ? z - 4 : z + 4;
            break;
        }
        if (i == r + 8) { shipNewDir = 10; shipDir = SRand(7) + 1; }
    } else {
        shipCount--;
        int f = SpFrame[SP_SHIP];
        if (shipDir == f) move(SP_SHIP, px[f], py[f]);
    }
    int t = tile_at(SpX[SP_SHIP], SpY[SP_SHIP]);
    if (t < 0) { SpFrame[SP_SHIP] = 0; return; }
    for (int i = 0; i < 8; i++) if (ok[i] == t) return;
    if (!DisastersOn) { SpFrame[SP_SHIP] = 0; return; }
    CrashSprite(SP_SHIP);
    Destroy(SpX[SP_SHIP], SpY[SP_SHIP]);
}
static void DoMonster(void) {
    static const int mx[5] = {2, 2, -2, -2, 0}, my[5] = {-2, 2, 2, -2, 0};
    static const int nd1[4] = {0, 1, 2, 3}, nd2[4] = {1, 2, 3, 0}, nn1[4] = {2, 5, 8, 11}, nn2[4] = {11, 2, 5, 8};
    if (monRoar) monRoar--;
    int f = SpFrame[SP_MONSTER], d = (f - 1) / 3, z;
    if (d < 4) {
        z = (f - 1) % 3;
        if (z == 2) monStep = 0;
        if (z == 0) monStep = 1;
        z += monStep ? 1 : -1;
        get_dir(SpX[SP_MONSTER], SpY[SP_MONSTER], monX, monY);
        if (dist < 60) {
            if (monReturned) { SpFrame[SP_MONSTER] = 0; return; }
            monReturned = true; monX = monHomeX; monY = monHomeY;
        }
        int c = (get_dir(SpX[SP_MONSTER], SpY[SP_MONSTER], monX, monY) - 1) / 2;
        if (c != d && !SRand(10)) {
            z = SRand(1) ? nd1[d] : nd2[d];
            d = 4;
            if (!monRoar) { sound(SND_MONSTER); monRoar = 100; }
        }
    } else {
        d = 4;
        z = (f - 13) & 3;
        if (!SRand(3)) { z = SRand(1) ? nn1[z] : nn2[z]; d = (z - 1) / 3; z = (z - 1) % 3; }
    }
    f = d * 3 + z + 1;
    SpFrame[SP_MONSTER] = (int16_t)(f > 16 ? 16 : f);
    move(SP_MONSTER, mx[d], my[d]);
    if (monCount) monCount--;
    int t = tile_at(SpX[SP_MONSTER], SpY[SP_MONSTER]);
    if (t < 0 || (t == RIVER && !monCount)) SpFrame[SP_MONSTER] = 0;
    crash_all(SP_MONSTER);
    Destroy(SpX[SP_MONSTER], SpY[SP_MONSTER]);
}
static void DoTornado(void) {
    static const int dx[6] = {2, 3, 2, 0, -2, -3}, dy[6] = {-2, 0, 2, 3, 2, 0};
    int f = SpFrame[SP_TORNADO];
    f = f < 3 ? f + 1 : 1;
    if (torCount) torCount--;
    SpFrame[SP_TORNADO] = (int16_t)f;
    crash_all(SP_TORNADO);
    int r = SRand(5);
    move(SP_TORNADO, dx[r], dy[r]);
    if (tile_at(SpX[SP_TORNADO], SpY[SP_TORNADO]) < 0) SpFrame[SP_TORNADO] = 0;
    if (!torCount && !SRand(500)) SpFrame[SP_TORNADO] = 0;
    Destroy(SpX[SP_TORNADO], SpY[SP_TORNADO] + 24);  /* half the 48-pixel EGA image */
}
static void fire_at(int px, int py) {
    int x = px / 16, y = py / 16;
    if (!TestBounds(x, y)) return;
    int c = Map[x][y];
    if ((!(c & BURNBIT) && (c & LOMASK)) || (c & ZONEBIT)) return;
    Map[x][y] = (uint16_t)((Rand(3) + FIRE) | ANIMBIT);
}
static void DoExplosion(void) {
    int x = SpX[SP_EXPLOSION], y = SpY[SP_EXPLOSION];
    if (SpFrame[SP_EXPLOSION] == 1) { sound(SND_EXPLOSION); SendMesAt(32, x / 16, y / 16); }
    if (++SpFrame[SP_EXPLOSION] <= 4) return;
    SpFrame[SP_EXPLOSION] = 0;
    fire_at(x, y); fire_at(x - 16, y - 16); fire_at(x + 16, y - 16); fire_at(x - 16, y + 16); fire_at(x + 16, y + 16);
}
void MoveSprites(void) {
    if (!SimSpeed) return;
    cycle++;
    if (SpFrame[SP_TRAIN]) DoTrain();
    if (SpFrame[SP_COPTER]) DoCopter();
    if (SpFrame[SP_PLANE]) DoPlane();
    if (SpFrame[SP_SHIP]) DoShip();
    if (SpFrame[SP_MONSTER]) DoMonster();
    if (SpFrame[SP_TORNADO]) DoTornado();
    if (SpFrame[SP_EXPLOSION]) DoExplosion();
}
