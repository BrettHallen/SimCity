/* Software canvas, text and sound helpers for the front end. */
#ifndef UI_H
#define UI_H
#include "assets.h"
enum { CW = 640, CH = 480 };
enum { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LGREY, DGREY, LBLUE, LGREEN, LCYAN, LRED, LMAGENTA, YELLOW, WHITE };
extern uint32_t canvas[CW * CH];
void ui_init(const Assets *a);
void ui_clip(int x, int y, int w, int h);           /* ui_clip(0,0,CW,CH) resets */
void ui_fill(int x, int y, int w, int h, int colour);
void ui_frame(int x, int y, int w, int h);          /* panel with a border */
void ui_text(int x, int y, int colour, const char *fmt, ...);
void ui_blit(const Image *m, int x, int y);         /* skips pixels with alpha 0 */
void ui_blit_part(const Image *m, int sx, int sy, int w, int h, int x, int y);
void ui_invert(int x, int y, int w, int h);
void ui_outline(int x, int y, int w, int h, int colour);
/* audio.c */
void audio_init(const Assets *a);
void audio_play(int n);
bool audio_music_init(const GameFile *xmi, const GameFile *timbres);
bool audio_music(bool on);              /* returns whether it is now playing */
void audio_quit(void);
#endif
