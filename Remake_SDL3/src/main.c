/* Front end: title, scenario picker, city view, menus and windows. Everything is drawn on a 640x480 canvas. */
#include "config.h"
#include "sim.h"
#include "ui.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int VX, VY, VW, VH;                                  /* city view */
static int TBX, TBY, RCIX, RCIY;                            /* tool palette, R/C/I gauge */
enum { MMX = 4, MMY = 268 };                                /* side panel's small map */
enum { SCR_LOGO, SCR_TITLE, SCR_LEVEL, SCR_SCENARIO, SCR_EDTITLE, SCR_CITY };
enum { WIN_NONE, WIN_BUDGET, WIN_EVAL, WIN_NOTICE, WIN_POSTCARD, WIN_NAME, WIN_YEAR };     /* these stop everything else */
enum { W_EDIT, W_MAPS, W_GRAPHS, W_COUNT };                 /* these can overlap */
typedef struct { bool open; int x, y, w, h; } Win;
static Win wins[W_COUNT];
static int zorder[W_COUNT];                                 /* back to front */
static int movingWin = -1, sizingWin, grabX, grabY;
enum { TITLE_H = 16, SCROLL_H = 10 };
#define TICK_MS (1000.0 / 18.2)                             /* BIOS tick */
static bool editing;                                        /* Classic's terrain editor */
static int edTool;
static bool edFill;
static char nameBuf[20];
static int nameLevel, nameLen;
static bool nameEdit, nameNew;
static Uint64 messageUntil;
static bool graphOn[6], graphLong;

static GameFiles fs;
static Assets as;
static int screen = SCR_TITLE, window, tool = T_ROAD, viewX, viewY, menu = -1, mapMode;
static Config cfg;
static char iniPath[1100];
static bool playing;             /* music */
static Uint64 logoUntil;
static bool quit, budgetFromMenu, budgetShown, dragging, scrolling;
static float mx, my;
static int lastTX = -1, lastTY = -1;
static Uint64 shakeUntil;
static Uint64 lastPass, lastSprite;
static char message[128], notice[4][64], err[256];
static const char *const scenarioFile[8] = {"DULLSVIL.PSN", "SANFRAN.PSN", "HAMBURG.PSN", "BERN.PSN", "TOKYO.PSN", "DETROIT.PSN", "BOSTON.PSN", "RIO.PSN"};
static const char *const toolName[T_COUNT] = {"Query", "Bulldozer", "Road", "Power line", "Rail", "Park", "Residential", "Commercial", "Industrial",
    "Police", "Fire dept", "Stadium", "Nuclear", "Seaport", "Airport", "Coal plant"};
static const int palette_tool[14] = {T_BULLDOZER, T_ROAD, T_WIRE, T_RAIL, T_PARK, T_RES, T_COM, T_IND, T_POLICE, T_FIRE, T_STADIUM, T_COAL, T_SEAPORT, T_AIRPORT};
static const char *const className[6] = {"VILLAGE", "TOWN", "CITY", "CAPITAL", "METROPOLIS", "MEGALOPOLIS"};
static const char *const levelName[3] = {"Easy", "Medium", "Hard"};
static const char *const month[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

/* ---- file dialogs: the callback may run on another thread, so it only leaves a path ---- */
enum { DLG_NONE, DLG_LOAD, DLG_SAVE, DLG_ERROR };
static char dlgPath[1024];
static SDL_AtomicInt dlgReady;
static void SDLCALL dialog_done(void *user, const char *const *files, int filter) {
    if (files && !files[0]) return;                         /* cancelled */
    SDL_strlcpy(dlgPath, files ? files[0] : SDL_GetError(), sizeof dlgPath);
    SDL_SetAtomicInt(&dlgReady, files ? (int)(intptr_t)user : DLG_ERROR);
}
static const SDL_DialogFileFilter cityFilter[] = {{"SimCity city", "cty;CTY;psn;PSN"}, {"All files", "*"}};
static SDL_Window *win;

static void show_message(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(message, sizeof message, fmt, ap);
    va_end(ap);
    messageUntil = SDL_GetTicks() + 5000;
}
static uint32_t bios_ticks(void) { return (uint32_t)((double)SDL_GetTicks() / TICK_MS); }
static void centre(int x, int y) { viewX = x * 16 + 8 - VW / 2; viewY = y * as.th + as.th / 2 - VH / 2; }
static void clamp_view(void) {
    if (viewX > WX * 16 - VW) viewX = WX * 16 - VW;
    if (viewY > WY * as.th - VH) viewY = WY * as.th - VH;
    if (viewX < 0) viewX = 0;
    if (viewY < 0) viewY = 0;
}
/* ---- windows ---- */
static int tool_w(void) { return as.sheet[SH_TOOLBOX].count ? as.sheet[SH_TOOLBOX].frame[0].w : 56; }
static int tool_h(void) { return as.sheet[SH_TOOLBOX].count ? as.sheet[SH_TOOLBOX].frame[0].h : 182; }
static const Image *sheet_image(int s) { return as.sheet[s].count ? &as.sheet[s].frame[0] : NULL; }
/* The map buttons are a column, a row or two columns, depending on the mode. */
static int map_cols(void) { const Image *m = sheet_image(SH_MAPBTN); return !m ? 1 : m->w > 120 ? 9 : m->w > 40 ? 2 : 1; }
static int map_strip(void) { const Image *m = sheet_image(SH_MAPBTN); return m && map_cols() < 9 ? m->w + 6 : 34; }
static void place_windows(void) {           /* keeps Maps and Graphs big enough for this mode's art */
    const Image *g = sheet_image(SH_GRAPHBTN), *m = sheet_image(SH_MAPBTN);
    wins[W_MAPS].w = map_strip() + 366;
    wins[W_MAPS].h = TITLE_H + 306 + (m && map_cols() == 9 ? m->h + 4 : 0);
    wins[W_GRAPHS].w = (g ? g->w : 51) + 254;
    wins[W_GRAPHS].h = TITLE_H + (g && g->h > 104 ? g->h : 104) + 4;
    for (int i = 0; i < W_COUNT; i++) {
        Win *w = &wins[i];
        if (w->x > CW - 40) w->x = CW - 40;
        if (w->x < 40 - w->w) w->x = 40 - w->w;
        if (w->y > CH - TITLE_H) w->y = CH - TITLE_H;
        if (w->y < 17) w->y = 17;
    }
    if (cfg.panel) {
        VX = 128; VY = 32; VW = CW - VX; VH = CH - VY;
        TBX = 4; TBY = 36; RCIX = 68; RCIY = 40;
    } else {
        const Win *e = &wins[W_EDIT];
        TBX = e->x + 1; TBY = e->y + TITLE_H * 2;
        RCIX = e->x + 6; RCIY = TBY + tool_h() + 4;
        VX = e->x + 64; VY = e->y + TITLE_H * 2; VW = e->w - 65; VH = e->h - TITLE_H * 2 - SCROLL_H;
    }
    clamp_view();
}
/* The original's default rectangles (tools-budget-terrain.md section 9). The canvas is 130 lines taller than EGA, so Edit is too. */
static void reset_windows(void) {
    wins[W_EDIT] = (Win){true, 8, 38, 569, 414};
    wins[W_MAPS] = (Win){!cfg.panel, 240, 21, 400, 322};
    wins[W_GRAPHS] = (Win){false, 240, 103, 304, 124};
    zorder[0] = W_MAPS; zorder[1] = W_GRAPHS; zorder[2] = W_EDIT;
    place_windows();
    if (wins[W_MAPS].x + wins[W_MAPS].w > CW) wins[W_MAPS].x = CW - wins[W_MAPS].w;
}
static void raise_win(int id) {
    int n = 0;
    for (int i = 0; i < W_COUNT; i++) if (zorder[i] != id) zorder[n++] = zorder[i];
    zorder[n] = id;
    wins[id].open = true;
}
static void lower_win(int id) {
    for (int i = W_COUNT - 1, n = W_COUNT - 1; i >= 0; i--) if (zorder[i] != id) zorder[n--] = zorder[i];
    zorder[0] = id;
}
static bool in_win(int id, float x, float y) {
    const Win *w = &wins[id];
    if (id == W_EDIT && cfg.panel) return true;
    return w->open && x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h;
}
static int win_at(float x, float y) {       /* -1 = the desktop; the side panel layout has the city behind everything */
    for (int i = W_COUNT - 1; i >= 0; i--) {
        if (cfg.panel && zorder[i] == W_EDIT) continue;
        if (in_win(zorder[i], x, y)) return zorder[i];
    }
    return cfg.panel ? W_EDIT : -1;
}
static int front_win(void) {
    for (int i = W_COUNT - 1; i >= 0; i--) if (wins[zorder[i]].open) return zorder[i];
    return -1;
}
static bool in_view(float x, float y) { return x >= VX && y >= VY && x < VX + VW && y < VY + VH; }
static bool on_city(float x, float y) { return in_view(x, y) && win_at(x, y) == W_EDIT && (cfg.panel || wins[W_EDIT].open); }

static void start_city(void) {
    editing = false; movingWin = -1;
    msg_clear();
    screen = SCR_CITY; window = WIN_NONE; menu = -1; budgetShown = false; dragging = scrolling = false;
    ClearSprites();
    MessagePort = 0; CrashX = -1; message[0] = 0;
    centre(WX / 2, WY / 2); clamp_view();
    lastPass = 0;
}
static void start_new(int level) {
    new_city(level, (uint16_t)SDL_GetTicksNS());
    SDL_strlcpy(CityName, nameBuf, sizeof CityName);
    SimSpeed = 3;
    start_city();
}
static bool load_bytes(const uint8_t *d, size_t n, int scenario) {
    bool ok = city_load(d, n, scenario);
    size_t len = 0;
    if (!ok) { uint8_t *u = lzss_decode(d, n, &len); ok = u && city_load(u, len, scenario); free(u); }
    if (ok) { if (!cfg.sounds) SoundOn = false; rng_seed((uint16_t)SDL_GetTicksNS()); start_city(); }
    return ok;
}
static void start_scenario(int n) {
    const GameFile *f = files_find(&fs, scenarioFile[n]);
    if (!f || !load_bytes(f->data, f->size, n + 1)) show_message("Cannot read %s", scenarioFile[n]);
}
static void load_path(const char *p) {
    size_t n;
    uint8_t *d = read_whole_file(p, &n);
    if (!d || !load_bytes(d, n, 0)) {
        if (screen != SCR_CITY) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SimCity", "That is not a SimCity city file.", win);
        else window = WIN_NOTICE;
        snprintf(notice[0], 64, "That is not a SimCity city file."); notice[1][0] = notice[2][0] = 0;
    }
    free(d);
}
static void save_path(const char *p) {
    static uint8_t buf[CITY_FILE_SIZE];
    char path[1100];
    const char *base = p;
    for (const char *s = p; *s; s++) if (*s == '/' || *s == '\\') base = s + 1;
    snprintf(path, sizeof path, "%s%s", p, strchr(base, '.') ? "" : ".cty");
    size_t n = city_save(buf, sizeof buf);
    FILE *f = fopen(path, "wb");
    bool ok = f && fwrite(buf, 1, n, f) == n;
    if (f && fclose(f)) ok = false;
    show_message(ok ? "City saved." : "The city could not be saved.");
}

/* ---- menus ---- */
typedef struct { const char *title; int x; const char *item[11]; } Menu;
enum { MENU_SYSTEM, MENU_OPTIONS, MENU_DISASTERS, MENU_WINDOWS, MENU_SPEED, MENU_GRAPHICS, MENU_SET, MENU_SOUND, MENU_COUNT };
static const Menu menus[MENU_COUNT] = {
    {"System", 4, {"New city", "Scenarios", "Load city", "Save city", "Title screen", "Save options", "Terrain editor", "Quit"}},
    {"Options", 60, {"Auto-bulldoze", "Auto-budget", "Auto-goto", "Sound", "Disasters", "Music", "Frequent animation", "Animate all"}},
    {"Disasters", 124, {"Fire", "Flood", "Air crash", "Tornado", "Earthquake", "Monster", "Green monster"}},
    {"Windows", 204, {"Maps         M", "Graphs  Ctrl-G", "Budget       B", "Edit    Ctrl-E", "Evaluate     E", "Query        Q", "Close   Ctrl-C", "Hide    Ctrl-H", "Reset windows", "Side panel"}},
    {"Speed", 268, {"Pause     0", "Slow      1", "Medium    2", "Fast      3", "Fastest   4"}},
    {"Graphics", 316, {"EGA 640x350", "VGA 640x480", "MCGA 256 col", "EGA 320x200", "Tandy", "CGA b/w", "Mono", "Classic screens"}},
    {"Set", 388, {"Standard", "Ancient Asia", "Medieval", "Wild West", "Future USA", "Future Europe", "Moon Colony", "Use v1.10 sets"}},
    {"Sound", 420, {"Version 1.07", "Version 1.02", "Sound Blaster", "PC speaker"}},
};
static const Menu edMenus[3] = {
    {"System", 4, {"Back to the city", "Load city", "Save city", "Title screen", "Quit"}},
    {"Terrain", 64, {"Clear map       ^C", "Clear unnatural", "Random terrain  ^T", "Smooth trees", "Smooth rivers", "Smooth all      ^A", "Create island   ^I", "Undo            ^Z"}},
    {"Parameters", 132, {"Name and level", "Game year", "Sound"}},
};
static const Menu *menu_list(void) { return editing ? edMenus : menus; }
static int menu_count(void) { return editing ? 3 : MENU_COUNT; }
static bool frequent = true;
static bool *const option[8] = {&AutoBulldoze, &AutoBudget, &AutoGoto, &SoundOn, &DisastersOn, &playing, &frequent, &cfg.anim_all};
static void open_budget(void) { if (budget_begin(true)) { window = WIN_BUDGET; budgetFromMenu = true; } }
static char *pref_file(const char *name) {
    static char p[1200];
    char *d = SDL_GetPrefPath("simcity-sdl3", "simcity");
    if (!d) return NULL;
    snprintf(p, sizeof p, "%s%s", d, name);
    SDL_free(d);
    return p;
}
static bool set_options(const Options *o) {
    Assets n;
    int x = (viewX + VW / 2) / 16, y = (viewY + VH / 2) / as.th;
    if (!assets_load(&n, &fs, o, err, sizeof err)) { show_message("%s", err); return false; }
    assets_free(&as);
    as = n;                                 /* the city itself is not touched */
    Train8 = as.sheet[SH_TRAIN].count >= 8;
    place_windows(); centre(x, y); clamp_view();
    if (o->sound != as.opt.sound) show_message("This copy of the game does not have those sounds.");
    else if (o->green_monster && !as.opt.green_monster) show_message("No green monster for this mode or set.");
    else show_message("%s, %s", gfx_name[as.opt.mode], set_name[as.opt.set]);
    cfg.opt = *o;                           /* keep the wish, even if this mode cannot show it */
    return true;
}
static void set_mode(int mode) {
    Options o = cfg.opt;
    o.mode = mode;
    if (!set_options(&o) && o.set) {        /* no art for this set: fall back to the standard one */
        o.set = SET_BASE;
        set_options(&o);
    }
}
static void save_options(void) {
    cfg.slow_anim = !frequent;
    cfg.sounds = SoundOn; cfg.disasters = DisastersOn; cfg.music = playing;
    show_message(config_write(&cfg, iniPath) ? "Options saved in simcity.ini." : "simcity.ini could not be written.");
}
static const char *ini_relative(const char *g);
/* the saves folder from simcity.ini, made if missing; NULL if there is none */
static const char *saves_dir(void) {
    static char p[2300];
    const char *d = ini_relative(cfg.saves);
    if (!d) return NULL;
    char *cwd = d[0] == '/' || d[0] == '\\' || d[1] == ':' ? NULL : SDL_GetCurrentDirectory();   /* the dialogs want a full path */
    snprintf(p, sizeof p, "%s%s", cwd ? cwd : "", d);
    SDL_free(cwd);
    size_t n = strlen(p);
    while (n > 1 && (p[n - 1] == '/' || p[n - 1] == '\\')) p[--n] = 0;
    if (!SDL_CreateDirectory(p)) { SDL_Log("Cannot make %s: %s", p, SDL_GetError()); return NULL; }
    strcat(p, "/");
    return p;
}
static void ask_load(void) { SDL_ShowOpenFileDialog(dialog_done, (void *)(intptr_t)DLG_LOAD, win, cityFilter, 2, saves_dir(), false); }
static void ask_save(void) {
    static char name[40];
    snprintf(name, sizeof name, "%s.cty", CityName[0] ? CityName : "CITY");
    for (char *c = name; *c; c++) if (strchr("/\\:*?\"<>|", *c)) *c = '-';
    static char path[2400];
    const char *d = saves_dir();
    snprintf(path, sizeof path, "%s%s", d ? d : "", name);
    SDL_ShowSaveFileDialog(dialog_done, (void *)(intptr_t)DLG_SAVE, win, cityFilter, 1, path);
}
/* the name and level box, for a new city or from the terrain editor */
static void open_name(bool fresh) {
    nameNew = fresh; nameEdit = false;
    SDL_strlcpy(nameBuf, fresh ? "HERESVILLE" : CityName, 19);
    nameLen = (int)strlen(nameBuf);
    nameLevel = fresh ? 0 : GameLevel;
    if (fresh) screen = SCR_LEVEL; else window = WIN_NAME;
}
static void stop_typing(void) { if (nameEdit) SDL_StopTextInput(win); nameEdit = false; }
static void accept_name(void) {
    stop_typing();
    if (!nameBuf[0]) strcpy(nameBuf, "HERESVILLE");
    if (nameNew) { start_new(nameLevel); return; }
    SDL_strlcpy(CityName, nameBuf, sizeof CityName);
    GameLevel = nameLevel;
    window = WIN_NONE;
}
static void open_year(void) {
    window = WIN_YEAR;
    snprintf(nameBuf, sizeof nameBuf, "%ld", (long)(1900 + CityTime / 48));
    nameLen = (int)strlen(nameBuf);
    nameEdit = true;
    SDL_StartTextInput(win);
}
static void accept_year(void) {
    int y = atoi(nameBuf);
    stop_typing();
    window = WIN_NONE;
    if (y < 1900 || y > 9999) { show_message("The year must be 1900 to 9999."); return; }
    CityTime = (y - 1900) * 48 + CityTime % 48;
}
static void start_editor(void) {
    editing = true; edTool = 0; edFill = false; window = WIN_NONE; menu = -1; movingWin = -1;
    ed_begin();
    raise_win(W_EDIT);
    if (as.edit_title.px) screen = SCR_EDTITLE;
}
static void editor_pick(int m, int i) {
    uint16_t seed = (uint16_t)SDL_GetTicksNS();
    if (m == 0) switch (i) {
        case 0: editing = false; break;
        case 1: ask_load(); break;
        case 2: ask_save(); break;
        case 3: editing = false; screen = SCR_TITLE; break;
        case 4: quit = true; break;
    }
    if (m == 1) {
        switch (i) {
        case 0: ed_clear(); break;
        case 1: ed_clear_unnatural(); break;
        case 2: ed_random(seed); break;
        case 3: ed_smooth(false, true); break;
        case 4: ed_smooth(true, false); break;
        case 5: ed_smooth(true, true); break;
        case 6: ed_island(seed); break;
        case 7: if (!ed_undo()) show_message("Nothing to undo."); break;
        }
        if (i < 3 || i == 6) ClearSprites();
        CityChanged = true;
    }
    if (m == 2) { if (i == 0) open_name(false); if (i == 1) open_year(); if (i == 2) SoundOn = !SoundOn; }
}
static void close_win(int id) { if (id > W_EDIT || (id == W_EDIT && !cfg.panel)) wins[id].open = false; }
static void toggle_win(int id) { if (wins[id].open && front_win() == id) wins[id].open = false; else raise_win(id); }
static void menu_pick(int m, int i) {
    if (editing) { editor_pick(m, i); return; }
    static const int bits[6] = {2, 4, 8, 0x10, 0x20, 0x40};
    Options o = cfg.opt;
    switch (m) {
    case 0:
        if (i == 0) open_name(true);
        if (i == 1) screen = SCR_SCENARIO;
        if (i == 2) ask_load();
        if (i == 3) ask_save();
        if (i == 4) screen = SCR_TITLE;
        if (i == 5) save_options();
        if (i == 6) start_editor();
        if (i == 7) quit = true;
        break;
    case 1:
        *option[i] = !*option[i];
        if (i == 5 && !(playing = audio_music(playing))) show_message("Music is off, or this copy of the game has none.");
        break;
    case 2:
        if (i < 6) { MenuDisaster |= bits[i]; break; }
        o.green_monster = !o.green_monster;
        set_options(&o);
        break;
    case 3:
        switch (i) {
        case 0: toggle_win(W_MAPS); break;
        case 1: toggle_win(W_GRAPHS); break;
        case 2: open_budget(); break;
        case 3: raise_win(W_EDIT); break;
        case 4: window = WIN_EVAL; break;
        case 5: tool = T_QUERY; break;
        case 6: close_win(front_win()); break;
        case 7: if (front_win() >= 0) lower_win(front_win()); break;
        case 8: reset_windows(); break;
        case 9: cfg.panel = !cfg.panel; reset_windows(); break;
        }
        break;
    case 4: SimSpeed = i; break;
    case MENU_GRAPHICS:
        if (i < GFX_COUNT) { set_mode(i); break; }
        o.classic_screens = !o.classic_screens;
        set_options(&o);
        break;
    case MENU_SET:
        if (i < SET_COUNT) o.set = i; else o.sets_v110 = !o.sets_v110;
        set_options(&o);
        break;
    case MENU_SOUND: o.sound = i; set_options(&o); break;
    }
}
static int menu_items(int m) { int n = 0; while (n < 11 && menu_list()[m].item[n]) n++; return n; }

/* ---- drawing ---- */
static void draw_tile(int t, int x, int y) {
    if (t < 0 || t >= 960) t = 0;
    ui_blit_part(&as.tiles, t % 32 * 16, t / 32 * as.th, 16, as.th, x, y);
}
static void draw_city(void) {
    static const int sheet[SP_COUNT] = {0, SH_TRAIN, SH_COPTER, SH_PLANE, SH_SHIP, SH_MONSTER, SH_TORNADO, SH_EXPLOSION};
    int ox = viewX, oy = viewY;
    if (SDL_GetTicks() < shakeUntil) { ox += rand() % 9 - 4; oy += rand() % 9 - 4; }
    ui_clip(VX, VY, VW, VH);
    ui_fill(VX, VY, VW, VH, BLACK);
    for (int x = ox / 16; x <= (ox + VW) / 16; x++) for (int y = oy / as.th; y <= (oy + VH) / as.th; y++)
        if (TestBounds(x, y)) draw_tile(TileShown(x, y), VX + x * 16 - ox, VY + y * as.th - oy);
    for (int i = 1; i < SP_COUNT; i++) {
        const Sheet *s = &as.sheet[sheet[i]];
        int f = SpFrame[i] - 1;
        if (i == SP_TRAIN && Train8) { if (f == 4) continue; if (f > 4) f--; }     /* frame 5 is the hidden train */
        if (f < 0 || f >= s->count || !s->frame[f].px) continue;
        const Image *m = &s->frame[f];
        ui_blit(m, VX + SpX[i] - ox + (16 - m->w) / 2, VY + SpY[i] * as.th / 16 - oy + (as.th - m->h) / 2);
    }
    if (!window && menu < 0 && on_city(mx, my)) {
        int n = editing ? 1 : tools[tool].size, off = (n - 1) / 2, tx = ((int)mx - VX + viewX) / 16, ty = ((int)my - VY + viewY) / as.th;
        if (n < 1) n = 1;
        ui_outline(VX + (tx - off) * 16 - viewX - 1, VY + (ty - off) * as.th - viewY - 1, n * 16 + 2, n * as.th + 2, WHITE);
        ui_outline(VX + (tx - off) * 16 - viewX - 2, VY + (ty - off) * as.th - viewY - 2, n * 16 + 4, n * as.th + 4, BLACK);
    }
    ui_clip(0, 0, CW, CH);
}
/* Where things sit in each mode's pictures, in canvas pixels from the picture's corner. */
typedef struct { int x[3], w[3], y[2], h, grid[5]; int barX[3], bandTop, bandEnd, barMax; } Place;
static const Place place[GFX_COUNT] = {     /* title buttons new/load/scenario; scenario grid: x, column width, top, middle, end */
    {{93, 317, 207}, {219, 220, 220}, {181, 221}, 34, {0, 160, 45, 196, 348}, {7, 21, 33}, 16, 23, 15},     /* EGA */
    {{93, 317, 207}, {219, 220, 220}, {181, 221}, 34, {0, 160, 45, 196, 348}, {7, 21, 33}, 16, 23, 15},     /* VGA */
    {{98, 320, 212}, {218, 218, 218}, {204, 244}, 34, {0, 160, 64, 232, 400}, {8, 22, 36}, 12, 19, 11},     /* MCGA */
    {{98, 320, 212}, {218, 218, 218}, {204, 244}, 34, {0, 160, 64, 232, 400}, {8, 22, 36}, 12, 19, 11},     /* EGA 320x200 */
    {{98, 320, 212}, {218, 218, 218}, {204, 244}, 34, {0, 160, 64, 232, 400}, {8, 22, 36}, 12, 19, 11},     /* Tandy */
    {{85, 308, 198}, {219, 220, 220}, {176, 216}, 36, {25, 147, 62, 226, 400}, {9, 23, 37}, 9, 16, 7},      /* CGA */
    {{93, 317, 207}, {219, 220, 220}, {167, 207}, 34, {2, 158, 42, 197, 348}, {9, 24, 37}, 16, 25, 13},     /* mono */
};
/* Classic's own screens */
static const Place ega_new  = {{219, 432, 295}, {206, 161, 222}, {195, 233}, 31, {0, 160, 45, 196, 350}, {0, 0, 0}, 0, 0, 0};
static const Place vga_new  = {{219, 432, 295}, {206, 161, 222}, {243, 281}, 31, {0, 160, 45, 196, 350}, {0, 0, 0}, 0, 0, 0};
static const Place mcga_new = {{218, 432, 294}, {208, 168, 224}, {220, 264}, 40, {0, 160, 68, 236, 400}, {0, 0, 0}, 0, 0, 0};
static const Place *new_place(int mode) { return mode == GFX_MCGA ? &mcga_new : mode == GFX_VGA ? &vga_new : &ega_new; }
static const Place *intro_place(void) { return as.intro_new ? new_place(as.intro_mode) : &place[as.intro_mode]; }
static const Place *scenario_place(void) { return as.scenario_new ? new_place(as.scenario_mode) : &place[as.scenario_mode]; }
static int screen_y(const Image *m) { return (CH - m->h) / 2; }
static void bar(int x, int v, int lim, int colour) {
    const Place *p = &place[as.mode];
    int h = v * p->barMax / lim;
    if (h > p->barMax) h = p->barMax;
    if (h < -p->barMax) h = -p->barMax;
    if (as.bw) colour = WHITE;
    if (h > 0) ui_fill(RCIX + x, RCIY + p->bandTop - h, 4, h, colour);
    if (h < 0) ui_fill(RCIX + x, RCIY + p->bandEnd, 4, -h, colour);
}
static void draw_minimap(void) {
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        int t = Map[x][y] & LOMASK;
        if (t >= 960) t = 0;
        canvas[(MMY + y) * CW + MMX + x] = as.mini.px[(t / 32 * 3 + 1) * as.mini.w + t % 32 * 3 + 1] | 0xFF000000u;
    }
    ui_outline(MMX - 1, MMY - 1, WX + 2, WY + 2, WHITE);
    ui_clip(MMX, MMY, WX, WY);
    if (as.bw) ui_invert(MMX + viewX / 16, MMY + viewY / as.th, VW / 16, VH / as.th);
    else ui_outline(MMX + viewX / 16, MMY + viewY / as.th, VW / 16, VH / as.th, YELLOW);
    ui_clip(0, 0, CW, CH);
}
static const char *message_text(void) {
    if (message[0] && SDL_GetTicks() < messageUntil) return message;
    int n = msg_current();
    return n && n <= MSG_MAX && as.message[n] ? as.message[n] : "";
}
static void draw_palette(void) {
    const Sheet *tb = &as.sheet[SH_TOOLBOX], *rc = &as.sheet[SH_RCI];
    if (editing) {
        static const char *const label[7] = {"Dirt", "Trees", "Water", "Channel", "Fill", "Undo", "Smooth"};
        int h = as.tbar.px ? as.tbar.h : 182, w = as.tbar.px ? as.tbar.w : 56;
        if (as.tbar.px) ui_blit(&as.tbar, TBX, TBY);
        for (int i = 0; i < 7; i++) {
            int y = TBY + h * i / 7, hh = h / 7;
            if (!as.tbar.px) { ui_frame(TBX, y, w, hh); ui_text(TBX + 1, y + hh / 2 - 7, BLACK, "%s", label[i]); }
            if (i != edTool && !(i == 4 && edFill)) continue;
            if (as.bw) ui_invert(TBX, y, w, hh);
            else { ui_outline(TBX, y, w, hh + 1, YELLOW); ui_outline(TBX + 1, y + 1, w - 2, hh - 1, YELLOW); }
        }
        return;
    }
    if (tb->count) ui_blit(&tb->frame[0], TBX, TBY);
    for (int i = 0; i < 14; i++)
        if (palette_tool[i] == tool || (i == 11 && tool == T_NUCLEAR)) {
            int w = tool_w(), y = tool_h() * (i / 2) / 7, h = tool_h() / 7;
            if (as.bw) ui_invert(TBX + i % 2 * w / 2, TBY + y, w / 2, h);
            else ui_outline(TBX + i % 2 * w / 2, TBY + y, w / 2, h + 1, YELLOW);
        }
    if (rc->count) ui_blit(&rc->frame[0], RCIX, RCIY);
    const int *bx = place[as.mode].barX;
    bar(bx[0], CValve, 1500, BLUE); bar(bx[1], RValve, 2000, GREEN); bar(bx[2], IValve, 1500, BROWN);
}
static void draw_panel(void) {              /* the side panel layout */
    ui_fill(0, VY, VX, CH - VY, DGREY);
    ui_fill(0, 16, CW, 16, BLACK);
    const char *m = message_text();
    ui_text(8, 17, *m ? YELLOW : LGREY, "%s", m);
    ui_text(540, 17, LCYAN, "%-11.11s", CityName);
    if (SimSpeed == 0) ui_text(480, 17, LRED, "PAUSED");
    draw_palette();
    if (editing) { draw_minimap(); return; }
    ui_text(64, 86, LCYAN, "Pop.");
    ui_text(64, 100, WHITE, "%ld", (long)CityPop);
    ui_text(64, 122, LCYAN, "Score");
    ui_text(64, 136, WHITE, "%d", CityScore);
    ui_text(64, 158, LCYAN, "Level");
    ui_text(64, 172, WHITE, "%s", levelName[GameLevel]);
    ui_text(4, 224, YELLOW, "%s", toolName[tool]);
    if (tool) ui_text(4, 240, WHITE, "$%d", tools[tool].cost);
    draw_minimap();
}
static void draw_title(int id, const char *text) {          /* frame and title bar; the bar is filled on the front window */
    const Win *w = &wins[id];
    bool front = front_win() == id;
    ui_fill(w->x, w->y, w->w, w->h, LGREY);
    ui_outline(w->x, w->y, w->w, w->h, BLACK);
    ui_fill(w->x + 1, w->y + 1, w->w - 2, TITLE_H - 2, front ? BLUE : LGREY);
    ui_fill(w->x, w->y + TITLE_H - 1, w->w, 1, BLACK);
    int len = (int)strlen(text);
    ui_text(w->x + (w->w - len * 8) / 2, w->y + 1, front ? WHITE : BLACK, "%s", text);
    if (id != W_EDIT) ui_outline(w->x + 4, w->y + 4, 8, 8, front ? WHITE : BLACK);      /* close box */
}
static void draw_edit(void) {
    const Win *w = &wins[W_EDIT];
    char t[80];
    snprintf(t, sizeof t, "%s%.18s   %s %ld   $%ld%s", editing ? "Terrain: " : "", CityName, month[(CityTime % 48) / 4], (long)(1900 + CityTime / 48),
        (long)TotalFunds, SimSpeed || editing ? "" : "   PAUSED");
    draw_title(W_EDIT, t);
    ui_fill(w->x + 1, w->y + TITLE_H, w->w - 2, TITLE_H - 1, BLACK);
    ui_text(w->x + 8, w->y + TITLE_H + 1, YELLOW, "%.50s", message_text());
    if (!editing) {
        char c[40];
        if (tool) snprintf(c, sizeof c, "%s $%d", toolName[tool], tools[tool].cost); else snprintf(c, sizeof c, "%s", toolName[tool]);
        ui_text(w->x + w->w - 8 - (int)strlen(c) * 8, w->y + TITLE_H + 1, LCYAN, "%s", c);
    }
    ui_clip(w->x + 1, w->y + TITLE_H * 2, w->w - 2, w->h - TITLE_H * 2 - 1);
    draw_palette();
    ui_clip(0, 0, CW, CH);
    draw_city();
    int y = w->y + w->h - SCROLL_H, sw = VW - SCROLL_H - 2;         /* scroll bar and size corner */
    ui_fill(VX, y, VW, SCROLL_H, WHITE);
    ui_outline(VX, y, VW, SCROLL_H, BLACK);
    ui_fill(VX + sw * viewX / (WX * 16), y + 2, sw * VW / (WX * 16), SCROLL_H - 4, DGREY);
    ui_fill(VX + VW - SCROLL_H, y, SCROLL_H, SCROLL_H, BLACK);
    ui_outline(VX + VW - SCROLL_H + 2, y + 2, SCROLL_H - 4, SCROLL_H - 4, WHITE);
}
static void draw_bar(void) {
    ui_fill(0, 0, CW, 16, LGREY);
    for (int m = 0; m < menu_count(); m++) ui_text(menu_list()[m].x, 1, menu == m && !as.bw ? WHITE : BLACK, "%s", menu_list()[m].title);
    if (menu >= 0 && as.bw) ui_invert(menu_list()[menu].x - 2, 0, (int)strlen(menu_list()[menu].title) * 8 + 4, 16);
    ui_text(472, 1, BLACK, "%s %ld $%ld", month[(CityTime % 48) / 4], (long)(1900 + CityTime / 48), (long)TotalFunds);
}
static bool menu_marked(int m, int i) {
    if (editing) return m == 2 && i == 2 && SoundOn;
    if (m == MENU_OPTIONS) return *option[i];
    if (m == MENU_SPEED) return SimSpeed == i;
    if (m == MENU_WINDOWS) return i == 9 ? cfg.panel : i == 0 ? wins[W_MAPS].open : i == 1 && wins[W_GRAPHS].open;
    if (m == MENU_DISASTERS) return i == 6 && as.opt.green_monster;
    if (m == MENU_GRAPHICS) return i < GFX_COUNT ? as.opt.mode == i : cfg.opt.classic_screens;
    if (m == MENU_SET) return i < SET_COUNT ? as.opt.set == i : cfg.opt.sets_v110;
    return m == MENU_SOUND && as.opt.sound == i;
}
static void draw_menu(void) {
    if (menu < 0) return;
    int n = menu_items(menu), x = menu_list()[menu].x - 4;
    ui_frame(x, 16, 176, n * 16 + 6);
    for (int i = 0; i < n; i++) {
        bool over = mx >= x && mx < x + 176 && (int)my >= 19 + i * 16 && (int)my < 35 + i * 16;
        if (over) ui_fill(x + 2, 19 + i * 16, 172, 16, BLUE);
        bool on = menu_marked(menu, i);
        ui_text(x + 6, 20 + i * 16, over ? WHITE : BLACK, "%c %s", on ? '*' : ' ', menu_list()[menu].item[i]);
    }
}
/* budget window */
enum { BX = 150, BY = 70, BW = 400, BHT = 250 };
static void draw_budget(void) {
    static const char *const name[3] = {"Fire", "Road", "Police"};
    int32_t fund[3] = {FireFund, RoadFund, PoliceFund}, spend[3] = {FireSpend, RoadSpend, PoliceSpend};
    int pc[3] = {FirePercent, RoadPercent, PolicePercent};
    ui_frame(BX, BY, BW, BHT);
    ui_text(BX + 150, BY + 10, BLUE, "BUDGET %ld", (long)(1900 + CityTime / 48));
    ui_text(BX + 12, BY + 34, BLACK, "          Requested     Paid   Percent");
    for (int r = 0; r < 4; r++) {
        int y = BY + 54 + r * 24;
        if (r < 3) ui_text(BX + 12, y, BLACK, "%-8s  %9ld %8ld    %3d%%", name[r], (long)fund[r], (long)spend[r], pc[r]);
        else ui_text(BX + 12, y, BLACK, "Tax rate                        %3d%%", TaxRate);
        ui_fill(BX + 320, y - 2, 28, 18, WHITE); ui_text(BX + 330, y, BLACK, "-");
        ui_fill(BX + 356, y - 2, 28, 18, WHITE); ui_text(BX + 366, y, BLACK, "+");
    }
    ui_text(BX + 12, BY + 158, BLACK, "Taxes collected   $%ld", (long)TaxFund);
    ui_text(BX + 12, BY + 174, BLACK, "Cash flow         $%ld", (long)(TaxFund - BudgetRequest));
    ui_text(BX + 12, BY + 190, BLACK, "Current funds     $%ld", (long)TotalFunds);
    ui_fill(BX + 150, BY + 216, 100, 22, GREEN); ui_text(BX + 164, BY + 220, WHITE, "Continue");
    ui_text(BX + 262, BY + 220, DGREY, "right click 10");
}
static void close_budget(void) {
    budget_end(budgetFromMenu);
    window = WIN_NONE; budgetShown = false;
}
static void draw_eval(void) {
    static const char *const prob[8] = {"Crime", "Pollution", "Housing costs", "Taxes", "Traffic", "Unemployment", "Fires", ""};
    ui_frame(170, 80, 360, 220);
    ui_text(290, 90, BLUE, "CITY EVALUATION");
    ui_text(186, 118, BLACK, "Is the mayor doing");
    ui_text(186, 132, BLACK, "a good job?");
    ui_text(186, 152, BLACK, "YES %3d%%  NO %3d%%", CityYes, CityNo);
    ui_text(186, 176, BLACK, "Worst problems");
    for (int i = 0; i < 4; i++)
        if (CityPop && ProblemOrder[i] < 7) ui_text(186, 194 + i * 16, RED, "%-14s%3d%%", prob[ProblemOrder[i]], ProblemVotes[ProblemOrder[i]]);
    ui_text(350, 118, BLACK, "Population %10ld", (long)CityPop);
    ui_text(350, 136, BLACK, "Change     %10ld", (long)DeltaCityPop);
    ui_text(350, 154, BLACK, "Value $%14ld", (long)CityAssValue);
    ui_text(350, 172, BLACK, "Category %12s", className[CityClass]);
    ui_text(350, 190, BLACK, "Level    %12s", levelName[GameLevel]);
    ui_text(350, 208, BLACK, "Score    %12d", CityScore);
    ui_text(350, 226, BLACK, "Change   %12d", DeltaCityScore);
    ui_text(290, 276, DGREY, "click to close");
}
/* Map numbers are button numbers; 9 and 10 are the second maps of the people and city hall buttons. */
static const char *const mapName[11] = {"City Form", "Power Grid", "Transportation", "Population Density", "Traffic Density", "Pollution Map",
    "Crime Map", "Land Value", "Police Protection", "Population Growth", "Fire Protection"};
static int map_level(int x, int y) {
    switch (mapMode) {
    case 3: return PopDensity[x >> 1][y >> 1];
    case 4: return TrfDensity[x >> 1][y >> 1];
    case 5: return PollutionMem[x >> 1][y >> 1];
    case 6: return CrimeMem[x >> 1][y >> 1];
    case 7: return LandValueMem[x >> 1][y >> 1];
    case 8: return PoliceMapEffect[x >> 3][y >> 3] / 4;
    case 10: return FireRate[x >> 3][y >> 3] / 4;
    }
    return 0;
}
static int map_x(void) { return wins[W_MAPS].x + map_strip(); }
static int map_y(void) { const Image *m = sheet_image(SH_MAPBTN); return wins[W_MAPS].y + TITLE_H + 3 + (m && map_cols() == 9 ? m->h + 4 : 0); }
static int map_button(void) { return mapMode < 9 ? mapMode : mapMode == 9 ? 3 : 8; }
static void button_rect(const Image *m, int i, int cols, int rows, int *r) {
    r[0] = m->w * (i % cols) / cols; r[1] = m->h * (i / cols) / rows; r[2] = m->w / cols; r[3] = m->h / rows;
}
static void mark(int x, int y, const int *r) {
    if (as.bw) ui_invert(x + r[0] + 2, y + r[1] + 2, r[2] - 4, r[3] - 4);
    else { ui_outline(x + r[0], y + r[1], r[2], r[3], YELLOW); ui_outline(x + r[0] + 1, y + r[1] + 1, r[2] - 2, r[3] - 2, YELLOW); }
}
static void map_shade(int px, int py, int l) {              /* black and white: more white means a higher value */
    ui_fill(px, py, 3, 3, BLACK);
    for (int i = 0; i < 9 && l > 0; i++)
        if (l > 3 || (l == 3 && i != 4) || (l == 2 && !(i & 1)) || (l == 1 && i == 4)) ui_fill(px + i % 3, py + i / 3, 1, 1, WHITE);
}
static void draw_maps(void) {
    const Win *w = &wins[W_MAPS];
    const Image *m = sheet_image(SH_MAPBTN);
    int X = map_x(), Y = map_y(), cols = map_cols(), rows = (9 + cols - 1) / cols, r[4];
    draw_title(W_MAPS, mapName[mapMode]);
    if (m) {
        ui_blit(m, w->x + 3, w->y + TITLE_H + 2);
        button_rect(m, map_button(), cols, rows, r);
        mark(w->x + 3, w->y + TITLE_H + 2, r);
    }
    const Image *lg = mapMode == 9 ? sheet_image(SH_POSNEG) : sheet_image(SH_MAXMIN);
    if (lg && mapMode > 2) ui_blit(lg, w->x + 4, w->y + w->h - lg->h - 3);
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        int t = Map[x][y] & LOMASK, px = X + x * 3, py = Y + y * 3;
        if (t >= 960) t = 0;
        if (mapMode == 2 && (t >= 240 || (t >= 207 && t <= 220) || t == 223)) t = 0;
        ui_blit_part(&as.mini, t % 32 * 3, t / 32 * 3, 3, 3, px, py);
        if (mapMode == 1 && (Map[x][y] & CONDBIT)) {
            bool on = Map[x][y] & PWRBIT;
            if (as.bw) map_shade(px, py, on ? 4 : 1); else ui_fill(px, py, 3, 3, on ? LRED : LBLUE);
        } else if (mapMode == 9) {
            int v = RateOGMem[x >> 3][y >> 3];
            if (as.bw) map_shade(px, py, v > 100 ? 4 : v > 20 ? 3 : v < -100 ? 0 : v < -20 ? 1 : 2);
            else if (v > 20 || v < -20) ui_fill(px, py, 3, 3, v > 100 ? BLUE : v > 0 ? LCYAN : v > -100 ? YELLOW : RED);
        } else if (mapMode > 2) {
            int v = map_level(x, y);
            if (as.bw) map_shade(px, py, v / 50);
            else if (v >= 50) ui_fill(px, py, 3, 3, v < 100 ? LCYAN : v < 150 ? MAGENTA : v < 200 ? LRED : RED);
        }
    }
    ui_clip(X, Y, WX * 3, WY * 3);
    ui_outline(X + viewX * 3 / 16, Y + viewY * 3 / as.th, VW * 3 / 16, VH * 3 / as.th, WHITE);
    ui_clip(0, 0, CW, CH);
}
static void click_maps(void) {
    const Win *w = &wins[W_MAPS];
    const Image *m = sheet_image(SH_MAPBTN);
    int X = map_x(), Y = map_y(), cols = map_cols(), rows = (9 + cols - 1) / cols, r[4];
    for (int i = 0; m && i < 9; i++) {
        button_rect(m, i, cols, rows, r);
        int bx = w->x + 3 + r[0], by = w->y + TITLE_H + 2 + r[1];
        if (mx < bx || mx >= bx + r[2] || my < by || my >= by + r[3]) continue;
        if (i == 3 && mapMode == 3) mapMode = 9;
        else if (i == 8 && mapMode == 8) mapMode = 10;
        else mapMode = i;
        return;
    }
    if (mx >= X && mx < X + WX * 3 && my >= Y && my < Y + WY * 3) { centre(((int)mx - X) / 3, ((int)my - Y) / 3); clamp_view(); }
}
/* ---- graphs (tools-budget-terrain.md section 8) ---- */
static void draw_graphs(void) {
    static const int colour[6] = {YELLOW, LRED, CYAN, BROWN, LMAGENTA, MAGENTA};
    static const char *const name[6] = {"Population", "Crime", "Commerce", "Cash Flow", "Industry", "Pollution"};
    const int16_t *his[6] = {ResHis, CrimeHis, ComHis, MoneyHis, IndHis, PollutionHis};
    const Win *w = &wins[W_GRAPHS];
    const Image *m = sheet_image(SH_GRAPHBTN);
    int r[4], from = graphLong ? 120 : 0, X = w->x + (m ? m->w : 51) + 8, Y = w->y + TITLE_H + 2, pw = 241, ph = 84, big = 128;
    draw_title(W_GRAPHS, "Graphs");
    if (m) {
        ui_blit(m, w->x + 3, w->y + TITLE_H + 2);
        for (int i = 0; i < 8; i++) {
            button_rect(m, i, 2, 4, r);
            if (i < 6 ? graphOn[i] : graphLong == (i == 7)) mark(w->x + 3, w->y + TITLE_H + 2, r);
        }
    }
    ui_fill(X, Y, pw, ph, BLACK);
    for (int i = from; i < from + 120; i++) {
        if (ResHis[i] > big) big = ResHis[i];
        if (ComHis[i] > big) big = ComHis[i];
        if (IndHis[i] > big) big = IndHis[i];
    }
    int phase = graphLong ? (int)(4 - CityTime / 48 % 4) : (int)(4 - (CityTime >> 4) % 4);
    for (int p = 0; p < 40; p++) {
        int x = X + p * (pw - 1) / 39;
        if ((p + 4 - phase) % 4 == 0) ui_fill(x, Y, 1, ph, DGREY);
        else { ui_fill(x, Y, 1, 4, DGREY); ui_fill(x, Y + ph - 4, 1, 4, DGREY); }
    }
    ui_clip(X, Y, pw, ph);
    for (int s = 0; s < 6; s++) {
        int px = 0, py = 0;
        if (!graphOn[s]) continue;
        for (int p = 0; p < 40; p++) {                      /* the newest entry is number 0, on the right */
            const int16_t *h = his[s] + from + (39 - p) * 3;
            int avg = (h[0] + h[1] + h[2]) / 3, x = X + p * (pw - 1) / 39, y = Y + ph - 1 - avg * (ph - 6) / (s == 3 ? 256 : big);
            if (y < Y + 1) y = Y + 1;
            if (y > Y + ph - 1) y = Y + ph - 1;
            for (int i = p ? px : x; i <= x; i++) {
                int at = p && x > px ? py + (y - py) * (i - px) / (x - px) : y, next = p && x > px && i < x ? py + (y - py) * (i + 1 - px) / (x - px) : at;
                int lo = at < next ? at : next, hi = at < next ? next : at;
                if (!as.bw || s < 2 || (i / (s < 4 ? 4 : 2)) & 1) ui_fill(i, lo - 1, 1, hi - lo + 2, as.bw ? WHITE : colour[s]);
            }
            px = x; py = y;
        }
    }
    ui_clip(0, 0, CW, CH);
    long year = 1900 + CityTime / 48;
    ui_text(X, Y + ph + 2, BLACK, "%ld", year - (graphLong ? 120 : 10));
    ui_text(X + pw - 32, Y + ph + 2, BLACK, "%ld", year);
    int on = 0, last = 0;
    for (int s = 0; s < 6; s++) if (graphOn[s]) { on++; last = s; }
    ui_text(X + 40, Y + ph + 2, BLACK, "%s", !on ? "Choose what to show" : on == 1 ? name[last] : graphLong ? "Last 120 years" : "Last 10 years");
}
static void click_graphs(void) {
    const Win *w = &wins[W_GRAPHS];
    const Image *m = sheet_image(SH_GRAPHBTN);
    for (int i = 0, r[4]; m && i < 8; i++) {
        button_rect(m, i, 2, 4, r);
        int bx = w->x + 3 + r[0], by = w->y + TITLE_H + 2 + r[1];
        if (mx < bx || mx >= bx + r[2] || my < by || my >= by + r[3]) continue;
        if (i < 6) graphOn[i] = !graphOn[i]; else graphLong = i == 7;
    }
}
/* ---- city name and level, game year ---- */
enum { NX = 240, NY = 130, NW = 176, NH = 220 };
static void draw_name(void) {
    ui_frame(NX, NY, NW, NH);
    ui_text(NX + 12, NY + 10, BLUE, "SIMCITY city name:");
    ui_fill(NX + 12, NY + 28, NW - 24, 18, WHITE);
    ui_text(NX + 14, NY + 30, BLACK, "%s%s", nameBuf, nameEdit && SDL_GetTicks() / 400 % 2 ? "_" : "");
    ui_text(NX + 12, NY + 62, BLUE, "Game Play Level");
    for (int i = 0; i < 3; i++) {
        static const int f[3] = {20000, 10000, 5000};
        ui_outline(NX + 14, NY + 86 + i * 28, 12, 12, BLACK);
        if (i == nameLevel) ui_fill(NX + 17, NY + 89 + i * 28, 6, 6, BLACK);
        ui_text(NX + 34, NY + 85 + i * 28, BLACK, "%-7s", levelName[i]);
        if (nameNew) ui_text(NX + 98, NY + 85 + i * 28, DGREY, "$%d", f[i]);
    }
    ui_fill(NX + NW - 64, NY + NH - 34, 48, 22, GREEN); ui_text(NX + NW - 48, NY + NH - 30, WHITE, "OK");
}
static void click_name(void) {
    if (mx < NX || mx >= NX + NW || my < NY || my >= NY + NH) return;
    stop_typing();
    if (my >= NY + 26 && my < NY + 48) { nameEdit = true; SDL_StartTextInput(win); }
    for (int i = 0; i < 3; i++) if (my >= NY + 80 + i * 28 && my < NY + 104 + i * 28) nameLevel = i;
    if (mx >= NX + NW - 64 && mx < NX + NW - 16 && my >= NY + NH - 34 && my < NY + NH - 12) accept_name();
}
static void key_name(SDL_Keycode k) {
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { if (window == WIN_YEAR) accept_year(); else accept_name(); return; }
    if (k == SDLK_ESCAPE) { stop_typing(); if (window == WIN_NONE) screen = SCR_TITLE; window = WIN_NONE; return; }
    if (nameEdit) { if (k == SDLK_BACKSPACE && nameLen) nameBuf[--nameLen] = 0; return; }
    if (k == SDLK_SPACE) { nameEdit = true; SDL_StartTextInput(win); }
    if (k == SDLK_E) nameLevel = 0;
    if (k == SDLK_M) nameLevel = 1;
    if (k == SDLK_H) nameLevel = 2;
    if (k == SDLK_O) accept_name();
}
static void type_text(const char *t) {
    int lim = window == WIN_YEAR ? 4 : 18;
    if (!nameEdit) return;
    for (; *t; t++) {
        if (nameLen >= lim || *t < 32 || *t > 126 || (window == WIN_YEAR && (*t < '0' || *t > '9'))) continue;
        if (window != WIN_YEAR && !strcmp(nameBuf, "HERESVILLE")) nameLen = 0;       /* typing replaces the default name */
        nameBuf[nameLen++] = (char)SDL_toupper(*t);
        nameBuf[nameLen] = 0;
    }
}
static void draw_year(void) {
    ui_frame(220, 180, 200, 90);
    ui_text(236, 192, BLUE, "Game year");
    ui_fill(236, 212, 80, 18, WHITE);
    ui_text(238, 214, BLACK, "%s%s", nameBuf, SDL_GetTicks() / 400 % 2 ? "_" : "");
    ui_text(236, 244, DGREY, "Return: OK");
}
static void draw_notice(void) {
    ui_frame(160, 140, 440, 110);
    for (int i = 0; i < 3; i++) ui_text(180, 156 + i * 18, i ? BLACK : BLUE, "%s", notice[i]);
    ui_text(330, 228, DGREY, "click to close");
}
static void draw(void) {
    ui_clip(0, 0, CW, CH);
    ui_fill(0, 0, CW, CH, BLACK);
    switch (screen) {
    case SCR_LOGO: ui_blit(&as.logo, (CW - as.logo.w) / 2, (CH - as.logo.h) / 2); break;
    case SCR_TITLE:
        ui_blit(&as.intro, 0, screen_y(&as.intro));
        if (SDL_GetTicks() < messageUntil) ui_text(8, CH - 18, LGREY, "%s", message);
        break;
    case SCR_SCENARIO: ui_blit(&as.scenario, 0, screen_y(&as.scenario)); ui_text(8, CH - 18, LGREY, "Esc: back  %s", message); break;
    case SCR_LEVEL:
        ui_blit(&as.intro, 0, screen_y(&as.intro));
        draw_name();
        break;
    case SCR_EDTITLE: ui_blit(&as.edit_title, 0, screen_y(&as.edit_title)); break;
    case SCR_CITY:
        if (cfg.panel) { draw_city(); draw_panel(); }
        else ui_fill(0, 0, CW, CH, as.bw ? BLACK : DGREY);
        for (int i = 0; i < W_COUNT; i++) {
            if (!wins[zorder[i]].open) continue;
            if (zorder[i] == W_EDIT && !cfg.panel) draw_edit();
            if (zorder[i] == W_MAPS) draw_maps();
            if (zorder[i] == W_GRAPHS) draw_graphs();
        }
        draw_bar(); draw_menu();
        if (window == WIN_NAME) draw_name();
        if (window == WIN_YEAR) draw_year();
        if (window == WIN_BUDGET) draw_budget();
        if (window == WIN_EVAL) draw_eval();
        if (window == WIN_NOTICE) draw_notice();
        if (window == WIN_POSTCARD) ui_blit(&as.postcard, (CW - as.postcard.w) / 2, (CH - as.postcard.h) / 2);
        break;
    }
}

/* ---- running the city ---- */
static void take_messages(void) {
    if (!MessagePort) return;
    int n = abs(MessagePort);
    if (MessagePort == -1) msg_clear();
    else if (n == 100 || n == 200) {
        snprintf(notice[0], 64, n == 100 ? "Scenario won!" : "Scenario lost.");
        snprintf(notice[1], 64, n == 100 ? "You reached the goal in time." : "You did not reach the goal in time.");
        snprintf(notice[2], 64, "You can keep playing this city.");
        if (!window) window = WIN_NOTICE;
        show_message("%s", notice[0]);
    } else msg_add(MessagePort, bios_ticks());
    if (n == 39 && as.postcard.px && !window) window = WIN_POSTCARD;        /* a megalopolis */
    if (CrashX >= 0 && AutoGoto && n >= 20 && n <= 43 && n != 41) { centre(CrashX, CrashY); clamp_view(); }
    CrashX = -1;
    MessagePort = 0;
}
static void run_city(Uint64 now) {
    if (window == WIN_BUDGET || menu >= 0 || screen != SCR_CITY || editing) return;
    if (now - lastSprite >= (Uint64)((frequent ? 4 : 18) * TICK_MS)) {     /* docs: every 4 or 18 BIOS ticks, whatever the game speed */
        lastSprite = now;
        MoveSprites();
        if (cfg.anim_all || cfg.panel || front_win() == W_EDIT) {
            AnimFrame++;
            if (SimSpeed) AnimateTiles(viewX / 16, viewY / as.th, VW / 16 + 1, VH / as.th + 1);
        }
    }
    msg_tick(bios_ticks());
    for (int i = 0; i < 6; i++) {
        int w = sim_step(now - lastPass >= (Uint64)sim_delay_ms());
        if (QuakeShake) { QuakeShake = false; shakeUntil = now + 4945; }
        if (w == WAIT_BUDGET) {
            if (!budgetShown) {
                if (!budget_begin(false)) { budget_end(false); continue; }
                budgetShown = true;
                budgetFromMenu = false;
                window = WIN_BUDGET;
            }
            break;
        }
        take_messages();
        if (w == WAIT_NONE) { lastPass = now; continue; }
        break;
    }
    take_messages();
}

/* ---- input ---- */
static void query(int x, int y) {
    int t = Map[x][y] & LOMASK;
    show_message("%d,%d tile %d%s  value %d crime %d pollution %d traffic %d pop %d", x, y, t,
        Map[x][y] & CONDBIT ? (Map[x][y] & PWRBIT ? " powered" : " no power") : "",
        LandValueMem[x >> 1][y >> 1], CrimeMem[x >> 1][y >> 1], PollutionMem[x >> 1][y >> 1], TrfDensity[x >> 1][y >> 1], PopDensity[x >> 1][y >> 1]);
}
static void use_tool(bool drag) {
    if (!on_city(mx, my)) return;
    int x = ((int)mx - VX + viewX) / 16, y = ((int)my - VY + viewY) / as.th;
    if (!TestBounds(x, y) || (drag && x == lastTX && y == lastTY)) return;
    lastTX = x; lastTY = y;
    if (editing) {
        static const int tile[4] = {DIRT, WOODS | BURNBIT | BULLBIT, RIVER, CHANNEL};
        if (edFill) { if (!drag) { ed_fill(x, y, tile[edTool]); CityChanged = true; } }
        else if (ed_paint(x, y, tile[edTool])) { sound(SND_DOUBLE); CityChanged = true; }
        return;
    }
    if (tool == T_QUERY) { if (!drag) query(x, y); return; }
    if (drag && tool > T_PARK) return;
    int before = (int)TotalFunds, r = PlaceTool(tool, x, y, drag);
    if (r > 1) msg_add(r, bios_ticks());
    else if (TotalFunds != before && tool == T_BULLDOZER) sound(SND_CLICK);     /* the other tools are silent in the original */
}
static void mouse_down(int button) {
    if (screen == SCR_LOGO) { screen = SCR_TITLE; return; }
    if (screen == SCR_EDTITLE) { screen = SCR_CITY; return; }
    if (screen == SCR_TITLE) {
        const Place *p = intro_place();
        int y = (int)my - screen_y(&as.intro);
        bool up = y >= p->y[0] && y < p->y[0] + p->h, low = y >= p->y[1] && y < p->y[1] + p->h;
        if (up && mx >= p->x[0] && mx < p->x[0] + p->w[0]) open_name(true);
        else if (up && mx >= p->x[1] && mx < p->x[1] + p->w[1]) ask_load();
        else if (low && mx >= p->x[2] && mx < p->x[2] + p->w[2]) { message[0] = 0; screen = SCR_SCENARIO; }
        return;
    }
    if (screen == SCR_SCENARIO) {
        const int *g = scenario_place()->grid;
        int y = (int)my - screen_y(&as.scenario), row = y >= g[2] && y < g[3] ? 0 : y >= g[3] && y < g[4] ? 1 : -1;
        int col = mx < g[0] ? -1 : ((int)mx - g[0]) / g[1];
        if (row >= 0 && col >= 0 && col < 4) start_scenario(row * 4 + col);
        return;
    }
    if (screen == SCR_LEVEL) {
        click_name();
        return;
    }
    if (window == WIN_BUDGET) {
        int d = button == SDL_BUTTON_RIGHT ? 10 : 1;
        for (int r = 0; r < 4; r++) {
            int y = BY + 52 + r * 24;
            if (my < y || my >= y + 18) continue;
            if (mx >= BX + 320 && mx < BX + 348) budget_adjust(r, -d);
            if (mx >= BX + 356 && mx < BX + 384) budget_adjust(r, d);
        }
        if (mx >= BX + 150 && mx < BX + 250 && my >= BY + 216 && my < BY + 238) close_budget();
        return;
    }
    if (window == WIN_NAME) { click_name(); return; }
    if (window == WIN_YEAR) return;
    if (window) { window = WIN_NONE; return; }
    if (menu >= 0) {
        int m = menu, x = menu_list()[m].x - 4, i = ((int)my - 19) / 16;
        menu = -1;
        if (my >= 19 && mx >= x && mx < x + 176 && i < menu_items(m)) { menu_pick(m, i); return; }
    }
    if (my < 16) { for (int m = 0; m < menu_count(); m++) if (mx >= menu_list()[m].x - 4 && mx < menu_list()[m].x + (int)strlen(menu_list()[m].title) * 8 + 4) menu = m; return; }
    int id = win_at(mx, my);
    if (id < 0) return;
    if (id != W_EDIT || !cfg.panel) {
        Win *w = &wins[id];
        bool was = front_win() == id;
        raise_win(id);
        if (my < w->y + TITLE_H) {
            if (id != W_EDIT && mx < w->x + 16) { w->open = false; return; }
            movingWin = id; sizingWin = 0; grabX = (int)mx - w->x; grabY = (int)my - w->y;
            return;
        }
        if (id == W_EDIT && my >= w->y + w->h - SCROLL_H && mx >= VX) {
            if (mx >= VX + VW - SCROLL_H) { movingWin = id; sizingWin = 1; grabX = w->x + w->w - (int)mx; grabY = w->y + w->h - (int)my; }
            else { viewX = ((int)mx - VX) * WX * 16 / (VW - SCROLL_H) - VW / 2; clamp_view(); }
            return;
        }
        if (id == W_MAPS) { click_maps(); return; }
        if (id == W_GRAPHS) { click_graphs(); return; }
        if (!was) return;                       /* the first click only brings the city to the front */
    }
    if (in_view(mx, my)) {
        if (button == SDL_BUTTON_LEFT) { lastTX = -1; dragging = true; use_tool(false); } else scrolling = true;
        return;
    }
    if (editing) {
        int h = as.tbar.px ? as.tbar.h : 182, w = as.tbar.px ? as.tbar.w : 56;
        if (mx < TBX || mx >= TBX + w || my < TBY || my >= TBY + h) { if (!cfg.panel) return; }
        else {
            int i = ((int)my - TBY) * 7 / h;
            if (i < 4) edTool = i;
            if (i == 4) edFill = !edFill;
            if (i == 5) editor_pick(1, 7);
            if (i == 6) editor_pick(1, 5);
            return;
        }
    } else if (mx >= TBX && mx < TBX + tool_w() && my >= TBY && my < TBY + tool_h()) {
        int i = ((int)my - TBY) * 7 / tool_h() * 2 + ((int)mx - TBX) * 2 / tool_w();
        if (i == 11) tool = tool == T_COAL ? T_NUCLEAR : T_COAL;     /* the power button switches between the two plants */
        else if (i < 14) tool = palette_tool[i];
        return;
    }
    if (!cfg.panel) return;
    if (mx >= MMX && mx < MMX + WX && my >= MMY && my < MMY + WY) { centre((int)mx - MMX, (int)my - MMY); clamp_view(); }
}
static void mouse_moved(float dx, float dy) {
    if (movingWin >= 0) {
        Win *w = &wins[movingWin];
        if (sizingWin) {
            w->w = (int)mx + grabX - w->x; w->h = (int)my + grabY - w->y;
            if (w->w < 240) w->w = 240;
            if (w->w > CW) w->w = CW;
            if (w->h < 300) w->h = 300;
            if (w->h > CH - 17) w->h = CH - 17;
        } else { w->x = (int)mx - grabX; w->y = (int)my - grabY; }
        place_windows();
        return;
    }
    if (scrolling) { viewX -= (int)dx; viewY -= (int)dy; clamp_view(); }
    if (dragging && !window) use_tool(true);
}
static void key_ctrl(SDL_Keycode k) {
    if (window || screen != SCR_CITY) return;
    if (editing) {
        if (k == SDLK_C) editor_pick(1, 0);
        if (k == SDLK_T) editor_pick(1, 2);
        if (k == SDLK_A) editor_pick(1, 5);
        if (k == SDLK_I) editor_pick(1, 6);
        if (k == SDLK_Z) editor_pick(1, 7);
        return;
    }
    switch (k) {
    case SDLK_M: toggle_win(W_MAPS); break;
    case SDLK_G: toggle_win(W_GRAPHS); break;
    case SDLK_B: open_budget(); break;
    case SDLK_E: raise_win(W_EDIT); break;
    case SDLK_U: window = WIN_EVAL; break;
    case SDLK_C: close_win(front_win()); break;
    case SDLK_H: if (front_win() >= 0) lower_win(front_win()); break;
    case SDLK_T: start_editor(); break;
    }
}
static void key(SDL_Keycode k) {
    static const char code[] = "fund";
    static int at;
    if (screen == SCR_LOGO) { screen = SCR_TITLE; return; }
    if (screen == SCR_EDTITLE) { screen = SCR_CITY; return; }
    if (screen == SCR_LEVEL || window == WIN_NAME || window == WIN_YEAR) { key_name(k); return; }
    if (k == SDLK_G) { set_mode((as.mode + 1) % GFX_COUNT); return; }
    if (k == SDLK_ESCAPE) {
        if (screen != SCR_CITY) screen = SCR_TITLE;
        else if (window == WIN_BUDGET) close_budget();
        else if (window || menu >= 0) { window = WIN_NONE; menu = -1; }
        else if (editing) editing = false;
        else if (front_win() > W_EDIT) wins[front_win()].open = false;
        return;
    }
    if (screen != SCR_CITY || window == WIN_BUDGET) { if (k == SDLK_RETURN && window == WIN_BUDGET) close_budget(); return; }
    if (editing) return;
    at = k == (SDL_Keycode)code[at] ? at + 1 : k == 'f';
    if (at == 4) { at = 0; if (fund_cheat()) show_message("$10,000"); }
    switch (k) {
    case SDLK_0: case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: SimSpeed = (int)(k - SDLK_0); break;
    case SDLK_M: toggle_win(W_MAPS); break;
    case SDLK_E: window = window == WIN_EVAL ? WIN_NONE : WIN_EVAL; break;
    case SDLK_B: open_budget(); break;
    case SDLK_Q: tool = T_QUERY; break;
    }
}
static void scroll_keys(void) {
    if (screen != SCR_CITY || window) return;
    if (dragging && editing) {                  /* dragging past the edge scrolls */
        viewX += mx < VX ? -8 : mx >= VX + VW ? 8 : 0;
        viewY += my < VY ? -8 : my >= VY + VH ? 8 : 0;
        clamp_view();
    }
    const bool *s = SDL_GetKeyboardState(NULL);
    viewX += (s[SDL_SCANCODE_RIGHT] - s[SDL_SCANCODE_LEFT]) * 8;
    viewY += (s[SDL_SCANCODE_DOWN] - s[SDL_SCANCODE_UP]) * 8;
    clamp_view();
}

/* ---- finding the game ---- */
static void SDLCALL folder_done(void *user, const char *const *files, int filter) {
    if (files && files[0]) SDL_strlcpy(dlgPath, files[0], sizeof dlgPath);
    SDL_SetAtomicInt(&dlgReady, files && files[0] ? 1 : 2);
}
static bool load_start(char *e) {
    if (cfg.best) cfg.opt.mode = files_find(&fs, "CVGANTRO.PPF") ? GFX_VGA : GFX_CEGA;     /* VGA needs Classic's 640x480 title */
    if (assets_load(&as, &fs, &cfg.opt, e, sizeof err)) return true;
    Options o = cfg.opt;                                /* the INI asks for art this copy lacks: try the plain set, then EGA */
    o.set = SET_BASE;
    SDL_Log("%s", e);
    if (assets_load(&as, &fs, &o, e, sizeof err)) return true;
    o.mode = GFX_CEGA;
    SDL_Log("%s", e);
    return assets_load(&as, &fs, &o, e, sizeof err);
}
/* ./simcity.ini, then next to the program, then the folder above it (build/..), then the user's settings folder.
   A new one is made in the settings folder: a rebuild does not delete it, and the program's folder may be read-only. */
static void find_ini(void) {
    const char *base = SDL_GetBasePath();
    char p[4][1100], *pref = pref_file("simcity.ini");
    snprintf(p[0], 1100, "simcity.ini");
    snprintf(p[1], 1100, "%ssimcity.ini", base ? base : "");
    snprintf(p[2], 1100, "%s../simcity.ini", base ? base : "");
    snprintf(p[3], 1100, "%s", pref ? pref : p[1]);
    for (int i = 0; i < 4; i++) {
        if (!SDL_GetPathInfo(p[i], NULL)) continue;
        strcpy(iniPath, p[i]);
        return;
    }
    strcpy(iniPath, p[3]);
}
static const char *ini_relative(const char *g) {
    static char p[2200];
    const char *cut = iniPath;
    if (!*g) return NULL;
    if (g[0] == '/' || g[0] == '\\' || g[1] == ':') return g;
    for (const char *s = iniPath; *s; s++) if (*s == '/' || *s == '\\') cut = s + 1;
    snprintf(p, sizeof p, "%.*s%s", (int)(cut - iniPath), iniPath, g);
    return p;
}
static bool try_path(const char *p) {
    return p && *p && files_open(&fs, p, err, sizeof err) && load_start(err);
}
/* Remember the chosen folder in the INI, without saving options that came from the command line. */
static void remember_game(const char *p) {
    static Config c;
    char warn[200];
    config_defaults(&c);
    config_read(&c, iniPath, warn, sizeof warn);
    SDL_strlcpy(c.game, p, sizeof c.game);
    SDL_strlcpy(cfg.game, p, sizeof cfg.game);
    if (!config_write(&c, iniPath)) SDL_Log("Cannot write %s", iniPath);
}
static bool find_game(const char *arg, bool interactive, bool choose) {
    if (arg && !choose) return try_path(arg);                      /* an explicit path is never replaced by another one */
    if (!choose && try_path(SDL_getenv("SIMCITY_PATH"))) return true;
    if (!choose && try_path(ini_relative(cfg.game))) return true;
    char *rf = pref_file("game_path.txt");
    size_t n;
    uint8_t *d = rf ? read_whole_file(rf, &n) : NULL;
    if (d && choose) { free(d); d = NULL; }
    if (d) {
        char p[1024];
        if (n >= sizeof p) n = sizeof p - 1;
        memcpy(p, d, n); p[n] = 0;
        free(d);
        if (try_path(p)) return true;
    }
    if (!interactive) { snprintf(err, sizeof err, "no path to the game was given"); return false; }
    for (;;) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "SimCity files needed",
            "Choose the folder with your own copy of SimCity for DOS (the disk image or the extracted files).", win);
        SDL_SetAtomicInt(&dlgReady, 0);
        SDL_ShowOpenFolderDialog(folder_done, NULL, win, NULL, false);
        SDL_Event e;
        while (!SDL_GetAtomicInt(&dlgReady)) { while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_QUIT) return false; SDL_Delay(20); }
        int r = SDL_SetAtomicInt(&dlgReady, 0);
        if (r == 2) { snprintf(err, sizeof err, "no folder was chosen"); return false; }
        if (try_path(dlgPath)) {
            FILE *f = rf ? fopen(rf, "wb") : NULL;
            if (f) { fputs(dlgPath, f); fclose(f); }
            remember_game(dlgPath);
            return true;
        }
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SimCity", err, win);
    }
}

static void usage(void) {
    puts("simcity [path to the game: disk image or folder] [options]\n"
         "  --scenario 1-8   start a scenario      --city FILE   load a city      --new   start a new city\n"
         "  --graphics MODE  ega, vga, mcga, ega-low, tandy, cga or mono\n"
         "  --set NAME       none, asia, medieval, west, future-usa, future-europe or moon\n"
         "  --sound NAME     v107, v102, soundblaster or speaker\n"
         "  --choose-data    ask for the folder with the game files again, and remember it in simcity.ini\n"
         "  --ini FILE       use this options file instead of simcity.ini\n"
         "  --shot FILE.bmp  save the screen and quit, after --frames N frames (default 60)\n"
         "  --ticks N        run N simulation steps first      --open maps|graphs|budget|eval|menu\n"
         "  --click X,Y      click there once (640x480 coordinates, may be repeated, one per frame)\n"
         "  --drag X,Y  --key NAME  --ctrl NAME  --type TEXT   more scripted input, in order with --click\n"
         "  --panel          use the side panel layout         --save FILE   save the city before quitting (with --shot)");
}
int main(int argc, char **argv) {
    const char *path = NULL, *shot = NULL, *city = NULL, *open = NULL, *ini = NULL, *save = NULL;
    bool panel = false;
    int gfx = -1, gset = -1, snd = -1, scenario = 0, frames = 60, ticks = 0, clicks[64][3], nclick = 0;
    const char *keyName[64] = {0};
    bool fresh = false, choose = false;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "--scenario")) { scenario = atoi(v); i++; }
        else if (!strcmp(a, "--graphics")) {
            gfx = key_index(gfx_key, v); i++;
            if (gfx < 0) { printf("Unknown graphics mode '%s'\n", v); usage(); return 2; }
        }
        else if (!strcmp(a, "--set")) { gset = key_index(set_key, v); i++; if (gset < 0) { usage(); return 2; } }
        else if (!strcmp(a, "--sound")) { snd = key_index(snd_key, v); i++; if (snd < 0) { usage(); return 2; } }
        else if (!strcmp(a, "--ini")) { ini = v; i++; }
        else if (!strcmp(a, "--city")) { city = v; i++; }
        else if (!strcmp(a, "--new")) fresh = true;
        else if (!strcmp(a, "--choose-data")) choose = true;
        else if (!strcmp(a, "--shot")) { shot = v; i++; }
        else if (!strcmp(a, "--frames")) { frames = atoi(v); i++; }
        else if (!strcmp(a, "--ticks")) { ticks = atoi(v); i++; }
        else if (!strcmp(a, "--open")) { open = v; i++; }
        else if (!strcmp(a, "--click") || !strcmp(a, "--drag")) {
            if (nclick < 64 && sscanf(v, "%d,%d", &clicks[nclick][0], &clicks[nclick][1]) == 2) clicks[nclick++][2] = a[2];
            i++;
        } else if (!strcmp(a, "--key") || !strcmp(a, "--ctrl") || !strcmp(a, "--type")) {
            if (nclick < 64) { keyName[nclick] = v; clicks[nclick][0] = nclick; clicks[nclick][1] = a[2] == 'c'; clicks[nclick][2] = a[2] == 't' ? 't' : 'k'; nclick++; }
            i++;
        } else if (!strcmp(a, "--panel")) panel = true;
        else if (!strcmp(a, "--save")) { save = v; i++; }
        else if (a[0] == '-') { usage(); return 2; }
        else path = a;
    }
    config_defaults(&cfg);
    SDL_SetAppMetadata("SimCity SDL3", "0.1", NULL);
    if (!SDL_Init(SDL_INIT_VIDEO)) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    SDL_Renderer *ren;
    if (!SDL_CreateWindowAndRenderer("SimCity", CW * 2, CH * 2, SDL_WINDOW_RESIZABLE, &win, &ren)) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    SDL_SetRenderVSync(ren, 1);
    SDL_SetRenderLogicalPresentation(ren, CW, CH, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CW, CH);
    if (!tex) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    if (ini) SDL_strlcpy(iniPath, ini, sizeof iniPath); else find_ini();
    char warn[200] = "";
    if (!config_read(&cfg, iniPath, warn, sizeof warn)) {
        if (ini) { SDL_Log("Cannot open %s", ini); return 1; }
        bool made = shot || config_write(&cfg, iniPath);
        if (!made) {                                    /* no writable settings folder: next to the program */
            const char *base = SDL_GetBasePath();
            snprintf(iniPath, sizeof iniPath, "%ssimcity.ini", base ? base : "");
            made = config_write(&cfg, iniPath);
        }
        if (!made) SDL_Log("Cannot create %s", iniPath);
    }
    SDL_Log("Options file: %s", iniPath);
    if (warn[0]) SDL_Log("%s", warn);
    if (gfx >= 0) { cfg.opt.mode = gfx; cfg.best = false; }
    if (gset >= 0) cfg.opt.set = gset;
    if (snd >= 0) cfg.opt.sound = snd;
    if (panel) cfg.panel = true;
    frequent = !cfg.slow_anim;
    SoundOn = cfg.sounds; DisastersOn = cfg.disasters;
    if (!find_game(path, !shot || choose, choose)) {
        SDL_Log("Cannot load the game files: %s", err);
        if (!shot) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Cannot load the game files", err, win);
        return 1;
    }
    ui_init(&as);
    Train8 = as.sheet[SH_TRAIN].count >= 8;
    strcpy(nameBuf, "HERESVILLE");
    reset_windows();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) audio_init(&as);
    play_sound = audio_play;
    audio_music_init(files_find(&fs, "SCTUNE.XMI"), files_find(&fs, "SIMTIMBR.AD"));
    if (cfg.music) playing = audio_music(true);
    if (as.logo.px && cfg.opt.classic_screens) { screen = SCR_LOGO; logoUntil = SDL_GetTicks() + 4000; }
    srand((unsigned)SDL_GetTicksNS());
    if (fresh) start_new(0);
    if (scenario >= 1 && scenario <= 8) start_scenario(scenario - 1);
    if (city) load_path(city);
    for (int i = 0; i < ticks && screen == SCR_CITY;) {
        int w = sim_step(true);
        if (w == WAIT_BUDGET) { budget_begin(false); budget_end(false); }
        if (w == WAIT_NONE) i++;
        MoveSprites();
        MessagePort = 0;
    }
    if (open && screen == SCR_CITY) {
        if (!strcmp(open, "maps")) raise_win(W_MAPS);
        if (!strcmp(open, "graphs")) raise_win(W_GRAPHS);
        if (!strcmp(open, "eval")) window = WIN_EVAL;
        if (!strcmp(open, "budget")) open_budget();
        if (!strcmp(open, "menu")) menu = 2;
    }
    for (int frame = 0; !quit; frame++) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            SDL_ConvertEventToRenderCoordinates(ren, &e);
            switch (e.type) {
            case SDL_EVENT_QUIT: quit = true; break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.repeat && !nameEdit) break;
                if (e.key.mod & SDL_KMOD_CTRL) key_ctrl(e.key.key); else if (!(e.key.mod & (SDL_KMOD_GUI | SDL_KMOD_ALT))) key(e.key.key);
                break;
            case SDL_EVENT_TEXT_INPUT: type_text(e.text.text); break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: mx = e.button.x; my = e.button.y; mouse_down(e.button.button); break;
            case SDL_EVENT_MOUSE_BUTTON_UP: dragging = scrolling = false; movingWin = -1; break;
            case SDL_EVENT_MOUSE_MOTION:
                mx = e.motion.x; my = e.motion.y;
                mouse_moved(e.motion.xrel, e.motion.yrel);
                break;
            case SDL_EVENT_MOUSE_WHEEL: if (screen == SCR_CITY && !window) { viewX += (int)(e.wheel.x * 16); viewY -= (int)(e.wheel.y * 16); clamp_view(); } break;
            }
        }
        int d = SDL_SetAtomicInt(&dlgReady, 0);
        if (d == DLG_LOAD) load_path(dlgPath);
        if (d == DLG_SAVE) save_path(dlgPath);
        if (d == DLG_ERROR) show_message("%s", dlgPath);
        if (frame < nclick) {                   /* scripted input for tests */
            int *c = clicks[frame];
            if (c[2] == 'k') { SDL_Keycode kc = SDL_GetKeyFromName(keyName[c[0]]); if (c[1]) key_ctrl(kc); else key(kc); }
            else if (c[2] == 't') type_text(keyName[c[0]]);
            else if (c[2] == 'd') { mx = (float)c[0]; my = (float)c[1]; mouse_moved(0, 0); dragging = scrolling = false; movingWin = -1; }
            else { mx = (float)c[0]; my = (float)c[1]; mouse_down(SDL_BUTTON_LEFT); if (!(frame + 1 < nclick && clicks[frame + 1][2] == 'd')) { dragging = scrolling = false; movingWin = -1; } }
        }
        if (screen == SCR_LOGO && SDL_GetTicks() > logoUntil) screen = SCR_TITLE;
        scroll_keys();
        run_city(SDL_GetTicks());
        draw();
        SDL_UpdateTexture(tex, NULL, canvas, CW * 4);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        if (shot && frame >= frames) {
            if (save) save_path(save);
            SDL_Surface *s = SDL_CreateSurfaceFrom(CW, CH, SDL_PIXELFORMAT_XRGB8888, canvas, CW * 4);
            if (!s || !SDL_SaveBMP(s, shot)) SDL_Log("%s", SDL_GetError());
            SDL_DestroySurface(s);
            break;
        }
        SDL_Delay(shot ? 10 : 2);
    }
    audio_quit();
    assets_free(&as);
    files_close(&fs);
    SDL_Quit();
    return 0;
}
