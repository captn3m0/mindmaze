#include <string.h>
#include <stdlib.h>
#include "ui.h"

typedef struct {
    int id, x, y, w, h, enabled;
} Widget;

static Widget prev[UI_MAX], cur[UI_MAX];
static int frozen;
static int nprev, ncur, focus = -1, hover = -1, activated = -1, focus_hold, kb_mode, last_px = -1, last_py = -1;

static const Widget *find(const Widget *list, int n, int id)
{
    for (int i = 0; i < n; i++)
        if (list[i].id == id) return &list[i];
    return NULL;
}

static int spatial(const Widget *from, int dx, int dy)
{
    int fx = from->x + from->w / 2, fy = from->y + from->h / 2;
    for (int pass = 0; pass < 2; pass++) {
        int best = -1;
        long best_score = 0;
        for (int i = 0; i < nprev; i++) {
            const Widget *w = &prev[i];
            if (w->id == from->id || !w->enabled) continue;
            int cx = w->x + w->w / 2, cy = w->y + w->h / 2;
            int along = (cx - fx) * dx + (cy - fy) * dy;
            int across = abs((cx - fx) * dy) + abs((cy - fy) * dx);
            if (along <= 0 || (pass == 0 && across > along)) continue;
            long score = (long)along + 3L * across;
            if (best < 0 || score < best_score) { best = w->id; best_score = score; }
        }
        if (best >= 0) return best;
    }
    return -1;
}

static int show_focus(void)
{
    return !plat_info()->has_pointer || kb_mode;
}

void ui_begin(const PlatInput *in, int navigate)
{
    const uint32_t arrows = BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN;
    memcpy(prev, cur, sizeof(Widget) * ncur);
    nprev = ncur;
    ncur = 0;
    activated = -1;
    if (in->pointer_valid && (in->px != last_px || in->py != last_py || in->clicked)) kb_mode = 0;
    last_px = in->px;
    last_py = in->py;
    if (navigate && (in->pressed & arrows)) kb_mode = 1;
    const Widget *f = find(prev, nprev, focus);
    if (!f && focus_hold > 0) {
        focus_hold--;
    } else if (!f || !f->enabled) {
        focus = -1;
        if (show_focus() || (navigate && (in->pressed & arrows))) {
            for (int i = 0; i < nprev; i++)
                if (prev[i].enabled) { focus = prev[i].id; break; }
            if (in->pressed & arrows) in = &(PlatInput){ .pressed = in->pressed & ~arrows, .pointer_valid = in->pointer_valid, .px = in->px, .py = in->py, .clicked = in->clicked };
        }
        f = find(prev, nprev, focus);
    }
    hover = -1;
    if (in->pointer_valid) {
        for (int i = nprev - 1; i >= 0; i--) {
            const Widget *w = &prev[i];
            if (w->enabled && in->px >= w->x && in->py >= w->y && in->px < w->x + w->w && in->py < w->y + w->h) {
                hover = w->id;
                break;
            }
        }
        if (in->clicked && hover >= 0) {
            focus = hover;
            activated = hover;
        }
    }
    if (!navigate || !f) return;
    int nxt = -1;
    if (in->pressed & BTN_LEFT) nxt = spatial(f, -1, 0);
    else if (in->pressed & BTN_RIGHT) nxt = spatial(f, 1, 0);
    else if (in->pressed & BTN_UP) nxt = spatial(f, 0, -1);
    else if (in->pressed & BTN_DOWN) nxt = spatial(f, 0, 1);
    if (nxt >= 0) focus = nxt;
    if ((in->pressed & BTN_A) && activated < 0) activated = focus;
}

void ui_freeze(int on)
{
    frozen = on;
}

int ui_widget(int id, int x, int y, int w, int h, int enabled)
{
    if (frozen) enabled = 0;
    if (ncur < UI_MAX) cur[ncur++] = (Widget){ id, x, y, w, h, enabled };
    return enabled && activated == id;
}

int ui_focused(int id) { return focus == id; }
int ui_hovered(int id) { return hover == id; }
int ui_focus_shown(int id) { return focus == id && show_focus(); }
int ui_lit(int id) { return ui_focus_shown(id) || hover == id; }
int ui_hover_id(void) { return hover; }
void ui_set_focus(int id)
{
    focus = id;
    focus_hold = 2;
}
int ui_focus(void) { return focus; }
int ui_activated(void) { return activated; }

static int utf8_next(const char *s, int i)
{
    i++;
    while ((s[i] & 0xc0) == 0x80) i++;
    return i;
}

int ui_wrap(FontId f, const char *s, int width, UiLine *lines, int max)
{
    return ui_wrap_len(f, s, -1, width, lines, max);
}

int ui_wrap_len(FontId f, const char *s, int len, int width, UiLine *lines, int max)
{
    int n = 0, i = 0;
    if (len < 0) len = (int)strlen(s);
    while (i < len && n < max) {
        int start = i, last_space = -1, j = i;
        while (j < len && s[j] != '\n') {
            int k = utf8_next(s, j);
            if (plat_text_width(f, s + start, k - start) > width && j > start) break;
            if (s[j] == ' ') last_space = j;
            j = k;
        }
        int end = j;
        if (j < len && s[j] != '\n' && last_space > start) end = last_space;
        lines[n].start = start;
        lines[n].len = end - start;
        n++;
        i = end;
        if (i < len && (s[i] == ' ' || s[i] == '\n')) i++;
    }
    return n;
}

int ui_text_block(FontId f, const char *s, int x, int y, int w, Color c, int center)
{
    UiLine lines[UI_LINES];
    int n = ui_wrap(f, s, w, lines, UI_LINES), lh = plat_font_height(f);
    for (int i = 0; i < n; i++) {
        int lx = x;
        if (center) lx = x + (w - plat_text_width(f, s + lines[i].start, lines[i].len)) / 2;
        plat_draw_text(f, s + lines[i].start, lines[i].len, lx, y + i * lh, c);
    }
    return n * lh;
}

int ui_text_height(FontId f, const char *s, int w)
{
    UiLine lines[UI_LINES];
    return ui_wrap(f, s, w, lines, UI_LINES) * plat_font_height(f);
}

void ui_text_centered(FontId f, const char *s, int cx, int y, Color c)
{
    plat_draw_text(f, s, -1, cx - plat_text_width(f, s, -1) / 2, y, c);
}

void ui_box(int x, int y, int w, int h)
{
    plat_fill_rect(x, y, w, h, COL_PARCHMENT);
    plat_frame_rect(x, y, w, h, 2, COL_RED);
}

void ui_focus_frame(int x, int y, int w, int h)
{
    plat_frame_rect(x - 2, y - 2, w + 4, h + 4, 1, COL_WHITE);
    plat_frame_rect(x - 1, y - 1, w + 2, h + 2, 2, COL_BLACK);
}

Color ui_dim(void)
{
    return plat_info()->mono ? COL_INK : COL_GREY50;
}

int ui_button(int id, const char *label, int x, int y, int w, int h, int enabled)
{
    int hit = ui_widget(id, x, y, w, h, enabled);
    int on = ui_lit(id);
    const PlatInfo *pi = plat_info();
    if (on && enabled) {
        plat_fill_rect(x, y, w, h, pi->mono ? COL_BLACK : COL_RED);
    } else {
        plat_fill_rect(x, y, w, h, enabled || !pi->mono ? COL_PARCHMENT : COL_GREY75);
        plat_frame_rect(x, y, w, h, 1, enabled ? COL_RED : COL_GREY50);
    }
    Color tc = on && enabled ? COL_WHITE : enabled ? COL_INK : ui_dim();
    FontId f = plat_text_width(FONT_BOLD, label, -1) <= w - 4 ? FONT_BOLD : FONT_SMALL;
    int th = plat_font_height(f);
    int tw = plat_text_width(f, label, -1);
    plat_draw_text(f, label, -1, x + (w - tw) / 2, y + (h - th) / 2, tc);
    return hit;
}
