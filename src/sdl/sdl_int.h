#ifndef MM_SDL_INT_H
#define MM_SDL_INT_H

#include <SDL3/SDL.h>
#include "plat.h"

#define LOGICAL_W 640
#define LOGICAL_H 480
#define SDL_MONO_W 400
#define SDL_MONO_H 240

typedef struct {
    int headless;
    int virtual_clock;
    uint32_t vclock_ms;
    int seed_set;
    uint32_t seed;
    int quit;
    char pack[1024];
    char save_dir[1024];
    char font[1024];
} Backend;

extern Backend sdl_be;
extern SDL_Renderer *sdl_ren;

int sdl_gfx_init(SDL_Renderer *r, int target_is_texture);
void sdl_gfx_shutdown(void);
int sdl_gfx_set_scale(int s);

// mono (Playdate preview)
extern int sdl_mono, sdl_lcd;
int sdl_mono_init(void);
void sdl_mono_shutdown(void);
const PlatInfo *sdl_mono_info(void);
const uint32_t *sdl_mono_rgba(void);
uint8_t *sdl_mono_image_load(const char *name, int *w, int *h);
void sdl_mono_blit(const uint8_t *d, int w, int h, int x, int y);
void sdl_mono_fill(int x, int y, int w, int h, Color c);
void sdl_mono_line(int x0, int y0, int x1, int y1, int t, Color c);
void sdl_mono_set_clip(int x, int y, int w, int h);
void sdl_mono_clear_clip(void);
int sdl_mono_font_height(FontId f);
int sdl_mono_text_width(FontId f, const char *s, int len);
void sdl_mono_draw_text(FontId f, const char *s, int len, int x, int y, Color c);

int sdl_audio_init(int headless);
void sdl_audio_shutdown(void);
void sdl_audio_mix_virtual(uint32_t ms);
void sdl_audio_report(void);

char *sdl_pack_path(const char *rel);

#endif
