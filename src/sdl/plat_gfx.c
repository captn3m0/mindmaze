#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include "web/webttf.h"
#else
#include <SDL3_ttf/SDL_ttf.h>
#endif
#include "sdl_int.h"

struct PlatImage {
    uint8_t *mono;
    SDL_Texture *tex;
    int w, h;
};

typedef struct {
    SDL_Texture *tex;
    int w, h;
    FontId font;
    char *str;
    uint32_t stamp;
} TextEnt;

#define TEXT_CACHE 192

SDL_Renderer *sdl_ren;
static PlatInfo info = { LOGICAL_W, LOGICAL_H, 0, 1, 0, 1, 0 };
static TTF_Font *fonts[FONT_COUNT];
static TTF_Font *rfonts[FONT_COUNT];
static int gscale = 1;
static char font_reg[1024], font_bold[1024], font_ital[1024], font_old[1024];
static TextEnt tcache[TEXT_CACHE];
static uint32_t tstamp;
static const SDL_Color pal[COL_COUNT] = {
    { 0x00, 0x00, 0x00, 255 }, { 0xff, 0xff, 0xff, 255 }, { 0x40, 0x40, 0x40, 255 },
    { 0x80, 0x80, 0x80, 255 }, { 0xc0, 0xc0, 0xc0, 255 }, { 0xd9, 0xd6, 0xc5, 255 },
    { 0x20, 0x20, 0x20, 255 }, { 0x97, 0x29, 0x38, 255 }, { 0xa0, 0x96, 0x83, 255 },
    { 0xeb, 0xea, 0xe1, 255 },
};
static const int font_px[FONT_COUNT] = { 12, 16, 16, 22, 16, 21, 66 };

const PlatInfo *plat_info(void) { return sdl_mono ? sdl_mono_info() : &info; }

static void setcol(Color c)
{
    SDL_Color k = pal[(unsigned)c < COL_COUNT ? c : COL_BLACK];
    SDL_SetRenderDrawColor(sdl_ren, k.r, k.g, k.b, 255);
}

static int find_font_files(char *reg, char *bold, char *ital, size_t n)
{
    FILE *p;
    reg[0] = bold[0] = ital[0] = 0;
#ifdef __EMSCRIPTEN__
    snprintf(reg, n, "web-regular");
    snprintf(bold, n, "web-bold");
    snprintf(ital, n, "web-italic");
    return 1;
#endif
    if (sdl_be.font[0]) {
        const char *s = strstr(sdl_be.font, "Regular");
        snprintf(reg, n, "%s", sdl_be.font);
        if (s) {
            snprintf(bold, n, "%.*sBold%s", (int)(s - sdl_be.font), sdl_be.font, s + 7);
            snprintf(ital, n, "%.*sItalic%s", (int)(s - sdl_be.font), sdl_be.font, s + 7);
        }
        return 1;
    }
    const char *dir = getenv("MM_FONT_DIR");
    if (dir && *dir) {
        snprintf(reg, n, "%s/font.ttf", dir);
        snprintf(bold, n, "%s/font-bold.ttf", dir);
        snprintf(ital, n, "%s/font-italic.ttf", dir);
        return 1;
    }
    p = popen("fc-match -f '%{file}' serif 2>/dev/null", "r");
    if (p) {
        if (!fgets(reg, (int)n, p)) reg[0] = 0;
        pclose(p);
    }
    p = popen("fc-match -f '%{file}' 'serif:bold' 2>/dev/null", "r");
    if (p) {
        if (!fgets(bold, (int)n, p)) bold[0] = 0;
        pclose(p);
    }
    p = popen("fc-match -f '%{file}' 'serif:italic' 2>/dev/null", "r");
    if (p) {
        if (!fgets(ital, (int)n, p)) ital[0] = 0;
        pclose(p);
    }
    char *r = strstr(reg, "-Regular.ttf");
    if (r) {
        char d[1024];
        snprintf(d, sizeof d, "%.*s-Italic.ttf", (int)(r - reg), reg);
        if (SDL_GetPathInfo(d, NULL)) snprintf(ital, n, "%s", d);
    }
    return reg[0] != 0;
}

static int open_set(TTF_Font **set, int mult)
{
    const char *reg = font_reg, *bold = font_bold;
    for (int i = 0; i < FONT_COUNT; i++) {
        int isb = (i == FONT_BOLD);
        float px = (float)(font_px[i] * mult);
        const char *file = (isb || i == FONT_TITLE) && bold[0] ? bold : i == FONT_ITALIC && font_ital[0] ? font_ital : reg;
        if ((i == FONT_OLD || i == FONT_INITIAL) && font_old[0]) file = font_old;
        else if (i == FONT_OLD && font_ital[0]) file = font_ital;
        else if (i == FONT_INITIAL && bold[0]) file = bold;
        set[i] = TTF_OpenFont(file, px);
        if (!set[i] && file != reg) set[i] = TTF_OpenFont(reg, px);
        if (!set[i]) {
            plat_log("font open failed: %s", SDL_GetError());
            return -1;
        }
        if (isb && !strcmp(file, reg)) TTF_SetFontStyle(set[i], TTF_STYLE_BOLD);
    }
    return 0;
}

static void close_set(TTF_Font **set)
{
    for (int i = 0; i < FONT_COUNT; i++) {
        if (set[i]) TTF_CloseFont(set[i]);
        set[i] = NULL;
    }
}

static void text_flush(void)
{
    for (int i = 0; i < TEXT_CACHE; i++) {
        if (tcache[i].tex) SDL_DestroyTexture(tcache[i].tex);
        free(tcache[i].str);
        memset(&tcache[i], 0, sizeof tcache[i]);
    }
}

static int load_fonts(void)
{
    if (!find_font_files(font_reg, font_bold, font_ital, sizeof font_reg)) {
        plat_log("no serif font found; use --font or MM_FONT_DIR");
        return -1;
    }
    char *old = sdl_pack_path("fonts/UnifrakturMaguntia-Book.ttf");
    font_old[0] = 0;
    if (old && SDL_GetPathInfo(old, NULL)) snprintf(font_old, sizeof font_old, "%s", old);
    free(old);
    if (open_set(fonts, 1)) return -1;
    return open_set(rfonts, gscale);
}

int sdl_gfx_set_scale(int s)
{
    if (sdl_mono || s < 1) return 0;
    if (s == gscale) return 0;
    gscale = s;
    text_flush();
    close_set(rfonts);
    SDL_SetRenderScale(sdl_ren, (float)s, (float)s);
    return open_set(rfonts, s);
}

int sdl_gfx_init(SDL_Renderer *r, int target_is_texture)
{
    (void)target_is_texture;
    sdl_ren = r;
    if (sdl_mono) return sdl_mono_init();
    if (!TTF_Init()) {
        plat_log("TTF_Init: %s", SDL_GetError());
        return -1;
    }
    return load_fonts();
}

void sdl_gfx_shutdown(void)
{
    if (sdl_mono) {
        sdl_mono_shutdown();
        return;
    }
    text_flush();
    close_set(fonts);
    close_set(rfonts);
    TTF_Quit();
}

PlatImage *plat_image_load(const char *name)
{
    char rel[256];
    if (sdl_mono) {
        PlatImage *m = calloc(1, sizeof *m);
        m->mono = sdl_mono_image_load(name, &m->w, &m->h);
        if (!m->mono) {
            plat_log("image missing: %s", name);
            free(m);
            return NULL;
        }
        return m;
    }
    snprintf(rel, sizeof rel, "img/%s.bmp", name);
    char *path = sdl_pack_path(rel);
    SDL_Surface *s = path ? SDL_LoadBMP(path) : NULL;
    free(path);
    if (!s) {
        snprintf(rel, sizeof rel, "img/%s.png", name);
        path = sdl_pack_path(rel);
        s = path ? SDL_LoadPNG(path) : NULL;
        free(path);
    }
    if (!s) {
        plat_log("image missing: %s", name);
        return NULL;
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) return NULL;
    PlatImage *im = calloc(1, sizeof *im);
    im->tex = SDL_CreateTextureFromSurface(sdl_ren, c);
    im->w = c->w;
    im->h = c->h;
    SDL_DestroySurface(c);
    if (!im->tex) {
        free(im);
        return NULL;
    }
    SDL_SetTextureScaleMode(im->tex, SDL_SCALEMODE_NEAREST);
    return im;
}

void plat_image_free(PlatImage *img)
{
    if (!img) return;
    free(img->mono);
    if (img->tex) SDL_DestroyTexture(img->tex);
    free(img);
}

void plat_image_size(const PlatImage *img, int *w, int *h)
{
    if (w) *w = img ? img->w : 0;
    if (h) *h = img ? img->h : 0;
}

void plat_draw_image(const PlatImage *img, int x, int y)
{
    if (!img) return;
    if (img->mono) {
        sdl_mono_blit(img->mono, img->w, img->h, x, y);
        return;
    }
    SDL_FRect d = { (float)x, (float)y, (float)img->w, (float)img->h };
    SDL_RenderTexture(sdl_ren, img->tex, NULL, &d);
}

void plat_fill_rect(int x, int y, int w, int h, Color c)
{
    if (sdl_mono) {
        sdl_mono_fill(x, y, w, h, c);
        return;
    }
    SDL_FRect r = { (float)x, (float)y, (float)w, (float)h };
    setcol(c);
    SDL_RenderFillRect(sdl_ren, &r);
}

void plat_frame_rect(int x, int y, int w, int h, int t, Color c)
{
    if (t * 2 > w) t = (w + 1) / 2;
    if (t * 2 > h) t = (h + 1) / 2;
    if (t <= 0) return;
    plat_fill_rect(x, y, w, t, c);
    plat_fill_rect(x, y + h - t, w, t, c);
    plat_fill_rect(x, y + t, t, h - 2 * t, c);
    plat_fill_rect(x + w - t, y + t, t, h - 2 * t, c);
}

void plat_line(int x0, int y0, int x1, int y1, int t, Color c)
{
    if (sdl_mono) {
        sdl_mono_line(x0, y0, x1, y1, t, c);
        return;
    }
    setcol(c);
    if (t <= 1) {
        SDL_RenderLine(sdl_ren, x0 + 0.5f, y0 + 0.5f, x1 + 0.5f, y1 + 0.5f);
        return;
    }
    if (x0 == x1 || y0 == y1) {
        int lx = x0 < x1 ? x0 : x1, ly = y0 < y1 ? y0 : y1;
        int ax = x0 == x1 ? t : abs(x1 - x0) + 1, ay = y0 == y1 ? t : abs(y1 - y0) + 1;
        SDL_FRect r = { (float)(x0 == x1 ? lx - t / 2 : lx), (float)(y0 == y1 ? ly - t / 2 : ly), (float)ax, (float)ay };
        SDL_RenderFillRect(sdl_ren, &r);
        return;
    }
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0);
    float len = SDL_sqrtf(dx * dx + dy * dy);
    float nx = -dy / len * t * 0.5f, ny = dx / len * t * 0.5f;
    float cx0 = x0 + 0.5f, cy0 = y0 + 0.5f, cx1 = x1 + 0.5f, cy1 = y1 + 0.5f;
    SDL_FColor fc = { pal[c].r / 255.f, pal[c].g / 255.f, pal[c].b / 255.f, 1.f };
    SDL_Vertex v[4] = {
        { { cx0 + nx, cy0 + ny }, fc, { 0, 0 } }, { { cx0 - nx, cy0 - ny }, fc, { 0, 0 } },
        { { cx1 - nx, cy1 - ny }, fc, { 0, 0 } }, { { cx1 + nx, cy1 + ny }, fc, { 0, 0 } },
    };
    int idx[6] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(sdl_ren, NULL, v, 4, idx, 6);
}

void plat_set_clip(int x, int y, int w, int h)
{
    if (sdl_mono) {
        sdl_mono_set_clip(x, y, w, h);
        return;
    }
    SDL_Rect r = { x, y, w < 0 ? 0 : w, h < 0 ? 0 : h };
    SDL_SetRenderClipRect(sdl_ren, &r);
}

void plat_clear_clip(void)
{
    if (sdl_mono) sdl_mono_clear_clip();
    else SDL_SetRenderClipRect(sdl_ren, NULL);
}

int plat_font_height(FontId f)
{
    if (sdl_mono) return sdl_mono_font_height(f);
    return (unsigned)f < FONT_COUNT && fonts[f] ? TTF_GetFontHeight(fonts[f]) : 8;
}

static size_t tlen(const char *s, int len) { return len < 0 ? strlen(s) : (size_t)len; }

int plat_text_width(FontId f, const char *s, int len)
{
    int w = 0, h = 0;
    size_t n = tlen(s, len);
    if (sdl_mono) return sdl_mono_text_width(f, s, len);
    if ((unsigned)f >= FONT_COUNT || !fonts[f] || n == 0) return 0;
    TTF_GetStringSize(fonts[f], s, n, &w, &h);
    return w;
}

static TextEnt *text_lookup(FontId f, const char *s, size_t n)
{
    TextEnt *old = &tcache[0];
    for (int i = 0; i < TEXT_CACHE; i++) {
        TextEnt *e = &tcache[i];
        if (e->tex && e->font == f && strlen(e->str) == n && memcmp(e->str, s, n) == 0) {
            e->stamp = ++tstamp;
            return e;
        }
        if (!e->tex || e->stamp < old->stamp) old = e;
        if (!old->tex) continue;
    }
    for (int i = 0; i < TEXT_CACHE; i++)
        if (!tcache[i].tex) { old = &tcache[i]; break; }
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Surface *surf = TTF_RenderText_Blended(rfonts[f], s, n, white);
    if (!surf) return NULL;
    if (old->tex) SDL_DestroyTexture(old->tex);
    free(old->str);
    old->tex = SDL_CreateTextureFromSurface(sdl_ren, surf);
    old->w = surf->w;
    old->h = surf->h;
    old->font = f;
    old->str = malloc(n + 1);
    memcpy(old->str, s, n);
    old->str[n] = 0;
    old->stamp = ++tstamp;
    SDL_DestroySurface(surf);
    if (!old->tex) {
        free(old->str);
        old->str = NULL;
        return NULL;
    }
    return old;
}

void plat_draw_text(FontId f, const char *s, int len, int x, int y, Color c)
{
    size_t n = tlen(s, len);
    if (sdl_mono) {
        sdl_mono_draw_text(f, s, len, x, y, c);
        return;
    }
    if ((unsigned)f >= FONT_COUNT || !rfonts[f] || n == 0) return;
    TextEnt *e = text_lookup(f, s, n);
    if (!e) return;
    SDL_Color k = pal[(unsigned)c < COL_COUNT ? c : COL_BLACK];
    SDL_SetTextureColorMod(e->tex, k.r, k.g, k.b);
    SDL_FRect d = { (float)x, (float)y, (float)e->w / (float)gscale, (float)e->h / (float)gscale };
    SDL_RenderTexture(sdl_ren, e->tex, NULL, &d);
}

void plat_set_cursor(int clickable)
{
    static SDL_Cursor *cur[2];
    static int state = -1, tried;
    clickable = clickable ? 1 : 0;
    if (!tried) {
        tried = 1;
        cur[0] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
        cur[1] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    }
    if (state == clickable || !cur[clickable]) return;
    state = clickable;
    SDL_SetCursor(cur[clickable]);
}
