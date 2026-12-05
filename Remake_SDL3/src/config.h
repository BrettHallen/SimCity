/* simcity.ini */
#ifndef CONFIG_H
#define CONFIG_H
#include "assets.h"
typedef struct { Options opt; bool best;                  /* graphics = best: chosen once the game files are found */
    bool music, sounds, disasters, panel, slow_anim, anim_all; char game[1024], saves[1024]; } Config;
void config_defaults(Config *c);
/* Reads what it can. A bad line is reported in warn and skipped. False if the file cannot be opened. */
bool config_read(Config *c, const char *path, char *warn, size_t warnlen);
bool config_write(const Config *c, const char *path);
#endif
