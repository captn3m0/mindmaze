#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "pd_priv.h"

struct PlatImage {
    LCDBitmap *bmp;
    int w, h;
};

typedef struct {
    const char *path;
    unsigned caps;
    LCDFont *font;
    int fallback;
    const char *alt;
    unsigned altcaps;
} FontSlot;

static FontSlot fonts[FONT_COUNT] = {
    [FONT_SMALL] = { "fonts/Roobert-10-Bold", FC_LATIN1 | FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, NULL, -1 },
    [FONT_BODY] = { "fonts/Roobert-11-Medium", FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, NULL, FONT_BOLD },
    [FONT_BOLD] = { "fonts/Roobert-11-Bold", FC_LATIN1 | FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, NULL, -1 },
    [FONT_TITLE] = { "fonts/Asheville-Sans-14-Bold", FC_ELLIPSIS, NULL, -1 },
    [FONT_ITALIC] = { "fonts/Asheville-Sans-14-Light-Oblique", FC_ELLIPSIS, NULL, FONT_BOLD },
    [FONT_OLD] = { "fonts/Roobert-11-Medium", FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS, NULL, FONT_BOLD, "fonts/Roobert-11-Medium", FC_QUOTES | FC_ELLIPSIS | FC_BUTTONS },
    [FONT_INITIAL] = { "fonts/Fraktur-Initial", 0, NULL, -1, "fonts/Roobert-24-Medium", FC_QUOTES | FC_ELLIPSIS },
};

static const PlatInfo info = { 400, 240, 1, 0, 1, 0, 1 };

// Eight pattern rows then eight mask rows; a set bit is white
static const LCDPattern pat25 = { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
static const LCDPattern pat50 = { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
static const LCDPattern pat75 = { 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

static const uint8_t luma[COL_COUNT] = { 0, 255, 64, 128, 192, 214, 32, 66, 151, 234 };

static LCDColor fill_color(Color c)
{
    switch (c) {
    case COL_WHITE: case COL_PARCHMENT: case COL_HILITE: return kColorWhite;
    case COL_GREY25: return (LCDColor)(uintptr_t)pat25;
    case COL_GREY50: case COL_GOLD: return (LCDColor)(uintptr_t)pat50;
    case COL_GREY75: return (LCDColor)(uintptr_t)pat75;
    default: return kColorBlack;
    }
}

void pd_gfx_init(void)
{
    for (int i = 0; i < FONT_COUNT; i++) {
        const char *err = NULL;
        fonts[i].font = pd->graphics->loadFont(fonts[i].path, &err);
        if (!fonts[i].font && fonts[i].alt) {
            plat_log("font %s: %s, using %s", fonts[i].path, err ? err : "failed", fonts[i].alt);
            fonts[i].font = pd->graphics->loadFont(fonts[i].alt, &err);
            fonts[i].caps = fonts[i].altcaps;
        }
        if (!fonts[i].font) plat_log("font %s: %s", fonts[i].path, err ? err : "failed");
    }
}

void pd_gfx_shutdown(void) {}

const PlatInfo *plat_info(void) { return &info; }

PlatImage *plat_image_load(const char *name)
{
    char path[96];
    const char *err = NULL;
    snprintf(path, sizeof path, "img/%s", name);
    LCDBitmap *bmp = pd->graphics->loadBitmap(path, &err);
    if (!bmp) {
        plat_log("image %s: %s", path, err ? err : "missing");
        return NULL;
    }
    PlatImage *img = malloc(sizeof *img);
    if (!img) {
        pd->graphics->freeBitmap(bmp);
        return NULL;
    }
    img->bmp = bmp;
    int rowbytes;
    uint8_t *mask, *data;
    pd->graphics->getBitmapData(bmp, &img->w, &img->h, &rowbytes, &mask, &data);
    return img;
}

void plat_image_free(PlatImage *img)
{
    if (!img) return;
    pd->graphics->freeBitmap(img->bmp);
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
    pd->graphics->setDrawMode(kDrawModeCopy);
    pd->graphics->drawBitmap(img->bmp, x, y, kBitmapUnflipped);
}

void plat_fill_rect(int x, int y, int w, int h, Color c)
{
    if (w > 0 && h > 0) pd->graphics->fillRect(x, y, w, h, fill_color(c));
}

void plat_frame_rect(int x, int y, int w, int h, int t, Color c)
{
    if (w <= 0 || h <= 0 || t <= 0) return;
    if (t * 2 >= w || t * 2 >= h) {
        plat_fill_rect(x, y, w, h, c);
        return;
    }
    plat_fill_rect(x, y, w, t, c);
    plat_fill_rect(x, y + h - t, w, t, c);
    plat_fill_rect(x, y + t, t, h - 2 * t, c);
    plat_fill_rect(x + w - t, y + t, t, h - 2 * t, c);
}

void plat_line(int x0, int y0, int x1, int y1, int t, Color c)
{
    pd->graphics->drawLine(x0, y0, x1, y1, t < 1 ? 1 : t, fill_color(c));
}

void plat_set_clip(int x, int y, int w, int h) { pd->graphics->setClipRect(x, y, w, h); }
void plat_clear_clip(void) { pd->graphics->clearClipRect(); }
void plat_set_cursor(int clickable) { (void)clickable; }
void plat_open_url(const char *url) { (void)url; }

static LCDFont *use_font(FontId f)
{
    return (unsigned)f < FONT_COUNT ? fonts[f].font : NULL;
}

int plat_font_height(FontId f)
{
    LCDFont *lf = use_font(f);
    return lf ? pd->graphics->getFontHeight(lf) : 12;
}

// Walks the runs of one text, folded for the font; fallback-font runs are marked per byte
static int walk(FontId f, const char *utf8, int len, int x, int y, int draw)
{
    char buf[256], marks[256];
    char *out = buf, *mk = marks, *heap = NULL;
    int n = utf8 ? (len < 0 ? (int)strlen(utf8) : len) : 0;
    int total = 0, i = 0;
    const FontSlot *fb = fonts[f].fallback >= 0 ? &fonts[fonts[f].fallback] : NULL;
    if (!n || !fonts[f].font) return 0;
    if (n + 1 > (int)sizeof buf) {
        heap = malloc((size_t)n * 2 + 2);
        if (!heap) return 0;
        out = heap;
        mk = heap + n + 1;
    }
    n = pd_fold_ex(fonts[f].caps, fb ? fb->caps : 0, utf8, n, out, n + 1 > (int)sizeof buf ? n + 1 : (int)sizeof buf, mk);
    while (i < n) {
        int j = i;
        while (j < n && mk[j] == mk[i]) j++;
        LCDFont *lf = mk[i] && fb ? fb->font : fonts[f].font;
        int w = pd->graphics->getTextWidth(lf, out + i, (size_t)(j - i), kUTF8Encoding, pd->graphics->getTextTracking());
        if (draw) {
            pd->graphics->setFont(lf);
            pd->graphics->drawText(out + i, (size_t)(j - i), kUTF8Encoding, x + total, y);
        }
        total += w;
        i = j;
    }
    free(heap);
    return total;
}

int plat_text_width(FontId f, const char *utf8, int len)
{
    return (unsigned)f < FONT_COUNT ? walk(f, utf8, len, 0, 0, 0) : 0;
}

void plat_draw_text(FontId f, const char *utf8, int len, int x, int y, Color c)
{
    if ((unsigned)f >= FONT_COUNT) return;
    pd->graphics->setDrawMode(luma[c] >= 128 ? kDrawModeFillWhite : kDrawModeFillBlack);
    walk(f, utf8, len, x, y, 1);
    pd->graphics->setDrawMode(kDrawModeCopy);
}

void pd_show_error(const char *msg)
{
    pd->graphics->clear(kColorWhite);
    pd->graphics->setDrawMode(kDrawModeFillBlack);
    pd->graphics->drawText(msg, strlen(msg), kUTF8Encoding, 8, 8);
    pd->graphics->setDrawMode(kDrawModeCopy);
}
