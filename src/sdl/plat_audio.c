#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sdl_int.h"
#include "sounds.h"
#ifdef __EMSCRIPTEN__
#include "web/webaudio.h"
#endif

#define RATE 44100
#define NVOICE 8

typedef struct {
    int16_t *data;
    size_t frames;
    int loaded;
} Clip;

typedef struct {
    Clip *clip;
    size_t pos;
    int id;
} Voice;

static SDL_Mutex *mtx;
static SDL_AudioStream *stream;
static Clip sfx[SOUND_COUNT];
static Voice voices[NVOICE];
static Clip music;
static size_t music_pos;
static int music_active, music_loop;
static int peak_seen;
static uint64_t total_frames;

static int load_clip(const char *rel, Clip *c)
{
    char *path = sdl_pack_path(rel);
    SDL_AudioSpec src, dst = { SDL_AUDIO_S16, 2, RATE };
    Uint8 *buf = NULL, *out = NULL;
    Uint32 len = 0;
    int olen = 0;
    int ok = 0;
    if (!path) return 0;
    if (SDL_LoadWAV(path, &src, &buf, &len)) {
        if (SDL_ConvertAudioSamples(&src, buf, (int)len, &dst, &out, &olen) && olen > 0) {
            c->data = (int16_t *)out;
            c->frames = (size_t)olen / 4;
            ok = 1;
        }
        SDL_free(buf);
    }
    free(path);
    return ok;
}

// scales a clip up so its peak reaches about -0.4 dBFS
static void normalize(Clip *c)
{
    int peak = 1;
    for (size_t i = 0; i < c->frames * 2; i++) {
        int a = abs(c->data[i]);
        if (a > peak) peak = a;
    }
    if (peak >= 31000) return;
    for (size_t i = 0; i < c->frames * 2; i++) c->data[i] = (int16_t)(c->data[i] * 31000 / peak);
}

static void free_clip(Clip *c)
{
    SDL_free(c->data);
    memset(c, 0, sizeof *c);
}

static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

static void mix(int16_t *out, size_t frames)
{
    SDL_LockMutex(mtx);
    for (size_t f = 0; f < frames; f++) {
        int l = 0, r = 0;
        for (int i = 0; i < NVOICE; i++) {
            Voice *v = &voices[i];
            if (!v->clip) continue;
            l += v->clip->data[v->pos * 2];
            r += v->clip->data[v->pos * 2 + 1];
            if (++v->pos >= v->clip->frames) v->clip = NULL;
        }
        if (music_active) {
            l += music.data[music_pos * 2] / 2;
            r += music.data[music_pos * 2 + 1] / 2;
            if (++music_pos >= music.frames) {
                music_pos = 0;
                if (!music_loop) music_active = 0;
            }
        }
        out[f * 2] = (int16_t)clamp16(l);
        out[f * 2 + 1] = (int16_t)clamp16(r);
        int a = abs(out[f * 2]);
        if (a > peak_seen) peak_seen = a;
    }
    total_frames += frames;
    SDL_UnlockMutex(mtx);
}

static void SDLCALL feed(void *ud, SDL_AudioStream *s, int additional, int total)
{
    int16_t tmp[2048 * 2];
    (void)ud;
    (void)total;
    while (additional > 0) {
        int frames = additional / 4;
        if (frames > 2048) frames = 2048;
        if (frames <= 0) break;
        mix(tmp, (size_t)frames);
        SDL_PutAudioStreamData(s, tmp, frames * 4);
        additional -= frames * 4;
    }
}

int sdl_audio_init(int headless)
{
    mtx = SDL_CreateMutex();
    if (headless) return 0;
    SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, RATE };
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (!stream) {
        plat_log("audio disabled: %s", SDL_GetError());
        return 0;
    }
    SDL_ResumeAudioStreamDevice(stream);
    return 0;
}

void sdl_audio_shutdown(void)
{
    if (stream) SDL_DestroyAudioStream(stream);
    stream = NULL;
    for (int i = 0; i < SOUND_COUNT; i++) free_clip(&sfx[i]);
    free_clip(&music);
    SDL_DestroyMutex(mtx);
    mtx = NULL;
}

void sdl_audio_mix_virtual(uint32_t ms)
{
    static uint32_t carry;
    int16_t tmp[2048 * 2];
    uint64_t want = ((uint64_t)ms * RATE + carry) / 1000;
    carry = (uint32_t)(((uint64_t)ms * RATE + carry) % 1000);
    while (want > 0) {
        size_t n = want > 2048 ? 2048 : (size_t)want;
        mix(tmp, n);
        want -= n;
    }
}

void sdl_audio_report(void)
{
    plat_log("audio: %llu frames mixed, peak %d", (unsigned long long)total_frames, peak_seen);
}

void plat_sfx_play(int id)
{
#ifdef __EMSCRIPTEN__
    if (id >= 0 && id < SOUND_COUNT) mm_sfx_play(sound_names[id]);
    return;
#endif
    if (!mtx || id < 0 || id >= SOUND_COUNT) return;
    Clip *c = &sfx[id];
    if (!c->loaded) {
        char rel[256];
        snprintf(rel, sizeof rel, "snd/%s.wav", sound_names[id]);
        SDL_LockMutex(mtx);
        c->loaded = 1;
        if (!load_clip(rel, c)) plat_log("sound missing: %s", sound_names[id]);
        else normalize(c);
        SDL_UnlockMutex(mtx);
    }
    if (!c->data) return;
    SDL_LockMutex(mtx);
    Voice *slot = NULL;
    for (int i = 0; i < NVOICE; i++) {
        if (voices[i].clip && voices[i].id == id) { slot = &voices[i]; break; }
    }
    for (int i = 0; !slot && i < NVOICE; i++) if (!voices[i].clip) slot = &voices[i];
    if (!slot) slot = &voices[0];
    slot->clip = c;
    slot->pos = 0;
    slot->id = id;
    SDL_UnlockMutex(mtx);
}

int plat_music_play(const char *name, int loop, uint32_t start_ms)
{
    char rel[256];
    Clip nc = { 0 };
#ifdef __EMSCRIPTEN__
    return mm_music_play(name, loop, (int)start_ms);
#endif
    plat_music_stop();
    if (!mtx) return 0;
    snprintf(rel, sizeof rel, "mus/%s.wav", name);
    if (!load_clip(rel, &nc)) return 0;
    SDL_LockMutex(mtx);
    free_clip(&music);
    music = nc;
    music_pos = (size_t)((uint64_t)start_ms * RATE / 1000);
    if (music_pos >= music.frames) music_pos = 0;
    music_loop = loop;
    music_active = 1;
    SDL_UnlockMutex(mtx);
    return 1;
}

void plat_music_stop(void)
{
#ifdef __EMSCRIPTEN__
    mm_music_stop();
    return;
#endif
    if (!mtx) return;
    SDL_LockMutex(mtx);
    music_active = 0;
    SDL_UnlockMutex(mtx);
}

uint32_t plat_music_position(void)
{
    uint32_t ms = 0;
#ifdef __EMSCRIPTEN__
    return (uint32_t)mm_music_pos();
#endif
    if (!mtx) return 0;
    SDL_LockMutex(mtx);
    if (music_active) ms = (uint32_t)((uint64_t)music_pos * 1000 / RATE);
    SDL_UnlockMutex(mtx);
    return ms;
}

int plat_music_playing(void)
{
    int a;
#ifdef __EMSCRIPTEN__
    return mm_music_playing();
#endif
    if (!mtx) return 0;
    SDL_LockMutex(mtx);
    a = music_active;
    SDL_UnlockMutex(mtx);
    return a;
}
