#include <stdio.h>
#include <string.h>
#include "game_int.h"

static char toast[64];
static int32_t toast_ms;

static void draw_item(const Item *it)
{
    PlatImage *img = image(it->name);
    if (img) plat_draw_image(img, L.scene_x + it->x, L.scene_y + it->y);
}

static void draw_group(int group, int index)
{
    if (index == NONE) return;
    const Item *it = data_item(group, index);
    if (it) draw_item(it);
}

static void draw_bits(int group, uint64_t bits)
{
    for (int i = 0; i < gd.groups[group].count && i < 64; i++)
        if (bits >> i & 1) draw_group(group, i);
}

void view_hotspot_rect(const Item *it, int *x, int *y, int *w, int *h)
{
    *x = L.scene_x + it->x + it->hl;
    *y = L.scene_y + it->y + it->ht;
    *w = it->hr - it->hl;
    *h = it->hb - it->ht;
}

static void hotspot(const Item *it, int interactive)
{
    int x, y, w, h;
    if (!it || it->hr <= it->hl || it->hb <= it->ht) return;
    if (it->click_id >= PAINTING_FIRST && it->click_id < PAINTING_FIRST + 9 && !plat_info()->has_browser) return;
    view_hotspot_rect(it, &x, &y, &w, &h);
    if (!interactive) return;
    int id = W_HOTSPOT + it->click_id;
    ui_widget(id, x, y, w, h, 1);
    if (ui_focus_shown(id)) ui_focus_frame(x, y, w, h);
}

void view_room(Player *p, int interactive)
{
    plat_set_clip(L.scene_x, L.scene_y, L.scene_w, L.scene_h);
    plat_fill_rect(L.scene_x, L.scene_y, L.scene_w, L.scene_h, COL_BLACK);
    if (p->award >= MASTER_AWARD) {
        PlatImage *img = image("ATRIUM");
        if (img) plat_draw_image(img, L.scene_x, L.scene_y);
        plat_clear_clip();
        if (interactive) {
            ui_widget(W_HOTSPOT + ATRIUM_ID, L.scene_x, L.scene_y, L.scene_w, L.scene_h, 1);
            if (ui_focus_shown(W_HOTSPOT + ATRIUM_ID))
                ui_focus_frame(L.scene_x + 2, L.scene_y + 2, L.scene_w - 4, L.scene_h - 4);
        }
        return;
    }
    Room *r = maze_here(&p->maze);
    if (!r) { plat_clear_clip(); return; }
    draw_group(GRP_WALLS, r->wall);
    draw_group(GRP_FLOORS, r->floor);
    draw_group(GRP_CEILINGS, r->ceiling);
    draw_bits(GRP_DOORS, r->doors);
    draw_bits(GRP_FURN, r->small);
    draw_group(GRP_CHARS, r->character);
    draw_bits(GRP_FURN, r->front);
    if (r->doors & 1 << DIR_S) draw_group(GRP_DOORS, DIR_S);
    plat_clear_clip();
    if (r->character != NONE) hotspot(data_item(GRP_CHARS, r->character), interactive);
    for (int i = 0; i < gd.groups[GRP_FURN].count && i < 64; i++)
        if ((r->small | r->front) >> i & 1) hotspot(data_item(GRP_FURN, i), interactive);
    for (int d = 0; d <= DIR_STAIRS; d++) {
        if (!(r->doors >> d & 1)) continue;
        const Item *it = data_item(GRP_DOORS, d);
        if (d == DIR_S && it && it->hr <= it->hl && interactive) {
            int x = L.scene_x + it->x, y = L.scene_y + it->y, w = L.scene_w / 8, h = L.scene_h / 8;
            PlatImage *img = image(it->name);
            if (img) plat_image_size(img, &w, &h);
            ui_widget(W_HOTSPOT + DIR_S, x, y, w, h, 1);
            if (ui_focus_shown(W_HOTSPOT + DIR_S)) ui_focus_frame(x, y, w, h);
            continue;
        }
        hotspot(it, interactive);
    }
}

void view_map(Maze *m, int x, int y, int size)
{
    int cell = size / MAZE_W;
    plat_fill_rect(x - 2, y - 2, cell * MAZE_W + 4, cell * MAZE_H + 4, COL_BLACK);
    for (int ry = 0; ry < MAZE_H; ry++) {
        for (int rx = 0; rx < MAZE_W; rx++) {
            int cx = x + rx * cell, cy = y + ry * cell;
            Room *r = maze_at(m, rx, ry);
            int exitroom = rx == m->ex && ry == m->ey;
            if (!r || (!r->visited && !m->lit && !exitroom)) {
                plat_fill_rect(cx, cy, cell, cell, COL_GREY75);
                continue;
            }
            int here = rx == m->x && ry == m->y;
            plat_fill_rect(cx, cy, cell + 1, cell + 1, COL_BLACK);
            Color fill = here ? (L.mono ? COL_BLACK : COL_RED) : r->visited ? COL_PARCHMENT : COL_GREY75;
            Color tick = here ? COL_WHITE : COL_RED;
            plat_fill_rect(cx + 1, cy + 1, cell - 1, cell - 1, fill);
            int t = cell / 3, k = cell / 6 > 1 ? cell / 6 : 1;
            if (r->doors & 1 << DIR_N) plat_fill_rect(cx + t, cy + 1, cell - 2 * t, k, tick);
            if (r->doors & 1 << DIR_S) plat_fill_rect(cx + t, cy + cell - k, cell - 2 * t, k, tick);
            if (r->doors & 1 << DIR_W) plat_fill_rect(cx + 1, cy + t, k, cell - 2 * t, tick);
            if (r->doors & 1 << DIR_E) plat_fill_rect(cx + cell - k, cy + t, k, cell - 2 * t, tick);
            if (exitroom) {
                for (int s = 0; s < 3; s++)
                    plat_fill_rect(cx + 2 + s * (cell - 4) / 3, cy + cell - 3 - (s + 1) * (cell - 6) / 3,
                                   (cell - 4) / 3, (s + 1) * (cell - 6) / 3, here ? COL_WHITE : COL_INK);
            }
            if (here) {
                int d = cell / 3 > 3 ? cell / 3 : 3;
                plat_fill_rect(cx + (cell - d) / 2, cy + (cell - d) / 2, d, d, COL_WHITE);
            }
        }
    }
}

static const char *area_name(int area)
{
    return area == AREA_ALL ? data_ui(0x7156) : category_names[area];
}

static void draw_matches(Maze *m, int x, int y, int h)
{
    int w = h / 3 > 2 ? h / 3 : 2;
    for (int i = 0; i < NMATCHES; i++) {
        int mx = x + i * (w + 3);
        if (m->matches[i]) {
            plat_fill_rect(mx, y + h / 4, w, h - h / 4, COL_GOLD);
            plat_frame_rect(mx, y + h / 4, w, h - h / 4, 1, COL_BLACK);
            plat_fill_rect(mx - 1, y, w + 2, h / 4 + 1, COL_RED);
        } else {
            plat_frame_rect(mx, y + h / 4, w, h - h / 4, 1, COL_GREY50);
        }
    }
}

void view_hud(Player *p)
{
    char buf[96];
    int x = L.hud_x + L.pad, y = L.hud_y + 2, w = L.hud_w - 2 * L.pad;
    plat_fill_rect(L.hud_x, L.hud_y, L.hud_w, L.hud_h, COL_PARCHMENT);
    plat_line(L.hud_x, L.hud_y, L.hud_x + L.hud_w, L.hud_y, 1, COL_RED);
    plat_draw_text(FONT_BOLD, p->name, -1, x, y, COL_INK);
    snprintf(buf, sizeof buf, "%lu%s", (unsigned long)p->score, data_ui(0x7168));
    int sw = plat_text_width(FONT_BOLD, buf, -1);
    plat_draw_text(FONT_BOLD, buf, -1, x + w - sw, y, COL_INK);
    if (toast_ms > 0) {
        ui_text_centered(FONT_SMALL, toast, L.hud_x + L.hud_w / 2, y + 2, COL_RED);
    }
    int y2 = y + plat_font_height(FONT_BOLD) + 2;
    snprintf(buf, sizeof buf, "%s %d \xc2\xb7 %s", data_ui(0x7165), p->level + 1, area_name(p->area));
    plat_draw_text(FONT_SMALL, buf, -1, x, y2, COL_INK);
    int mh = plat_font_height(FONT_SMALL);
    draw_matches(&p->maze, x + w - NMATCHES * (mh / 3 + 3) - 2, y2, mh);
    int y3 = y2 + mh + 2;
    if (y3 + mh <= L.hud_y + L.hud_h) {
        const char *hint = "B: map and options";
        plat_draw_text(FONT_SMALL, awards[p->award].name, -1, x, y3, ui_dim());
        int hw = plat_text_width(FONT_SMALL, hint, -1);
        plat_draw_text(FONT_SMALL, hint, -1, x + w - hw, y3, ui_dim());
    }
}

static int panel_info(Player *p, int x, int y, int w, int below_image)
{
    char buf[96];
    int cy = y, aw_w = 0, aw_h = 0;
    PlatImage *aw = image(awards[p->award].image);
    if (aw) plat_image_size(aw, &aw_w, &aw_h);
    plat_draw_text(FONT_BOLD, p->name, -1, x, cy, COL_INK);
    cy += plat_font_height(FONT_BOLD);
    plat_draw_text(FONT_SMALL, awards[p->award].name, -1, x, cy, COL_RED);
    cy += plat_font_height(FONT_SMALL) + 2;
    snprintf(buf, sizeof buf, "%s %lu%s", data_ui(0x7167), (unsigned long)p->score, data_ui(0x7168));
    plat_draw_text(FONT_SMALL, buf, -1, x, cy, COL_INK);
    cy += plat_font_height(FONT_SMALL) + 2;
    int bw = below_image || !aw ? w : w - aw_w - 4;
    uint32_t sc = p->score > GOAL ? GOAL : p->score;
    plat_frame_rect(x, cy, bw, 6, 1, COL_INK);
    plat_fill_rect(x + 1, cy + 1, (int)((bw - 2) * (int64_t)sc / GOAL), 4, COL_RED);
    cy += 10;
    if (aw && below_image) {
        plat_draw_image(aw, x, cy + 2);
        cy += aw_h + 4;
    } else if (aw) {
        plat_draw_image(aw, x + w - aw_w, y);
    }
    return cy - y;
}

static void match_light(Player *p)
{
    for (int i = 0; i < NMATCHES; i++) {
        if (p->maze.matches[i]) {
            p->maze.matches[i] = 0;
            break;
        }
    }
    p->maze.lit = 8000;
    audio_sfx(SND_MATCH1);
}

static int dropdown, drop_x, drop_y, drop_w;

int view_dropdown_open(void) { return dropdown; }
void view_dropdown_close(void) { dropdown = 0; }

void view_dropdown(const PlatInput *in, int interactive)
{
    int n = game_editions() + 1, rh = plat_font_height(FONT_BOLD) + 4;
    int rows = (L.sh - 8) / rh, cols = (n + rows - 1) / rows;
    rows = (n + cols - 1) / cols;
    int w = cols * drop_w, h = rows * rh;
    int x = drop_x + w > L.sw ? L.sw - w - 2 : drop_x;
    int y = drop_y - h > 2 ? drop_y - h : 2;
    ui_box(x - 2, y - 2, w + 4, h + 4);
    int hit = -1;
    for (int i = 0; i < n; i++) {
        int bx = x + i / rows * drop_w, by = y + i % rows * rh;
        if (ui_button(W_EDITION_ITEM + i, game_edition_name(i), bx, by, drop_w, rh, 1)) hit = i;
        if (i == game_edition()) plat_frame_rect(bx, by, drop_w, rh, 2, COL_INK);
    }
    if (!interactive) return;
    if (hit >= 0) game_set_edition(hit);
    if (hit >= 0 || (in->pressed & BTN_B) || (in->clicked && ui_activated() < 0)) {
        dropdown = 0;
        ui_set_focus(W_EDITION);
    }
}

static int panel_controls(Player *p, int x, int y, int w, int gap, int with_back)
{
    char buf[32];
    int cy = y, bh = plat_font_height(FONT_BOLD) + 4, sh = plat_font_height(FONT_SMALL);
    const char *lv = data_ui(0x7165);
    plat_draw_text(FONT_SMALL, lv, -1, x, cy + (bh - sh) / 2, COL_INK);
    int lx = x + plat_text_width(FONT_SMALL, lv, -1) + 6, lw = (x + w - lx + 3) / NLEVELS - 3;
    for (int i = 0; i < NLEVELS; i++) {
        snprintf(buf, sizeof buf, "%d", i + 1);
        int id = W_LEVEL + i, bx = lx + i * (lw + 3);
        if (ui_button(id, buf, bx, cy, lw, bh, 1)) p->level = i;
        if (p->level == i && !ui_lit(id)) plat_frame_rect(bx, cy, lw, bh, 2, COL_INK);
    }
    cy += bh + gap;
    plat_draw_text(FONT_SMALL, data_ui(0x7164), -1, x, cy, COL_INK);
    cy += sh + 1;
    int aw = bh + 4;
    if (ui_button(W_AREA_PREV, "<", x, cy, aw, bh, 1)) p->area = p->area <= AREA_ALL ? NCATS - 1 : p->area - 1;
    if (ui_button(W_AREA_NEXT, ">", x + w - aw, cy, aw, bh, 1)) p->area = p->area >= NCATS - 1 ? AREA_ALL : p->area + 1;
    plat_set_clip(x + aw + 2, cy, w - 2 * aw - 4, bh);
    ui_text_centered(FONT_SMALL, area_name(p->area), x + w / 2, cy + (bh - sh) / 2, COL_INK);
    plat_clear_clip();
    cy += bh + gap;
    int left = 0;
    for (int i = 0; i < NMATCHES; i++) left += p->maze.matches[i];
    snprintf(buf, sizeof buf, "Match (%d)", left);
    int pick = game_editions() && !plat_info()->native_menu;
    int mw = with_back || pick ? (w - 4) / (2 + (with_back && pick)) : w;
    if (ui_button(W_MATCH, buf, x, cy, mw, bh, left > 0 && !p->maze.lit)) match_light(p);
    if (pick) {
        int ex = x + mw + 4;
        snprintf(buf, sizeof buf, "Edition: %s", game_edition_name(game_edition()));
        if (ui_button(W_EDITION, buf, ex, cy, mw, bh, 1)) {
            dropdown = 1;
            drop_x = ex;
            drop_y = cy;
            drop_w = mw < 96 ? 96 : mw;
            ui_set_focus(W_EDITION_ITEM + game_edition());
        }
    }
    if (with_back) ui_button(W_BACK, "Back", x + mw + 4, cy, w - mw - 4, bh, 1);
    return cy + bh - y;
}

void view_panel(Player *p, int x, int y, int w, int h, int with_back)
{
    int pad = L.pad;
    plat_fill_rect(x, y, w, h, COL_PARCHMENT);
    plat_frame_rect(x, y, w, h, 2, COL_RED);
    int msize = h - 2 * pad - 4;
    if (msize > w / 2) msize = w / 2;
    msize -= msize % MAZE_W;
    view_map(&p->maze, x + pad + 2, y + (h - msize) / 2, msize);
    int cx = x + 2 * pad + msize + 6, cw = x + w - pad - cx;
    if (cw >= 380) {
        int iw = cw * 2 / 5, gap = pad;
        panel_info(p, cx, y + pad, iw - pad, 1);
        int bh = plat_font_height(FONT_BOLD) + 4;
        int ch = 3 * bh + plat_font_height(FONT_SMALL) + 1 + 2 * gap;
        panel_controls(p, cx + iw, y + (h - ch) / 2, cw - iw, gap, with_back);
    } else {
        int cy = y + pad;
        cy += panel_info(p, cx, cy, cw, 0) + 2;
        panel_controls(p, cx, cy, cw, 4, with_back);
    }
}

void view_toast(const char *text, uint32_t ms)
{
    snprintf(toast, sizeof toast, "%s", text);
    toast_ms = (int32_t)ms;
}

static int anim_ended;

int view_animating(void)
{
    if (anim_ended) {
        anim_ended = 0;
        return 1;
    }
    if (toast_ms > 0) return 1;
    for (int i = 0; i < nparty; i++)
        if (party[i].maze.lit > 0) return 1;
    return 0;
}

void view_update(uint32_t dt)
{
    if (toast_ms > 0) {
        toast_ms -= (int32_t)dt;
        if (toast_ms <= 0) anim_ended = 1;
    }
    for (int i = 0; i < nparty; i++) {
        Maze *m = &party[i].maze;
        if (m->lit > 0) {
            m->lit -= (int)dt;
            if (m->lit <= 0) {
                m->lit = 0;
                anim_ended = 1;
                audio_sfx(SND_MATCH2);
            }
        }
    }
}
