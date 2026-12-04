/* Headless checks. With a path to the game it also loads the assets and runs every scenario.
   usage: test_sim [game path] [years] [folder for decoded images] */
#include "assets.h"
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static void check_map(const char *what) {
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++)
        if ((Map[x][y] & LOMASK) >= 960) { CHECK(0, "%s: tile %d at %d,%d", what, Map[x][y] & LOMASK, x, y); return; }
}
static void run(long ticks) {
    long stop = CityTime + ticks;
    while (CityTime < stop) {
        int w = sim_step(true);
        if (w == WAIT_BUDGET) { budget_begin(false); budget_end(false); }
        AnimFrame++;
        AnimateTiles(0, 0, WX, WY);
        for (int i = 0; i < 4; i++) MoveSprites();
        MessagePort = 0;
    }
}
static void report(const char *n) {
    printf("%-10s year %ld funds %ld pop %ld score %d class %d R/C/I %d/%d/%d traffic %d crime %d pollution %d powered %d/%d event %d\n", n,
        (long)(1900 + CityTime / 48), (long)TotalFunds, (long)CityPop, CityScore, CityClass, ResPop, ComPop, IndPop,
        TrafficAverage, CrimeAverage, PolluteAverage, (int)PwrdZoneCnt, (int)ZoneCnt, DisasterEvent);
}
static void ppm(const char *dir, const char *name, const Image *m) {
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6 %d %d 255\n", m->w, m->h);
    for (int i = 0; i < m->w * m->h; i++) { uint32_t c = m->px[i]; fputc(c >> 16 & 255, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
    fclose(f);
}

int main(int argc, char **argv) {
    /* terrain, for many seeds */
    for (int s = 1; s < 200; s++) { new_city(s % 3, (uint16_t)(s * 331)); check_map("terrain"); }
    /* a small hand-built town must grow */
    new_city(0, 1234);
    memset(Map, 0, sizeof Map);
    TotalFunds = 100000; DisastersOn = false;
    CHECK(PlaceTool(T_COAL, 20, 20, false) == 1, "coal plant");
    CHECK(TotalFunds == 97000, "coal price, funds %ld", (long)TotalFunds);
    for (int x = 20; x < 60; x++) CHECK(PlaceTool(T_ROAD, x, 24, false) == 1, "road");
    CHECK((Map[30][24] & LOMASK) == 66, "straight road is %d", Map[30][24] & LOMASK);
    for (int y = 22; y < 24; y++) PlaceTool(T_WIRE, 22, y, false);
    for (int i = 0; i < 10; i++) {
        PlaceTool(i % 3 ? T_RES : T_IND, 24 + i * 3, 22, false);
        PlaceTool(i % 3 == 1 ? T_COM : T_RES, 24 + i * 3, 26, false);
    }
    CHECK(PlaceTool(T_RES, 24, 22, false) == 34, "building on a building");
    PlaceTool(T_WIRE, 21, 22, false); PlaceTool(T_WIRE, 23, 24, false); PlaceTool(T_WIRE, 23, 25, false);
    run(48 * 8);
    report("new town");
    CHECK(CityPop > 0, "the town did not grow");
    CHECK(PwrdZoneCnt > 8, "only %d zones powered", (int)PwrdZoneCnt);
    /* save and load round trip */
    /* message queue */
    msg_clear(); msg_add(1, 0); msg_add(2, 1);
    CHECK(msg_current() == 1, "first message is %d", msg_current());
    msg_add(20, 2); CHECK(msg_current() == 20, "a fire comes first, got %d", msg_current());
    msg_tick(91); CHECK(msg_current() == 20, "shown for 90 ticks");
    msg_tick(92); CHECK(msg_current() == 1, "then message 1, got %d", msg_current());
    msg_add(-10, 100); msg_clear(); msg_add(-10, 100); msg_add(-11, 200); msg_tick(190);
    CHECK(msg_current() == 0, "pollution and crime need a minute between them, got %d", msg_current());
    msg_clear(); for (int i = 0; i < 60; i++) msg_add(22, 0); for (int i = 1; i < 47; i++) msg_add(i, 0);
    /* terrain editor */
    static uint16_t was[WX][WY];
    for (int s = 1; s < 30; s++) {
        new_city(0, (uint16_t)(s * 77)); ed_begin(); memcpy(was, Map, sizeof Map);
        ed_fill(60, 50, 2); ed_fill(60, 50, 0x3025); ed_paint(3, 3, 0x3025); ed_smooth(true, true); check_map("editor");
        ed_island(5); ed_clear_unnatural(); ed_clear();
        CHECK(!Map[60][50], "clear map");
        while (ed_undo()) {}
        CHECK(!memcmp(was, Map, sizeof Map), "undo did not restore the map");
    }
    ed_begin(); ed_clear(); ed_begin();
    for (int i = 0; i < 250; i++) ed_paint(i % 100, i / 100, 4);
    { int u = 0; while (ed_undo()) u++; CHECK(u == ED_UNDO, "%d undo steps", u); }
    /* funding percentages survive a save */
    for (int p = 0; p <= 100; p++) {
        static uint8_t t[CITY_FILE_SIZE];
        PolicePercent = p; FirePercent = 100 - p; RoadPercent = p; city_save(t, sizeof t); PolicePercent = FirePercent = RoadPercent = -1; city_load(t, sizeof t, 0);
        CHECK(PolicePercent == p && FirePercent == 100 - p && RoadPercent == p, "percent %d became %d %d %d", p, PolicePercent, FirePercent, RoadPercent);
    }
    static uint8_t a[CITY_FILE_SIZE], b[CITY_FILE_SIZE];
    strcpy(CityName, "ROUNDTRIP");
    CHECK(city_save(a, sizeof a) == CITY_FILE_SIZE, "save size");
    CHECK(city_load(a, sizeof a, 0), "load");
    city_save(b, sizeof b);
    CHECK(!memcmp(a, b, sizeof a), "save/load changed the file");
    DisastersOn = true;

    if (argc > 1) {
        char err[256] = "";
        static GameFiles fs; static Assets as;
        if (!files_open(&fs, argv[1], err, sizeof err)) { printf("FAIL %s\n", err); return 1; }
        /* every mode with every option; ends with plain EGA loaded */
        int loaded = 0, refused = 0;
        for (int set = SET_COUNT - 1; set >= 0; set--) for (int m = GFX_COUNT - 1; m >= 0; m--) for (int v = 7; v >= 0; v--) {
            Options o = {.mode = m, .set = set, .sound = v & 3, .green_monster = v & 1, .sets_v110 = v & 2, .classic_screens = v & 4};
            if (!assets_load(&as, &fs, &o, err, sizeof err)) {
                if (v == 7 && argc > 3) printf("not available: %s\n", err);
                refused++;
                CHECK(m || set, "plain EGA must load: %s", err);
                continue;
            }
            loaded++;
            CHECK(as.tiles.px && as.mini.px && as.intro.px && as.scenario.px, "%s is incomplete", gfx_name[m]);
            for (int s = 1; s < SH_COUNT; s++) if (m != GFX_MCGA || s <= SH_TRAIN || !(s & 1)) CHECK(as.sheet[s].count, "%s sheet %d is empty", gfx_name[m], s);
            for (int i = 0; i < 8; i++) CHECK(as.pcm_len[i] > 100 && as.pcm_rate[i] > 5000, "sound %d", i);
            for (int i = 1; i <= 44; i++) CHECK(as.message[i] && *as.message[i], "message %d missing", i);
            if (argc > 3 && v == 0) {
                char n[64];
                snprintf(n, sizeof n, "%s_%s_tiles", set_key[set], gfx_key[m]); ppm(argv[3], n, &as.tiles);
                if (!set) { snprintf(n, sizeof n, "%s_intro", gfx_key[m]); ppm(argv[3], n, &as.intro); }
            }
            if (m || set || v) assets_free(&as);
        }
        printf("%d mode and option combinations loaded, %d not in this copy\n", loaded, refused);
        if (as.message[46]) printf("message 1: %s\nmessage 46: %s\n", as.message[1], as.message[46]);
        if (argc > 3) {
            ppm(argv[3], "tiles", &as.tiles); ppm(argv[3], "mini", &as.mini);
            ppm(argv[3], "intro", &as.intro); ppm(argv[3], "scenario", &as.scenario);
            for (int s = 0; s < SH_COUNT; s++) for (int i = 0; i < as.sheet[s].count; i++) {
                char n[32]; snprintf(n, sizeof n, "sheet%02d_%02d", s, i); ppm(argv[3], n, &as.sheet[s].frame[i]);
            }
        }
        static const char *psn[8] = {"DULLSVIL", "SANFRAN", "HAMBURG", "BERN", "TOKYO", "DETROIT", "BOSTON", "RIO"};
        int years = argc > 2 ? atoi(argv[2]) : 10;
        for (int s = 0; s < 8; s++) {
            char n[16]; snprintf(n, sizeof n, "%s.PSN", psn[s]);
            const GameFile *f = files_find(&fs, n);
            size_t len = 0;
            uint8_t *d = f ? lzss_decode(f->data, f->size, &len) : NULL;
            CHECK(d && city_load(d, len, s + 1), "%s (%d bytes)", n, (int)len);
            free(d);
            SimSpeed = 3;
            run(1); report(psn[s]);
            run(48L * years); report(psn[s]); check_map(psn[s]);
        }
        assets_free(&as); files_close(&fs);
    }
    puts(fails ? "FAILED" : "all ok");
    return fails != 0;
}
