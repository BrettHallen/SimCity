#include "config.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const monsters[] = {"red", "green", NULL}, *const sources[] = {"classic", "v110", NULL};
static const char *const layouts[] = {"original", "panel", NULL}, *const anims[] = {"frequent", "slow", NULL};
static const char *const screens[] = {"original", "classic", NULL}, *const onoff[] = {"off", "on", NULL};
void config_defaults(Config *c) {
    memset(c, 0, sizeof *c);
    c->sounds = c->disasters = c->anim_all = c->best = true;
    strcpy(c->saves, "saves");
}
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    return s;
}
static void cut_comment(char *s) {          /* a comment starts a line or follows a space, so paths may hold # or ; */
    for (char *p = s; *p; p++) if ((*p == ';' || *p == '#') && (p == s || isspace((unsigned char)p[-1]))) { *p = 0; return; }
}
bool config_read(Config *c, const char *path, char *warn, size_t warnlen) {
    FILE *f = fopen(path, "r");
    char line[1300];
    if (warnlen) warn[0] = 0;
    if (!f) return false;
    for (int no = 1; fgets(line, sizeof line, f); no++) {
        char *s = line;
        if (no == 1 && !memcmp(s, "\xEF\xBB\xBF", 3)) s += 3;
        cut_comment(s);
        s = trim(s);
        if (!*s || *s == '[') continue;
        char *eq = strchr(s, '=');
        if (!eq) { if (warnlen && !warn[0]) snprintf(warn, warnlen, "simcity.ini line %d has no '='", no); continue; }
        *eq = 0;
        char *key = trim(s), *val = trim(eq + 1), low[32];
        if (!strcmp(key, "game")) { snprintf(c->game, sizeof c->game, "%s", val); continue; }
        if (!strcmp(key, "saves")) { snprintf(c->saves, sizeof c->saves, "%s", val); continue; }
        size_t i = 0;
        for (; val[i] && i < sizeof low - 1; i++) low[i] = (char)tolower((unsigned char)val[i]);
        low[i] = 0;
        int v = -1;
        bool known = true;
        if (!strcmp(key, "graphics"))           { c->best = !strcmp(low, "best"); if (c->best) v = 0; else if ((v = key_index(gfx_key, low)) >= 0) c->opt.mode = v; }
        else if (!strcmp(key, "graphics_set"))  { if ((v = key_index(set_key, low)) >= 0) c->opt.set = v; }
        else if (!strcmp(key, "set_source"))    { if ((v = key_index(sources, low)) >= 0) c->opt.sets_v110 = v; }
        else if (!strcmp(key, "monster"))       { if ((v = key_index(monsters, low)) >= 0) c->opt.green_monster = v; }
        else if (!strcmp(key, "screens"))       { if ((v = key_index(screens, low)) >= 0) c->opt.classic_screens = v; }
        else if (!strcmp(key, "sound"))         { if ((v = key_index(snd_key, low)) >= 0) c->opt.sound = v; }
        else if (!strcmp(key, "sound_effects")) { if ((v = key_index(onoff, low)) >= 0) c->sounds = v; }
        else if (!strcmp(key, "music"))         { if ((v = key_index(onoff, low)) >= 0) c->music = v; }
        else if (!strcmp(key, "disasters"))     { if ((v = key_index(onoff, low)) >= 0) c->disasters = v; }
        else if (!strcmp(key, "layout"))        { if ((v = key_index(layouts, low)) >= 0) c->panel = v; }
        else if (!strcmp(key, "animation"))     { if ((v = key_index(anims, low)) >= 0) c->slow_anim = v; }
        else if (!strcmp(key, "animate_all"))   { if ((v = key_index(onoff, low)) >= 0) c->anim_all = v; }
        else known = false;
        if (v < 0 && warnlen && !warn[0])
            snprintf(warn, warnlen, known ? "simcity.ini line %d: '%s' is not a choice for %s" : "simcity.ini line %d: unknown option%.0s '%s'", no, known ? low : "", key);
    }
    fclose(f);
    return true;
}
static void choice(FILE *f, const char *key, const char *const *list, int v, const char *what) {
    fprintf(f, "\n; %s\n; choices:", what);
    for (int i = 0; list[i]; i++) fprintf(f, "%s %s", i ? "," : "", list[i]);
    fprintf(f, "\n%s = %s\n", key, list[v]);
}
bool config_write(const Config *c, const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fputs("; Options for the SimCity remake. Text after a ; is a comment.\n"
          "; 'Save options' in the System menu rewrites this file.\n\n[files]\n"
          "; Folder or disk image with your own copy of the game. A relative path starts from this file's folder.\n", f);
    fprintf(f, "game = %s\n\n; Folder where Load city and Save city start. A relative path starts from this file's folder. It is made if missing\nsaves = %s\n\n[graphics]", c->game, c->saves);
    fputs("\n; Graphics mode to start in. best is VGA 640x480 if your copy has it, else EGA. G or the Graphics menu change it while you play\n; choices: best", f);
    for (int i = 0; gfx_key[i]; i++) fprintf(f, ", %s", gfx_key[i]);
    fprintf(f, "\ngraphics = %s\n", c->best ? "best" : gfx_key[c->opt.mode]);
    choice(f, "graphics_set", set_key, c->opt.set, "Graphics set (not available in cga)");
    choice(f, "set_source", sources, c->opt.sets_v110, "Which version of the graphics sets to use");
    choice(f, "monster", monsters, c->opt.green_monster, "Monster: red is v1.07, green is v1.02 (standard graphics only, not in mcga)");
    choice(f, "screens", screens, c->opt.classic_screens, "Title and scenario screens (classic ones exist for ega, vga, mcga and mono)");
    choice(f, "layout", layouts, c->panel, "Original: movable windows, as in the DOS game. Panel: one big city view with a side panel");
    choice(f, "animation", anims, c->slow_anim, "Moving objects and animated tiles: frequent is 4.5 steps a second, slow is 1");
    choice(f, "animate_all", onoff, c->anim_all, "Keep animating the city while another window is in front");
    fputs("\n[sound]", f);
    choice(f, "sound", snd_key, c->opt.sound, "Sound effects");
    choice(f, "sound_effects", onoff, c->sounds, "Sound effects on or off");
    choice(f, "music", onoff, c->music, "Classic's music");
    fputs("\n[game]", f);
    choice(f, "disasters", onoff, c->disasters, "Random disasters");
    bool ok = !ferror(f);
    return fclose(f) == 0 && ok;
}
