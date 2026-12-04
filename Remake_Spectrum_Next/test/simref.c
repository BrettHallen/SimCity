/* The C remake's simulation as the reference for test/simcheck.py.
   usage: simref SCENARIO.bin(unpacked .PSN) ticks scan outdir    writes before/after state */
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *dir, *when;
static void put(const char *n, const void *p, size_t len) { char f[600]; snprintf(f, sizeof f, "%s/%s.%s", dir, n, when); FILE *h = fopen(f, "wb"); fwrite(p, 1, len, h); fclose(h); }
static void dump(const char *w) {
    when = w;
    put("map", Map, sizeof Map); put("land", LandValueMem, 3000); put("pol", PollutionMem, 3000); put("pop", PopDensity, 3000);
    put("crime", CrimeMem, 3000); put("trf", TrfDensity, 3000); put("ter", TerrainMem, 750);
    put("fire", FireStMap, 390); put("police", PoliceMap, 390); put("com", ComRate, 390); put("rate", FireRate, 390); put("peff", PoliceMapEffect, 390);
    uint8_t pw[1600]; for (int i = 0; i < 800; i++) { pw[i*2] = (uint8_t)PowerMap[i]; pw[i*2+1] = PowerMap[i] >> 8; } put("power", pw, 1600);
    uint8_t st[6000] = {0}; for (int i = 1; i <= PowerStackN; i++) { st[i*2] = PowerStackX[i]; st[i*2+1] = PowerStackY[i]; } put("stack", st, 6000);
    int v[] = {CCx, CCy, CCx2, CCy2, ResPop, NuclearPop * 2000 + CoalPop * 700, PowerStackN, (int)NumPower, MessagePort, LVAverage, PolluteAverage, CrimeAverage, PolMaxX, PolMaxY};
    char f[600]; snprintf(f, sizeof f, "%s/vars.%s", dir, w); FILE *h = fopen(f, "w"); for (unsigned i = 0; i < sizeof v / sizeof *v; i++) fprintf(h, "%d\n", v[i]); fclose(h);
}
int main(int c, char **v) {
    static uint8_t d[40000]; FILE *f = fopen(v[1], "rb"); size_t n = fread(d, 1, sizeof d, f); fclose(f);
    (void)c; dir = v[4];
    if (!city_load(d, n, 1)) return 1;
    long stop = CityTime + atol(v[2]); DisastersOn = false; SimSpeed = 3;
    while (CityTime < stop) { if (sim_step(true) == WAIT_BUDGET) { budget_begin(false); budget_end(false); } MessagePort = 0; MoveSprites(); }
    if (c > 5) {                        /* stress: a made-up map, and any amount of power */
        unsigned seed = (unsigned)atol(v[5]); srand(seed); int dens = 20 + rand() % 80;
        for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) Map[x][y] = rand() % 100 < dens ? CONDBIT | 210 : 0;
        PowerStackN = 0; int plants = rand() % 40;
        for (int i = 0; i < plants; i++) { SMapX = i == 0 ? 0 : i == 1 ? WX - 1 : rand() % WX; SMapY = i == 0 ? 0 : i == 1 ? WY - 1 : rand() % WY; PushPowerStack(); }
        CoalPop = rand() % 4 ? rand() % 12 : 40; NuclearPop = rand() % 3 ? 0 : 12;
        MessagePort = 0; dump("in"); DoPowerScan(); dump("out"); return 0;
    }
    ClearCensus(); MapScan();           /* as just before the scans in a step */
    MessagePort = 0;
    dump("in");
    switch (v[3][0]) { case 'd': DecTrafficMem(); break; case 'f': FireAnalysis(); break; case 'p': PopDenScan(); break; case 't': PTLScan(); break; case 'c': CrimeScan(); break; case 'w': DoPowerScan(); break; }
    dump("out"); return 0;
}
