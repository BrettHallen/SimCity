/* Plays the original samples, one at a time like the original, and the music. */
#include "music.h"
#include "ui.h"
#include <SDL3/SDL.h>
static SDL_AudioStream *stream, *tune;
static const Assets *as;
static bool have_music, music_on;
void audio_init(const Assets *a) {
    as = a;
    SDL_AudioSpec spec = {SDL_AUDIO_U8, 1, SOUND_RATE};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (stream) SDL_ResumeAudioStreamDevice(stream);
    else SDL_Log("No sound: %s", SDL_GetError());
}
void audio_play(int n) {
    if (!stream || n < 0 || n > 7 || !as->pcm[n]) return;
    SDL_AudioSpec spec = {SDL_AUDIO_U8, 1, as->pcm_rate[n]};
    SDL_ClearAudioStream(stream);
    SDL_SetAudioStreamFormat(stream, &spec, NULL);
    SDL_PutAudioStreamData(stream, as->pcm[n], as->pcm_len[n]);
    SDL_FlushAudioStream(stream);
}
static void SDLCALL feed(void *user, SDL_AudioStream *s, int more, int total) {
    float buf[512];
    while (more > 0) {
        music_render(buf, 512);
        SDL_PutAudioStreamData(s, buf, sizeof buf);
        more -= (int)sizeof buf;
    }
}
bool audio_music_init(const GameFile *xmi, const GameFile *timbres) {
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 1, 44100};
    if (!xmi || !timbres || !music_open(xmi->data, xmi->size, timbres->data, timbres->size, spec.freq)) return false;
    tune = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);     /* starts paused */
    return have_music = tune != NULL;
}
bool audio_music(bool on) {
    if (!have_music) return false;
    if (on != music_on) { if (on) SDL_ResumeAudioStreamDevice(tune); else SDL_PauseAudioStreamDevice(tune); }
    return music_on = on;
}
void audio_quit(void) {
    if (tune) SDL_DestroyAudioStream(tune);
    if (stream) SDL_DestroyAudioStream(stream);
    tune = stream = NULL;
}
