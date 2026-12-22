#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pd_priv.h"
#include "sdl_int.h"

typedef struct { int cp, adv, cell; } Glyph;
typedef struct { int a, b, off; } Kern;

typedef struct {
    const char *name;
    const char *dir;
    unsigned caps;
    int fallback;
    int tracking, cw, ch, cols;
    Glyph *gl;
    int ngl;
    int16_t low[256];
    Kern *kern;
    int nkern;
    uint8_t *alpha;
    int tw;
    const char *pk;
    unsigned pkcaps, altcaps;
} MFont;

int sdl_mono, sdl_lcd;
static uint8_t fb[SDL_MONO_W * SDL_MONO_H];
static uint32_t rgba[SDL_MONO_W * SDL_MONO_H];
static int clip[4] = { 0, 0, SDL_MONO_W, SDL_MONO_H };
static const PlatInfo info = { SDL_MONO_W, SDL_MONO_H, 1, 1, 0, 1, 0 };

static MFont mf[FONT_COUNT] = {
    [FONT_SMALL] = { "Roobert-10-Bold", "Roobert", FC_LATIN1 | FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, -1 },
    [FONT_BODY] = { "Roobert-11-Medium", "Roobert", FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, FONT_BOLD },
    [FONT_BOLD] = { "Roobert-11-Bold", "Roobert", FC_LATIN1 | FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, -1 },
    [FONT_TITLE] = { "Asheville-Sans-14-Bold", "Asheville/Asheville Sans 14 Bold", FC_ELLIPSIS, -1 },
    [FONT_ITALIC] = { "Asheville-Sans-14-Light-Oblique", "Asheville/Asheville Sans 14 Light Oblique", FC_ELLIPSIS, FONT_BOLD },
    [FONT_OLD] = { "Roobert-11-Medium", "Roobert", FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, FONT_BOLD },
    [FONT_INITIAL] = { "Roobert-24-Medium", "Roobert", FC_QUOTES | FC_ELLIPSIS, -1 },
};

enum { K_BLACK, K_WHITE, K_P25, K_P50, K_P75 };
static const uint8_t pats[3][8] = {
    { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22 },
    { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55 },
    { 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd },
};
static const uint8_t luma[COL_COUNT] = { 0, 255, 64, 128, 192, 214, 32, 66, 151, 234 };

static int kind(Color c)
{
    switch (c) {
    case COL_WHITE: case COL_PARCHMENT: case COL_HILITE: return K_WHITE;
    case COL_GREY25: return K_P25;
    case COL_GREY50: case COL_GOLD: return K_P50;
    case COL_GREY75: return K_P75;
    default: return K_BLACK;
    }
}

static void put(int x, int y, int k)
{
    if (x < clip[0] || y < clip[1] || x >= clip[2] || y >= clip[3]) return;
    int v = k == K_BLACK ? 0 : k == K_WHITE ? 1 : (pats[k - K_P25][y & 7] >> (7 - (x & 7))) & 1;
    fb[y * SDL_MONO_W + x] = (uint8_t)v;
}

static int read_png(const char *path, SDL_Surface **out)
{
    SDL_Surface *s = SDL_LoadPNG(path);
    if (!s) return -1;
    *out = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    return *out ? 0 : -1;
}

static int utf8dec(const char *s, int *cp)
{
    unsigned char c = (unsigned char)s[0];
    int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    int v = n == 1 ? c : c & (0xff >> (n + 1));
    for (int i = 1; i < n; i++) v = (v << 6) | (s[i] & 0x3f);
    *cp = v;
    return n;
}

static int key_cp(const char *s, int *cp)
{
    if (!strcmp(s, "space")) { *cp = 32; return 5; }
    if (s[0] == 'U' && s[1] == '+') {
        char *e;
        *cp = (int)strtol(s + 2, &e, 16);
        return (int)(e - s);
    }
    return utf8dec(s, cp);
}

static int parse_fnt(MFont *f, const char *text)
{
    const char *p = text;
    memset(f->low, -1, sizeof f->low);
    while (*p) {
        char line[256], key[64];
        int n = (int)strcspn(p, "\n"), val;
        snprintf(line, sizeof line, "%.*s", n < 255 ? n : 255, p);
        p += n + (p[n] ? 1 : 0);
        char *q = line;
        while (*q == ' ' || *q == '\t' || *q == '\r') q++;
        if (!*q || (q[0] == '-' && q[1] == '-')) continue;
        if (!strncmp(q, "tracking", 8)) {
            char *e = strchr(q, '=');
            if (e) f->tracking = atoi(e + 1);
            continue;
        }
        if (q[strcspn(q, "= \t")] == '=' && strcspn(q, "= \t") > 1) continue;
        if (sscanf(q, "%63s %d", key, &val) != 2) continue;
        int a, la = key_cp(key, &a);
        if ((size_t)la == strlen(key)) {
            f->gl = realloc(f->gl, (size_t)(f->ngl + 1) * sizeof *f->gl);
            f->gl[f->ngl] = (Glyph){ a, val, f->ngl };
            if (a < 256) f->low[a] = (int16_t)f->ngl;
            f->ngl++;
        } else {
            int b;
            key_cp(key + la, &b);
            f->kern = realloc(f->kern, (size_t)(f->nkern + 1) * sizeof *f->kern);
            f->kern[f->nkern++] = (Kern){ a, b, val };
        }
    }
    return f->ngl ? 0 : -1;
}

static void reset_font(MFont *f)
{
    free(f->gl);
    free(f->kern);
    free(f->alpha);
    f->gl = NULL;
    f->kern = NULL;
    f->alpha = NULL;
    f->ngl = f->nkern = f->tracking = 0;
}

// loads name.fnt plus its table PNG from dir
static int load_from(MFont *f, const char *dir, const char *name)
{
    char path[1024], pat[200];
    snprintf(path, sizeof path, "%s/%s.fnt", dir, name);
    size_t n = 0;
    char *txt = SDL_LoadFile(path, &n);
    if (!txt) return -1;
    char *z = malloc(n + 1);
    memcpy(z, txt, n);
    z[n] = 0;
    SDL_free(txt);
    int bad = parse_fnt(f, z);
    free(z);
    if (bad) return -1;
    snprintf(pat, sizeof pat, "%s-table-*.png", name);
    int cnt = 0;
    char **list = SDL_GlobDirectory(dir, pat, 0, &cnt);
    if (!list || !cnt) return -1;
    snprintf(path, sizeof path, "%s/%s", dir, list[0]);
    sscanf(list[0] + strlen(name), "-table-%d-%d", &f->cw, &f->ch);
    SDL_free(list);
    SDL_Surface *s;
    if (read_png(path, &s)) return -1;
    f->tw = s->w;
    f->cols = s->w / f->cw;
    f->alpha = malloc((size_t)s->w * (size_t)s->h);
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++)
            f->alpha[y * s->w + x] = ((uint8_t *)s->pixels)[y * s->pitch + x * 4 + 3] > 127;
    SDL_DestroySurface(s);
    return 0;
}

static int load_font(MFont *f)
{
    const char *root = getenv("PD_SDK");
    char dir[1100];
    if (f->pk) {
        snprintf(dir, sizeof dir, "%s/fonts", sdl_be.pack);
        if (!load_from(f, dir, f->pk)) {
            f->caps = f->pkcaps;
            return 0;
        }
        reset_font(f);
        f->caps = f->altcaps;
    }
    snprintf(dir, sizeof dir, "%s/Resources/Fonts/%s", root ? root : "/opt/playdate-sdk", f->dir);
    return load_from(f, dir, f->name);
}

int sdl_mono_init(void)
{
    mf[FONT_INITIAL].pk = "Fraktur-Initial";
    mf[FONT_INITIAL].pkcaps = 0;
    mf[FONT_INITIAL].altcaps = FC_QUOTES | FC_ELLIPSIS;
    for (int i = 0; i < FONT_COUNT; i++)
        if (load_font(&mf[i])) {
            plat_log("mono font %s failed to load (set PD_SDK)", mf[i].name);
            return -1;
        }
    memset(fb, 1, sizeof fb);
    return 0;
}

void sdl_mono_shutdown(void)
{
    for (int i = 0; i < FONT_COUNT; i++) {
        free(mf[i].gl);
        free(mf[i].kern);
        free(mf[i].alpha);
    }
}

const PlatInfo *sdl_mono_info(void) { return &info; }

const uint32_t *sdl_mono_rgba(void)
{
    uint32_t black = sdl_lcd ? 0xff282f31u : 0xff000000u, white = sdl_lcd ? 0xffa7aeb1u : 0xffffffffu;
    for (int i = 0; i < SDL_MONO_W * SDL_MONO_H; i++) rgba[i] = fb[i] ? white : black;
    return rgba;
}

uint8_t *sdl_mono_image_load(const char *name, int *w, int *h)
{
    char rel[256];
    snprintf(rel, sizeof rel, "img/%s.png", name);
    char *path = sdl_pack_path(rel);
    SDL_Surface *s = NULL;
    int bad = read_png(path, &s);
    free(path);
    if (bad) return NULL;
    uint8_t *d = malloc((size_t)s->w * (size_t)s->h);
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++) {
            const uint8_t *px = (uint8_t *)s->pixels + y * s->pitch + x * 4;
            d[y * s->w + x] = px[3] < 128 ? 0 : px[0] >= 128 ? 2 : 1;
        }
    *w = s->w;
    *h = s->h;
    SDL_DestroySurface(s);
    return d;
}

void sdl_mono_blit(const uint8_t *d, int w, int h, int x, int y)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            uint8_t v = d[j * w + i];
            if (!v) continue;
            int xx = x + i, yy = y + j;
            if (xx < clip[0] || yy < clip[1] || xx >= clip[2] || yy >= clip[3]) continue;
            fb[yy * SDL_MONO_W + xx] = v == 2;
        }
}

void sdl_mono_fill(int x, int y, int w, int h, Color c)
{
    int k = kind(c);
    int x0 = x < clip[0] ? clip[0] : x, y0 = y < clip[1] ? clip[1] : y;
    int x1 = x + w > clip[2] ? clip[2] : x + w, y1 = y + h > clip[3] ? clip[3] : y + h;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) put(i, j, k);
}

void sdl_mono_line(int x0, int y0, int x1, int y1, int t, Color c)
{
    int k = kind(c), dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    if (t < 1) t = 1;
    for (;;) {
        for (int j = 0; j < t; j++)
            for (int i = 0; i < t; i++) put(x0 - t / 2 + i, y0 - t / 2 + j, k);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void sdl_mono_set_clip(int x, int y, int w, int h)
{
    clip[0] = x < 0 ? 0 : x;
    clip[1] = y < 0 ? 0 : y;
    clip[2] = x + w > SDL_MONO_W ? SDL_MONO_W : x + w;
    clip[3] = y + h > SDL_MONO_H ? SDL_MONO_H : y + h;
}

void sdl_mono_clear_clip(void) { sdl_mono_set_clip(0, 0, SDL_MONO_W, SDL_MONO_H); }

int sdl_mono_font_height(FontId f) { return (unsigned)f < FONT_COUNT ? mf[f].ch : 12; }

static const Glyph *find(const MFont *f, int cp)
{
    if (cp < 256 && f->low[cp] >= 0) return &f->gl[f->low[cp]];
    for (int i = 0; i < f->ngl; i++) if (f->gl[i].cp == cp) return &f->gl[i];
    return NULL;
}

// one run in a single font; draws when dst is set
static int run(const MFont *f, const char *s, int n, int x, int y, int k, int draw)
{
    int total = 0, prev = -1;
    for (int i = 0; i < n;) {
        int cp, l = utf8dec(s + i, &cp);
        const Glyph *g = find(f, cp);
        if (!g) g = find(f, '?');
        i += l;
        if (!g) continue;
        if (prev >= 0)
            for (int q = 0; q < f->nkern; q++)
                if (f->kern[q].a == prev && f->kern[q].b == cp) { total += f->kern[q].off; break; }
        if (draw) {
            int ox = (g->cell % f->cols) * f->cw, oy = (g->cell / f->cols) * f->ch;
            for (int j = 0; j < f->ch; j++)
                for (int a = 0; a < f->cw; a++)
                    if (f->alpha[(oy + j) * f->tw + ox + a]) put(x + total + a, y + j, k);
        }
        total += g->adv + f->tracking;
        prev = cp;
    }
    return total;
}

static int walk(FontId fid, const char *utf8, int len, int x, int y, int k, int draw)
{
    char buf[256], marks[256], *out = buf, *mk = marks, *heap = NULL;
    int n = utf8 ? (len < 0 ? (int)strlen(utf8) : len) : 0, total = 0, i = 0;
    const MFont *f = &mf[fid];
    const MFont *fb2 = f->fallback >= 0 ? &mf[f->fallback] : NULL;
    if (!n) return 0;
    if (n + 1 > (int)sizeof buf) {
        heap = malloc((size_t)n * 2 + 2);
        if (!heap) return 0;
        out = heap;
        mk = heap + n + 1;
    }
    n = pd_fold_ex(f->caps, fb2 ? fb2->caps : 0, utf8, n, out, n + 1 > (int)sizeof buf ? n + 1 : (int)sizeof buf, mk);
    while (i < n) {
        int j = i;
        while (j < n && mk[j] == mk[i]) j++;
        total += run(mk[i] && fb2 ? fb2 : f, out + i, j - i, x + total, y, k, draw);
        i = j;
    }
    free(heap);
    return total;
}

int sdl_mono_text_width(FontId f, const char *s, int len)
{
    return (unsigned)f < FONT_COUNT ? walk(f, s, len, 0, 0, K_BLACK, 0) : 0;
}

void sdl_mono_draw_text(FontId f, const char *s, int len, int x, int y, Color c)
{
    if ((unsigned)f < FONT_COUNT) walk(f, s, len, x, y, luma[c] >= 128 ? K_WHITE : K_BLACK, 1);
}
