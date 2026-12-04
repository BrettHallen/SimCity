/* The C remake's MapScan as the reference for test/mapcheck.py. rng.c and sprite.c are included for their own variables.
   usage: mapref city.bin ticks mode seed outdir */
#include "../../Remake_SDL3/src/rng.c"
#include "../../Remake_SDL3/src/sprite.c"
#include <stdio.h>
static FILE *open_out(const char *dir, const char *n, const char *w) { char f[600]; snprintf(f, sizeof f, "%s/%s.%s", dir, n, w); return fopen(f, "wb"); }
static void put(const char *dir, const char *n, const char *w, const void *p, size_t len) { FILE *h = open_out(dir, n, w); fwrite(p, 1, len, h); fclose(h); }
static void w16(FILE *f, int v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
static void dump(const char *d, const char *w) {
    put(d, "map", w, Map, sizeof Map); put(d, "land", w, LandValueMem, 3000); put(d, "pol", w, PollutionMem, 3000); put(d, "pop", w, PopDensity, 3000);
    put(d, "trf", w, TrfDensity, 3000); put(d, "fire", w, FireStMap, 390); put(d, "police", w, PoliceMap, 390);
    put(d, "com", w, ComRate, 390); put(d, "rate", w, FireRate, 390); put(d, "rog", w, RateOGMem, 390);
    uint8_t pw[1600]; for (int i = 0; i < 800; i++) { pw[i*2] = (uint8_t)PowerMap[i]; pw[i*2+1] = PowerMap[i] >> 8; } put(d, "power", w, pw, 1600);
    uint8_t st[6000] = {0}; for (int i = 1; i <= PowerStackN; i++) { st[i*2] = PowerStackX[i]; st[i*2+1] = PowerStackY[i]; } put(d, "stack", w, st, 6000);
    int v[] = {FireCnt, RoadTotal, RailTotal, ComPop, IndPop, ResZPop, ComZPop, IndZPop, HospPop, ChurchPop, PolicePop, FireStPop, StadiumPop, CoalPop, NuclearPop, PortPop, APortPop,
        (int)ZoneCnt, (int)PwrdZoneCnt, RValve, CValve, IValve, RoadEffect, FireEffect, PoliceEffect, TotalPop, FloodCnt, MessagePort, TrafMaxX, TrafMaxY,
        copLife, copReport, copHomeX, copHomeY, planeX, planeY, shipSound};
    FILE *f = open_out(d, "vars", w);
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) w16(f, v[i]);
    for (int i = 0; i < 8; i++) w16(f, SpFrame[i]);
    for (int i = 0; i < 8; i++) w16(f, SpX[i]);
    for (int i = 0; i < 8; i++) w16(f, SpY[i]);
    int b[] = {(int)(CityTime & 255), GameLevel, DisastersOn, NeedHosp, NeedChurch, CrashX, CrashY, trainDir, shipDir, shipNewDir, shipCount};
    for (unsigned i = 0; i < sizeof b / sizeof *b; i++) fputc(b[i] & 255, f);
    fclose(f);
    f = open_out(d, "extra", w); w16(f, ResPop); w16(f, PowerStackN); w16(f, CChr9); fclose(f);
    f = open_out(d, "rng", w);          /* oldest first, then the sum */
    for (int g = 0; g < 2; g++) { int16_t *a = g ? SA : A; int s = 0; for (int i = 6; i >= 1; i--) { w16(f, a[i]); s += a[i]; } w16(f, s); }
    fclose(f);
}
int main(int c, char **v) {
    static uint8_t d[40000]; FILE *f = fopen(v[1], "rb"); size_t n = fread(d, 1, sizeof d, f); fclose(f);
    (void)c; int mode = atoi(v[3]); unsigned seed = (unsigned)atol(v[4]);
    if (!city_load(d, n, 1)) return 1;
    DisastersOn = false; SimSpeed = 3;
    long stop = CityTime + atol(v[2]);
    while (CityTime < stop) { if (sim_step(true) == WAIT_BUDGET) { budget_begin(false); budget_end(false); } MessagePort = 0; MoveSprites(); AnimFrame++; }
    srand(seed); rng_seed((uint16_t)rand());
    SimSpeed = 3; CityTime += rand() % 64;
    if (mode) {                         /* made-up trouble */
        DisastersOn = rand() & 1; GameLevel = rand() % 3;
        RoadEffect = rand() % 40; FireEffect = rand() % 1001; PoliceEffect = rand() % 1001;
        FloodCnt = rand() % 3 ? rand() % 400 : 0; NeedHosp = rand() % 3 - 1; NeedChurch = rand() % 3 - 1;
        RValve = rand() % 4001 - 2000; CValve = rand() % 3001 - 1500; IValve = rand() % 3001 - 1500;
        TotalPop = rand() % 40;
        for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) if (!(rand() % 3)) { LandValueMem[x][y] = rand(); PollutionMem[x][y] = rand() % (rand() % 2 ? 256 : 60); PopDensity[x][y] = rand(); TrfDensity[x][y] = rand() % 241; }
        for (int x = 0; x < SX; x++) for (int y = 0; y < SY; y++) { FireRate[x][y] = rand() % 300 - 50; ComRate[x][y] = rand() % 3600 - 3100; }
        for (int i = 0; i < 800; i++) PowerMap[i] = rand() % 4 ? 0xFFFF : rand();
        if (rand() & 1) { SpFrame[SP_SHIP] = 1; SpX[SP_SHIP] = rand() % 1900; SpY[SP_SHIP] = rand() % 1600; } else SpFrame[SP_SHIP] = 0;
        SpFrame[SP_TRAIN] = rand() & 1; SpFrame[SP_PLANE] = rand() & 1; SpFrame[SP_COPTER] = rand() & 1;
        for (int i = 0; i < 12000; i++) {  /* fires, floods, radiation, burnt-out roads and bridges */
            int x = rand() % 120, y = rand() % 100, r = rand() % 100;
            if (i > 250) break;
            if (r < 40) Map[x][y] = FIRE + rand() % 8 + ANIMBIT;
            else if (r < 60) Map[x][y] = FLOOD + rand() % 3 + ANIMBIT;
            else if (r < 70) Map[x][y] = RADTILE;
            else if (r < 75) Map[x][y] = 860 + rand() % 8;
            else if (r < 85) Map[x][y] = 64 + rand() % 2;                                   /* a bridge (no BURNBIT) */
            else if (r < 90) Map[x][y] = rand() % 2 ? 79 : 95;
            else if (r < 95) Map[x][y] = CHANNEL;
            else if (Map[x][y] & CONDBIT) Map[x][y] &= ~LOMASK;                             /* a hole in a building */
        }
        for (int x = 1; x < 119; x++) if (rand() % 12 == 0) { Map[x][0] = CHANNEL; Map[x][99] = CHANNEL; Map[0][x % 99] = CHANNEL; Map[119][x % 99] = CHANNEL; }
        if (mode == 2) {                /* every kind of building, some at random */
            static const int cs[] = {POWERPLANT, NUCLEAR, FIRESTATION, POLICESTATION, STADIUM, FULLSTADIUM, AIRPORT, PORT, HOSPITAL, CHURCH, FREEZ, 427, 616};
            static const int sz[] = {4, 4, 3, 3, 4, 4, 6, 4, 3, 3, 3, 3, 3};
            for (int k = 0; k < 160; k++) {
                int q = rand() % 13, x0 = rand() % (120 - sz[q]), y0 = rand() % (100 - sz[q]), centre = cs[q], t = centre - sz[q] - 1;
                if (rand() % 3 == 0 && q >= 10) { int z = rand() % 3; centre = z == 0 ? 265 + 9 * (rand() % 16) : z == 1 ? 436 + 9 * (rand() % 20) : 625 + 9 * (rand() % 8); t = centre - 4; }
                for (int y = y0; y < y0 + sz[q]; y++) for (int x = x0; x < x0 + sz[q]; x++, t++) Map[x][y] = (uint16_t)(t | CONDBIT | BURNBIT | (t == centre ? ZONEBIT | BULLBIT : 0));
            }
        }
    }
    if (mode == 3) {                    /* a nuclear plant that melts down: the first random number is 0 */
        for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) Map[x][y] = rand() % 3 ? 0 : rand() % 2 ? 37 | BURNBIT | BULLBIT : 64 + rand() % 2;
        int x0 = 1 + rand() % 115, y0 = 1 + rand() % 95;
        for (int x = 0; x < x0; x++) for (int y = 0; y < WY; y++) if (Map[x][y]) Map[x][y] = 37 | BURNBIT;
        for (int i = 0, y = y0 - 1; y < y0 + 3; y++) for (int x = x0 - 1; x < x0 + 3; x++, i++) Map[x][y] = (uint16_t)((811 + i) | CONDBIT | BURNBIT | (x == x0 && y == y0 ? ZONEBIT | BULLBIT : 0));
        for (int y = 0; y < y0; y++) if (Map[x0][y] && (Map[x0][y] & LOMASK) < 800) Map[x0][y] = 0;
        DisastersOn = true; int z = 0; for (int i = 1; i < 6; i++) z += A[i] = (int16_t)rand(); A[6] = (int16_t)-z;
    }
    ClearCensus(); CChr9 = 0; MessagePort = 0;
    dump(v[5], "in"); MapScan(); dump(v[5], "out");
    return 0;
}
