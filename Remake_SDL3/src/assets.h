/* Loads graphics, sounds, cities and text from the user's own SimCity for DOS. */
#ifndef ASSETS_H
#define ASSETS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { char group[16], name[16]; uint8_t *data; size_t size; } GameFile;   /* group = sub-folder, upper case */
typedef struct { GameFile *file; int count, cap; } GameFiles;

/* path = a 720K disk image, or a folder (with sub-folders) holding the game files or an image. */
bool files_open(GameFiles *fs, const char *path, char *err, size_t errlen);
void files_close(GameFiles *fs);
const GameFile *files_find(const GameFiles *fs, const char *name);              /* first match in any group */
const GameFile *files_find_in(const GameFiles *fs, const char *group, const char *name);
uint8_t *read_whole_file(const char *path, size_t *size);

uint8_t *lzss_decode(const uint8_t *src, size_t n, size_t *out_n);      /* malloc'd */
uint8_t *unexepack(const uint8_t *exe, size_t n, size_t *out_n);        /* malloc'd or NULL */

typedef struct { int w, h; uint32_t *px; } Image;                       /* 0xAARRGGBB */
typedef struct { Image *frame; int count; } Sheet;

enum { SH_TOOLBOX = 2, SH_RCI = 3, SH_GRAPHBTN = 4, SH_MAPBTN = 5, SH_MAXMIN = 6, SH_POSNEG = 7,
       SH_TRAIN = 10, SH_COPTER = 12, SH_PLANE = 14, SH_SHIP = 16, SH_MONSTER = 18,
       SH_TORNADO = 20, SH_EXPLOSION = 22, SH_COUNT = 24 };

/* Graphics modes. MONO served Hercules, EGA mono and VGA mono. VGA is the EGA art with its own title screen. */
enum { GFX_CEGA, GFX_VGA, GFX_MCGA, GFX_SEGA, GFX_TDY, GFX_CGA, GFX_MONO, GFX_COUNT };
enum { SET_BASE, SET_ASIA, SET_MEDI, SET_WEST, SET_FUSA, SET_FEUR, SET_MOON, SET_COUNT };
enum { SND_V107, SND_V102, SND_SB, SND_SPEAKER, SND_COUNT };
/* key = the word used in simcity.ini and on the command line, name = the menu text */
extern const char *const gfx_key[GFX_COUNT + 1], *const gfx_name[GFX_COUNT + 1];
extern const char *const set_key[SET_COUNT + 1], *const set_name[SET_COUNT + 1];
extern const char *const snd_key[SND_COUNT + 1], *const snd_name[SND_COUNT + 1];
int key_index(const char *const *keys, const char *key);       /* -1 if unknown; the list ends with NULL */
typedef struct {
    int mode, set, sound;
    bool green_monster;          /* v1.02 instead of v1.07 */
    bool sets_v110;              /* graphics sets from v1.10 instead of Classic */
    bool classic_screens;        /* title and scenario screens from Classic */
    int title;                   /* mode of the title and scenario screens: 0 = the game's mode, else GFX_x + 1 */
} Options;

#define MSG_MAX 46
#define TOOLTEXT_MAX 16
typedef struct {
    Options opt;                 /* what was really loaded */
    int mode; bool bw;
    int th;                      /* tile height on the canvas: 16, or 14 for CGA. Always 16 wide. */
    uint32_t ui[16];             /* for text and windows */
    Image tiles;                 /* 32x30 atlas of 16 x th; 320x200 art is doubled */
    Image mini;                  /* 32x30 atlas of 3x3 */
    Sheet sheet[SH_COUNT];
    Image intro, scenario;
    int intro_mode, scenario_mode;   /* the mode whose picture this is */
    bool intro_new, scenario_new;    /* Classic's layout, which has its buttons elsewhere */
    Image tbar, edit_title;      /* Classic's terrain editor, may be empty */
    Image logo, postcard;        /* Classic's pictures, may be empty */
    uint8_t font14[128][14]; bool has_font;
    uint8_t *pcm[8]; int pcm_len[8], pcm_rate[8];   /* unsigned 8 bit */
    char *message[MSG_MAX + 1];        /* 1-based, may be NULL */
} Assets;
#define SOUND_RATE 5563

bool assets_load(Assets *a, const GameFiles *fs, const Options *o, char *err, size_t errlen);
void assets_free(Assets *a);
#endif
