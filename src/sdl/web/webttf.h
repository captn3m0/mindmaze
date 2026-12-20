// Minimal SDL_ttf stand-in for the web build: text goes through Canvas 2D with the system serif stack.
#ifndef WEBTTF_H
#define WEBTTF_H
#include <stdlib.h>
#include <string.h>
#include <emscripten.h>
#include <SDL3/SDL.h>

#define TTF_STYLE_BOLD 1
#define WEB_STACK "'Iowan Old Style', 'Apple Garamond', Baskerville, 'Times New Roman', 'Droid Serif', Times, 'Source Serif Pro', serif, 'Apple Color Emoji', 'Segoe UI Emoji', 'Segoe UI Symbol'"

typedef struct {
    int bold, italic, fraktur, h, asc;
    float px;
    char css[320];
} TTF_Font;

EM_JS_DEPS(mmfont, "$UTF8ToString");

EM_JS(int, mm_measure, (const char *css, const char *s, int n), {
    var c = Module.mmCtx || (Module.mmCtx = document.createElement('canvas').getContext('2d'));
    c.font = UTF8ToString(css);
    return Math.ceil(c.measureText(UTF8ToString(s, n)).width);
});

EM_JS(int, mm_metrics, (const char *css, int *asc), {
    var c = Module.mmCtx || (Module.mmCtx = document.createElement('canvas').getContext('2d'));
    c.font = UTF8ToString(css);
    var m = c.measureText('Hg');
    var a = m.fontBoundingBoxAscent !== undefined ? m.fontBoundingBoxAscent : m.actualBoundingBoxAscent;
    var d = m.fontBoundingBoxDescent !== undefined ? m.fontBoundingBoxDescent : m.actualBoundingBoxDescent;
    HEAP32[asc >> 2] = Math.ceil(a);
    return Math.ceil(a) + Math.ceil(d);
});

EM_JS(void, mm_draw, (const char *css, const char *s, int n, int w, int h, int asc, unsigned char *out), {
    var cv = Module.mmCv || (Module.mmCv = document.createElement('canvas'));
    cv.width = w;
    cv.height = h;
    var c = cv.getContext('2d', { willReadFrequently: true });
    c.font = UTF8ToString(css);
    c.fillStyle = '#fff';
    c.textBaseline = 'alphabetic';
    c.fillText(UTF8ToString(s, n), 0, asc);
    HEAPU8.set(c.getImageData(0, 0, w, h).data, out);
});

static void web_font_sync(TTF_Font *f)
{
    snprintf(f->css, sizeof f->css, "%s%s%.1fpx %s", f->italic ? "italic " : "", f->bold ? "bold " : "", f->px,
             f->fraktur ? "MMFraktur, serif" : WEB_STACK);
    f->h = mm_metrics(f->css, &f->asc);
}

static inline int TTF_Init(void) { return 1; }
static inline void TTF_Quit(void) {}

static inline TTF_Font *TTF_OpenFont(const char *file, float px)
{
    TTF_Font *f = calloc(1, sizeof *f);
    if (!f) return NULL;
    f->px = px;
    f->bold = strstr(file, "bold") != NULL;
    f->italic = strstr(file, "italic") != NULL;
    f->fraktur = strstr(file, "Unifraktur") != NULL;
    web_font_sync(f);
    return f;
}

static inline void TTF_CloseFont(TTF_Font *f) { free(f); }

static inline void TTF_SetFontStyle(TTF_Font *f, int style)
{
    f->bold = (style & TTF_STYLE_BOLD) != 0;
    web_font_sync(f);
}

static inline int TTF_GetFontHeight(const TTF_Font *f) { return f->h; }

static inline int TTF_GetStringSize(TTF_Font *f, const char *s, size_t n, int *w, int *h)
{
    *w = mm_measure(f->css, s, (int)n);
    *h = f->h;
    return 1;
}

static inline SDL_Surface *TTF_RenderText_Blended(TTF_Font *f, const char *s, size_t n, SDL_Color fg)
{
    (void)fg;
    int w = mm_measure(f->css, s, (int)n) + 2;
    SDL_Surface *surf = SDL_CreateSurface(w, f->h, SDL_PIXELFORMAT_RGBA32);
    unsigned char *tmp = surf ? malloc((size_t)w * f->h * 4) : NULL;
    if (!tmp) {
        SDL_DestroySurface(surf);
        return NULL;
    }
    mm_draw(f->css, s, (int)n, w, f->h, f->asc, tmp);
    for (int y = 0; y < f->h; y++) memcpy((unsigned char *)surf->pixels + (size_t)y * surf->pitch, tmp + (size_t)y * w * 4, (size_t)w * 4);
    free(tmp);
    return surf;
}

#endif
