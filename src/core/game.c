#include <stdio.h>
#include <string.h>
#include "game_int.h"
#include "rng.h"

Layout L;
Player party[MAX_PARTY];
int nparty, turn;

typedef enum { S_TITLE, S_ROSTER, S_NAME, S_STORY, S_ROOM, S_QUESTION, S_ERROR } State;
typedef enum { A_NONE, A_RETRY, A_WALK, A_CLOSE, A_PASS, A_NEW_FLOOR, A_ENDING, A_FINISHED, A_START, A_DELETE, A_ARTICLE } Action;

static State state;
static int panel_open;
static float crank_acc;

static struct {
    int active;
    char text[2048];
    const char *image;
    Action after;
    int arg, scroll, max_scroll, cancelable;
} msg;

static struct {
    Question q;
    int order[4], disabled[4], wrong, timer, dir, cat;
    int32_t tick;
} qs;

static struct {
    const char *pages[8];
    int n, index, scroll, max_scroll;
    Action after;
} story;

static int selected[MAX_ROSTER], tourist, roster_top;
static char namebuf[NAME_MAX];
static int text_native, text_open;

static struct {
    char name[16];
    PlatImage *img;
} cache[256];
static int ncache;

PlatImage *image(const char *name)
{
    if (!name || !*name) return NULL;
    for (int i = 0; i < ncache; i++)
        if (!strcmp(cache[i].name, name)) return cache[i].img;
    PlatImage *img = plat_image_load(name);
    if (ncache < 256) {
        snprintf(cache[ncache].name, sizeof cache[0].name, "%s", name);
        cache[ncache++].img = img;
    }
    return img;
}

Player *current(void)
{
    return nparty ? &party[turn % nparty] : NULL;
}

int award_for(uint32_t score)
{
    int a = 0;
    for (int i = 0; i < NAWARDS; i++)
        if (score >= awards[i].min && score <= awards[i].max) a = i;
    if (score > awards[NAWARDS - 1].max) a = NAWARDS - 1;
    return a;
}

void format1(char *out, int cap, const char *fmt, const char *arg)
{
    int n = 0, done = 0;
    for (const char *p = fmt; *p && n < cap - 1; p++) {
        if (!done && p[0] == '%' && (p[1] == 's' || p[1] == 'u' || p[1] == 'd')) {
            for (const char *a = arg; *a && n < cap - 1; a++) out[n++] = *a;
            p++;
            done = 1;
        } else {
            out[n++] = *p;
        }
    }
    out[n] = 0;
}

static void show_msg(const char *text, const char *img, Action after, int arg)
{
    msg.active = 1;
    snprintf(msg.text, sizeof msg.text, "%s", text);
    msg.image = img;
    msg.after = after;
    msg.arg = arg;
    msg.scroll = 0;
    msg.cancelable = 0;
    ui_set_focus(W_MSG_OK);
}

static void layout_init(void)
{
    const PlatInfo *pi = plat_info();
    L.sw = pi->width;
    L.sh = pi->height;
    L.mono = pi->mono;
    L.pad = L.sw >= 600 ? 8 : 4;
    const Item *wall = data_item(GRP_WALLS, 0);
    PlatImage *wi = wall ? image(wall->name) : NULL;
    L.scene_w = L.scene_h = 0;
    if (wi) plat_image_size(wi, &L.scene_w, &L.scene_h);
    if (L.scene_w <= 0 || L.scene_h <= 0) {
        L.scene_w = L.sw;
        L.scene_h = L.sw * 301 / 636;
    }
    L.scene_x = (L.sw - L.scene_w) / 2;
    L.scene_y = 0;
    L.hud_x = 0;
    L.hud_y = L.scene_h;
    L.hud_w = L.sw;
    L.hud_h = L.sh - L.scene_h;
    L.panel_in_hud = L.hud_h >= 120;
}

static void next_turn(void)
{
    if (nparty < 2) return;
    turn = (turn + 1) % nparty;
    char buf[64];
    snprintf(buf, sizeof buf, "%s", party[turn].name);
    view_toast(buf, 2500);
}

static void check_exit(Player *p)
{
    if (p->award < MASTER_AWARD && p->maze.x == p->maze.ex && p->maze.y == p->maze.ey)
        show_msg(data_ui(0x7179), NULL, A_NONE, 0);
}

static void walk(Player *p, int dir)
{
    if (maze_walk(&p->maze, dir)) audio_sfx(SND_FOOT1 + rng() % 5);
    check_exit(p);
}

static void start_story(const char *const *pages, int n, Action after)
{
    story.n = n > 8 ? 8 : n;
    for (int i = 0; i < story.n; i++) story.pages[i] = pages[i];
    story.index = 0;
    story.scroll = 0;
    story.after = after;
    state = S_STORY;
}

static void leave_question(void)
{
    state = S_ROOM;
    audio_mode(MUSIC_CASTLE);
}

static void remove_player(int index)
{
    if (party[index].roster >= 0) roster_delete(party[index].roster);
    memmove(&party[index], &party[index + 1], (nparty - index - 1) * sizeof party[0]);
    nparty--;
    if (turn >= nparty) turn = 0;
}

// Wikipedia categories per painting subject (exe order); one is picked at random per click
static const char *const article_cats[9][7] = {
    { "Ecology", "Genetics", "Physiology", "Botany", "Zoology", NULL },
    { "Lists_of_countries", "Landforms", NULL },
    { "Chemistry", "Inventions", NULL },
    { "Anthropology", "Linguistics", "Sociology", NULL },
    { "Hinduism", "Theology", "Epistemology", "Philosophical_theories", "Logic", NULL },
    { "Literary_genres", "Grammar", "Painting", "Art_movements", NULL },
    { "Film_genres", "Performing_arts", NULL },
    { "Ball_games", "Sports_terminology", "Board_games", "Cat_breeds", "Collecting", NULL },
    { "Cold_War", "Industrial_Revolution", "History_of_science", "Ancient_peoples", "Colonialism", NULL },
};

// painting subject order in the exe (0x51d1c8) mapped to the internal category order
static int painting_cat(int subject)
{
    static const int map[9] = { 1, 2, 0, 4, 5, 6, 7, 8, 3 };
    return map[subject % 9];
}

static void run_action(Action a, int arg)
{
    Player *p = current();
    switch (a) {
    case A_RETRY:
    case A_NONE:
        break;
    case A_WALK:
        leave_question();
        maze_open(&p->maze, arg);
        walk(p, arg);
        if (!msg.active) next_turn();
        break;
    case A_CLOSE:
        leave_question();
        break;
    case A_PASS:
        walk(p, arg);
        if (!msg.active) next_turn();
        break;
    case A_DELETE:
        roster_delete(arg);
        if (arg < MAX_ROSTER) memmove(&selected[arg], &selected[arg + 1], (MAX_ROSTER - arg - 1) * sizeof selected[0]);
        ui_set_focus(nroster ? W_ROSTER : W_NEW);
        break;
    case A_NEW_FLOOR:
        maze_generate(&p->maze);
        audio_sfx(SND_DOOROPEN);
        break;
    case A_ENDING: {
        const char *page = end_pages[rng() % NEND];
        start_story(&page, page ? 1 : 0, A_FINISHED);
        break;
    }
    case A_FINISHED:
        audio_mode(MUSIC_CASTLE);
        remove_player(turn);
        state = nparty ? S_ROOM : S_TITLE;
        break;
    case A_ARTICLE: {
        const char *const *c = article_cats[arg % 9];
        int n = 0;
        while (c[n]) n++;
        char url[160];
        snprintf(url, sizeof url, "https://en.wikipedia.org/wiki/Special:RandomInCategory/%s", c[rng() % n]);
        plat_open_url(url);
        break;
    }
    case A_START:
        state = S_ROOM;
        audio_ambient(1);
        break;
    }
}

static void ask_question(Player *p, int dir)
{
    int cat = 0, id = quiz_next(&p->quiz, p->level, p->area, &cat);
    if (id < 0 || question_get(id, &qs.q)) {
        show_msg(data_extra(0x51efa0, "No questions are left for this choice."), NULL, A_PASS, dir);
        return;
    }
    int used = 0;
    for (int s = 0; s < 4; s++) {
        int r;
        do r = rng() % 4; while (used >> r & 1);
        used |= 1 << r;
        qs.order[r] = s;
    }
    memset(qs.disabled, 0, sizeof qs.disabled);
    qs.wrong = 0;
    qs.timer = TIMER_START;
    qs.tick = 1000;
    qs.dir = dir;
    qs.cat = cat;
    state = S_QUESTION;
    audio_mode(MUSIC_QUESTION);
    ui_set_focus(plat_info()->has_pointer ? -1 : W_ANSWER);
    crank_acc = 0;
}

static void answer(Player *p, int slot)
{
    char buf[512], num[16];
    if (qs.order[slot] == 0) {
        uint32_t pts = (uint32_t)(p->level + 1) * (uint32_t)qs.timer;
        audio_sfx(SND_RIGHT);
        p->score += pts;
        roster_store(p);
        snprintf(num, sizeof num, "%lu", (unsigned long)pts);
        format1(buf, sizeof buf, data_ui(0x7171), num);
        show_msg(buf, NULL, A_WALK, qs.dir);
    } else if (qs.wrong) {
        audio_sfx(SND_WRONG);
        format1(buf, sizeof buf, data_ui(0x7170), qs.q.answer[0]);
        show_msg(buf, NULL, A_CLOSE, 0);
    } else {
        audio_sfx(SND_WRONG);
        qs.wrong = 1;
        qs.disabled[slot] = 1;
        show_msg(data_ui(0x716f), NULL, A_RETRY, 0);
    }
}

static void stairs(Player *p)
{
    int a = award_for(p->score);
    if (a != p->award && a < NAWARDS) {
        p->award = a;
        roster_store(p);
        show_msg(data_extra(0x51d2b8, "New award!"), awards[a].image, A_NEW_FLOOR, 0);
        if (a >= MASTER_AWARD) msg.after = A_NONE;
        return;
    }
    run_action(A_NEW_FLOOR, 0);
}

static void speak(int speaker, Action after)
{
    const Speaker *s = data_speaker(speaker);
    if (!s || !s->n) return;
    show_msg(s->lines[rng() % s->n], NULL, after, 0);
}

static int crank_steps(const PlatInput *in)
{
    if (in->crank_docked) return 0;
    crank_acc += in->crank_delta;
    int steps = 0;
    while (crank_acc >= 30) { crank_acc -= 30; steps++; }
    while (crank_acc <= -30) { crank_acc += 30; steps--; }
    return steps;
}

static void draw_centered_image(const char *name, int y_off)
{
    PlatImage *img = image(name);
    if (!img) return;
    int w, h;
    plat_image_size(img, &w, &h);
    plat_draw_image(img, (L.sw - w) / 2, h > L.sh ? -y_off : (L.sh - h) / 2);
}

static void screen_title(const PlatInput *in, int interactive)
{
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    draw_centered_image("TITLESCR", 0);
    if (!interactive) return;
    ui_widget(W_TITLE, 0, 0, L.sw, L.sh, 1);
    PlatImage *img = image("TITLESCR");
    int iw = L.sw, ih = L.sh;
    if (img) plat_image_size(img, &iw, &ih);
    if (L.mono) {
        const char *glyph = "\xe2\x92\xb6";
        int margin = (L.sw - iw) / 2, gw = plat_text_width(FONT_BOLD, glyph, -1), gh = plat_font_height(FONT_BOLD);
        if (margin >= gw + 2 && (plat_ms() / 700) % 2 == 0)
            plat_draw_text(FONT_BOLD, glyph, -1, L.sw - margin + (margin - gw) / 2, L.sh - gh - 6, COL_WHITE);
    } else {
        const char *hint = plat_info()->has_pointer ? "Click or press Enter to begin" : "Press A to begin";
        int band = (L.sh - ih) / 2, fh = plat_font_height(FONT_SMALL);
        if (band >= fh) ui_text_centered(FONT_SMALL, hint, L.sw / 2, L.sh - band + (band - fh) / 2, COL_GREY75);
    }
    if (ui_activated() == W_TITLE || (in->pressed & BTN_A)) {
        state = S_ROSTER;
        memset(selected, 0, sizeof selected);
        tourist = 0;
        ui_set_focus(nroster ? W_ROSTER : W_NEW);
    }
}

static int party_size(void)
{
    int n = tourist;
    for (int i = 0; i < nroster; i++) n += selected[i];
    return n;
}

static void init_player(Player *p, const char *name, int index, uint32_t score, int award)
{
    memset(p, 0, sizeof *p);
    size_t n = strlen(name);
    if (n > sizeof p->name - 1) n = sizeof p->name - 1;
    memcpy(p->name, name, n);
    p->name[n] = 0;
    p->roster = index;
    p->score = score;
    p->award = award;
    p->area = AREA_ALL;
    maze_generate(&p->maze);
    quiz_reset(&p->quiz);
}

static void enter_castle(void)
{
    int n = party_size();
    if (n == 0) { show_msg(data_ui(0x7174), NULL, A_NONE, 0); return; }
    if (n > MAX_PARTY) { show_msg(data_ui(0x7175), NULL, A_NONE, 0); return; }
    nparty = 0;
    turn = 0;
    for (int i = 0; i < nroster; i++)
        if (selected[i]) init_player(&party[nparty++], roster[i].name, i, roster[i].score, roster[i].award);
    if (tourist) init_player(&party[nparty++], data_ui(0x7173), -1, 0, 0);
    start_story(open_pages, NOPEN, A_START);
}

static void screen_roster(const PlatInput *in, int interactive)
{
    char buf[64];
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    PlatImage *bg = image("LOGONSCR");
    int bw = L.sw, bh = L.sh, bx = 0, by = 0;
    if (bg) {
        plat_image_size(bg, &bw, &bh);
        bx = L.mono ? L.sw - bw : (L.sw - bw) / 2;
        by = (L.sh - bh) / 2;
        plat_draw_image(bg, bx, by);
    }
    int px = L.mono ? 2 : bx + 10, py = L.mono ? 2 : by + 10;
    int pw = L.mono ? 196 : 250, ph = L.mono ? L.sh - 4 : bh - 20, pad = L.pad;
    ui_box(px, py, pw, ph);
    int y = py + pad, x = px + pad, w = pw - 2 * pad;
    y += ui_text_block(FONT_SMALL, data_ui(0x7174), x, y, w, COL_INK, 0) + 4;
    int rh = plat_font_height(FONT_BOLD) + 4, bh2 = rh + 2;
    int list_bottom = py + ph - pad - 2 * (bh2 + 4);
    int rows = (list_bottom - y) / rh;
    int total = nroster + 1;
    int f = ui_focus() - W_ROSTER;
    if (ui_focus() == W_TOURIST) f = nroster;
    if (f >= 0 && f < total) {
        if (f < roster_top) roster_top = f;
        if (f >= roster_top + rows) roster_top = f - rows + 1;
    }
    if (roster_top > total - rows) roster_top = total - rows > 0 ? total - rows : 0;
    for (int r = 0; r < rows && roster_top + r < total; r++) {
        int i = roster_top + r, id = i < nroster ? W_ROSTER + i : W_TOURIST;
        int ry = y + r * rh, on = i < nroster ? selected[i] : tourist;
        int hit = interactive && ui_widget(id, x, ry, w, rh, 1);
        int foc = interactive && ui_lit(id), box = rh - 8, bx = x + 4, by = ry + 4;
        if (foc) plat_frame_rect(x, ry, w, rh, 2, L.mono ? COL_BLACK : COL_RED);
        plat_fill_rect(bx, by, box, box, on ? (L.mono ? COL_BLACK : COL_RED) : COL_WHITE);
        plat_frame_rect(bx, by, box, box, 1, COL_INK);
        if (on) {
            plat_line(bx + 2, by + box / 2, bx + box / 2 - 1, by + box - 3, 2, COL_WHITE);
            plat_line(bx + box / 2 - 1, by + box - 3, bx + box - 3, by + 2, 2, COL_WHITE);
        }
        const char *name = i < nroster ? roster[i].name : data_ui(0x7173);
        plat_draw_text(FONT_BOLD, name, -1, x + rh + 2, ry + 2, COL_INK);
        if (i < nroster) {
            snprintf(buf, sizeof buf, "%lu", (unsigned long)roster[i].score);
            int sw = plat_text_width(FONT_SMALL, buf, -1);
            plat_draw_text(FONT_SMALL, buf, -1, x + w - sw - 4, ry + 3, COL_INK);
        }
        if (hit) {
            if (i < nroster) selected[i] = !selected[i];
            else tourist = !tourist;
            if (party_size() > MAX_PARTY) {
                if (i < nroster) selected[i] = 0;
                else tourist = 0;
                show_msg(data_ui(0x7175), NULL, A_NONE, 0);
            }
        }
    }
    int by2 = py + ph - pad - 2 * bh2 - 4, half = (w - 4) / 2;
    if (!interactive) return;
    if (ui_button(W_NEW, data_ui(0x7160), x, by2, half, bh2, nroster < MAX_ROSTER)) {
        namebuf[0] = 0;
        state = S_NAME;
        ui_set_focus(W_KEY);
        text_open = text_native = plat_text_begin("", 16);
    }
    int nsel = 0, only = -1;
    for (int i = 0; i < nroster; i++)
        if (selected[i]) { nsel++; only = i; }
    int dw = w - half - 4, can_delete = nsel == 1 && !tourist;
    if (ui_button(W_DELETE, data_ui(0x7161), x + half + 4, by2, dw, bh2, can_delete)) {
        snprintf(buf, sizeof buf, "%s %s?", data_ui(0x7161), roster[only].name);
        show_msg(buf, NULL, A_DELETE, only);
        msg.cancelable = 1;
    }
    if (ui_button(W_ENTER, "Enter the castle", x, by2 + bh2 + 4, w, bh2, party_size() > 0)) enter_castle();
    if (bg) {
        int dx = bx + bw * 290 / 636, dy = by + bh * 62 / 437, dw = bw * 60 / 636, dh = bh * 146 / 437;
        if (ui_widget(W_DOOR, dx, dy, dw, dh, party_size() > 0)) enter_castle();
        if (ui_focus_shown(W_DOOR)) ui_focus_frame(dx, dy, dw, dh);
    }
    if (in->pressed & BTN_B) state = S_TITLE;
}

static void name_key(const char *k)
{
    int n = (int)strlen(namebuf);
    if (!strcmp(k, "Del")) {
        if (n) namebuf[n - 1] = 0;
    } else if (!strcmp(k, "Done")) {
        if (!n) { state = S_ROSTER; return; }
        for (int i = 0; i < nroster; i++) {
            if (!strcmp(roster[i].name, namebuf) || !strcmp(namebuf, data_ui(0x7173))) {
                show_msg(data_ui(0x7176), NULL, A_NONE, 0);
                return;
            }
        }
        if (nroster < MAX_ROSTER) {
            RosterEntry *e = &roster[nroster];
            memset(e, 0, sizeof *e);
            snprintf(e->name, sizeof e->name, "%s", namebuf);
            selected[nroster] = party_size() < MAX_PARTY;
            nroster++;
            roster_save();
        }
        state = S_ROSTER;
        ui_set_focus(W_ROSTER + nroster - 1);
    } else if (n < NAME_MAX - 1 && n < 16) {
        namebuf[n] = !strcmp(k, "Space") ? ' ' : k[0];
        namebuf[n + 1] = 0;
    }
}

static void screen_name_native(int interactive)
{
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    int pad = L.pad, kb = L.mono ? 178 : 0;
    int w = L.mono ? L.sw - kb - 2 * pad - 8 : 360, fh = plat_font_height(FONT_BOLD) + 8;
    int h = plat_font_height(FONT_TITLE) + fh + 3 * pad + (L.mono ? 0 : plat_font_height(FONT_SMALL) + pad);
    int x = L.mono ? pad + 4 : (L.sw - w) / 2, y = (L.sh - h) / 2;
    ui_box(x - pad, y - pad, w + 2 * pad, h + 2 * pad);
    plat_draw_text(FONT_TITLE, data_ui(0x7160), -1, x, y, COL_INK);
    y += plat_font_height(FONT_TITLE) + pad;
    plat_fill_rect(x, y, w, fh, COL_WHITE);
    plat_frame_rect(x, y, w, fh, 1, COL_INK);
    char shown[NAME_MAX + 2];
    snprintf(shown, sizeof shown, "%s_", namebuf);
    plat_set_clip(x + 2, y, w - 4, fh);
    int tw = plat_text_width(FONT_BOLD, shown, -1);
    plat_draw_text(FONT_BOLD, shown, -1, tw > w - 8 ? x + w - 4 - tw : x + 4, y + 4, COL_INK);
    plat_clear_clip();
    if (!L.mono) plat_draw_text(FONT_SMALL, "Enter: done    Esc: cancel", -1, x, y + fh + pad, ui_dim());
    if (!interactive) return;
    if (!text_open) text_open = plat_text_begin(namebuf, 16);
    int st = plat_text_poll(namebuf, sizeof namebuf);
    if (st == 0) return;
    text_open = 0;
    if (st < 0) state = S_ROSTER;
    else name_key("Done");
}

static void screen_name(const PlatInput *in, int interactive)
{
    if (text_native) {
        screen_name_native(interactive);
        return;
    }
    static const char *rows[] = { "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz" };
    static const char *specials[] = { "Space", "Del", "Done" };
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    int pad = L.pad, kw = (L.sw - 2 * pad - 24) / 13, kh = plat_font_height(FONT_BOLD) + 6;
    int x0 = (L.sw - kw * 13) / 2, w = kw * 13;
    int bh = 4 * kh + kh + 3 * plat_font_height(FONT_BOLD) + 6 * pad;
    int y = (L.sh - bh) / 2;
    ui_box(x0 - pad, y - pad, w + 2 * pad, bh + 2 * pad);
    plat_draw_text(FONT_TITLE, data_ui(0x7160), -1, x0, y, COL_INK);
    y += plat_font_height(FONT_TITLE) + pad;
    plat_fill_rect(x0, y, w, kh, COL_WHITE);
    plat_frame_rect(x0, y, w, kh, 1, COL_INK);
    char shown[NAME_MAX + 2];
    snprintf(shown, sizeof shown, "%s_", namebuf);
    plat_draw_text(FONT_BOLD, shown, -1, x0 + 4, y + 3, COL_INK);
    y += kh + pad;
    char key[2] = { 0, 0 };
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 13; c++) {
            key[0] = rows[r][c];
            if (interactive && ui_button(W_KEY + r * 13 + c, key, x0 + c * kw, y + r * kh, kw - 2, kh - 2, 1)) name_key(key);
            else if (!interactive) ui_button(-1, key, x0 + c * kw, y + r * kh, kw - 2, kh - 2, 1);
        }
    }
    y += 4 * kh + 2;
    int sw = w / 3;
    for (int i = 0; i < 3; i++)
        if (interactive && ui_button(W_KEY + 60 + i, specials[i], x0 + i * sw, y, sw - 2, kh, 1)) name_key(specials[i]);
    if (!interactive) return;
    if (in->pressed & BTN_B) {
        if (namebuf[0]) name_key("Del");
        else state = S_ROSTER;
    }
}

typedef struct {
    const char *s;
    int len, x, y;
    FontId f;
} StoryLine;

static struct {
    char letter[8];
    int x, y, size;
} dropcap;

static int story_has_text(void)
{
    if (story.n == 0) return 0;
    for (int i = 0; i < story.n; i++)
        if (!data_story(story.pages[i])) return 0;
    return 1;
}

static int utf8_len(const char *s)
{
    unsigned char c = (unsigned char)*s;
    return c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
}

static int story_add(StoryLine *out, int n, int max, FontId f, const char *s, int len, int x, int w, int *y, int max_lines)
{
    UiLine tmp[64];
    int k = ui_wrap_len(f, s, len, w, tmp, 64), fh = plat_font_height(f);
    if (max_lines > 0 && k > max_lines) k = max_lines;
    for (int i = 0; i < k && n < max; i++, n++) {
        out[n] = (StoryLine){ s + tmp[i].start, tmp[i].len, x, *y, f };
        *y += fh;
    }
    return n;
}

static int story_layout(StoryLine *out, int max, int w, int *count)
{
    int n = 0, y = 0, gap = plat_font_height(FONT_BODY) / 2, capped = 0;
    dropcap.letter[0] = 0;
    for (int pg = 0; pg < story.n; pg++) {
        const char *t = data_story(story.pages[pg]);
        int has_bold = t && (t[0] == 1 || strstr(t, "\n\n\x01"));
        while (t && *t) {
            const char *end = strstr(t, "\n\n");
            int plen = end ? (int)(end - t) : (int)strlen(t);
            const char *ps = t;
            FontId f = has_bold ? FONT_OLD : FONT_BODY;
            if (*ps == 1) {
                f = FONT_ITALIC;
                ps++;
                plen--;
            }
            int lh = plat_font_height(f), ch = plat_font_height(FONT_INITIAL);
            if (f == FONT_OLD && !capped && ch >= 2 * lh) {
                capped = 1;
                while (plen > 0 && (*ps == '"' || !strncmp(ps, "\xe2\x80\x9c", 3))) {
                    int k = *ps == '"' ? 1 : 3;
                    ps += k;
                    plen -= k;
                }
                int cl = utf8_len(ps);
                memcpy(dropcap.letter, ps, (size_t)cl);
                dropcap.letter[cl] = 0;
                ps += cl;
                plen -= cl;
                int box = ch + 6, beside = (box + lh - 1) / lh;
                dropcap.size = box;
                dropcap.x = 0;
                dropcap.y = y;
                int y0 = y, before = n;
                n = story_add(out, n, max, f, ps, plen, box + 8, w - box - 8, &y, beside);
                const char *rest = n > before ? out[n - 1].s + out[n - 1].len : ps;
                while (rest < ps + plen && (*rest == ' ' || *rest == '\n')) rest++;
                if (y < y0 + box) y = y0 + box;
                n = story_add(out, n, max, f, rest, (int)(ps + plen - rest), 0, w, &y, 0);
            } else {
                n = story_add(out, n, max, f, ps, plen, 0, w, &y, 0);
            }
            y += gap;
            t = end ? end + 2 : NULL;
        }
    }
    *count = n;
    return y + plat_font_height(FONT_BOLD) + gap;
}

static void scroll_rod(int y, int r)
{
    int x0 = L.mono ? 6 : 12, x1 = L.sw - x0;
    Color knob = L.mono ? COL_BLACK : COL_RED;
    plat_fill_rect(x0 - 5, y + r / 4, 7, r - r / 2, knob);
    plat_fill_rect(x1 - 2, y + r / 4, 7, r - r / 2, knob);
    plat_fill_rect(x0, y, x1 - x0, r, L.mono ? COL_GREY50 : COL_GOLD);
    plat_fill_rect(x0, y + 1, x1 - x0, r / 4, L.mono ? COL_WHITE : COL_HILITE);
    plat_fill_rect(x0, y + r - r / 4, x1 - x0, r / 4, L.mono ? COL_BLACK : COL_INK);
    plat_frame_rect(x0, y, x1 - x0, r, 1, COL_BLACK);
}

static void story_text_view(void)
{
    static const char *laid_out;
    static StoryLine lines[256];
    static int nlines, total;
    int rod = L.mono ? 12 : 20, px = L.mono ? 14 : 30, pw = L.sw - 2 * px;
    int pad = L.mono ? 6 : 14, x = px + pad, w = pw - 2 * pad - 8;
    int top = rod + pad, view = L.sh - 2 * rod - 2 * pad;
    if (laid_out != story.pages[0]) {
        total = story_layout(lines, 256, w, &nlines);
        laid_out = story.pages[0];
    }
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    plat_fill_rect(px, rod / 2, pw, L.sh - rod, COL_PARCHMENT);
    if (!L.mono) {
        plat_line(px + 3, rod, px + 3, L.sh - rod, 1, COL_GOLD);
        plat_line(px + pw - 4, rod, px + pw - 4, L.sh - rod, 1, COL_GOLD);
    }
    story.max_scroll = total > view ? total - view : 0;
    plat_set_clip(px, rod, pw, L.sh - 2 * rod);
    if (dropcap.letter[0]) {
        int bx = x + dropcap.x, by = top + dropcap.y - story.scroll + 2, b = dropcap.size;
        plat_fill_rect(bx, by, b, b, L.mono ? COL_BLACK : COL_RED);
        plat_frame_rect(bx, by, b, b, 2, L.mono ? COL_BLACK : COL_GOLD);
        if (!L.mono) plat_frame_rect(bx + 4, by + 4, b - 8, b - 8, 1, COL_GOLD);
        int lw = plat_text_width(FONT_INITIAL, dropcap.letter, -1), lh = plat_font_height(FONT_INITIAL);
        plat_draw_text(FONT_INITIAL, dropcap.letter, -1, bx + (b - lw) / 2, by + (b - lh) / 2, L.mono ? COL_WHITE : COL_HILITE);
    }
    for (int i = 0; i < nlines; i++) {
        int ly = top + lines[i].y - story.scroll;
        if (ly + plat_font_height(lines[i].f) < rod || ly > L.sh - rod) continue;
        plat_draw_text(lines[i].f, lines[i].s, lines[i].len, x + lines[i].x, ly, COL_INK);
    }
    int ay = top + total - plat_font_height(FONT_BOLD) - story.scroll;
    if (ay < L.sh - rod) {
        if (L.mono) ui_text_centered(FONT_BOLD, "\xe2\x92\xb6", L.sw / 2, ay, COL_INK);
        else ui_text_centered(FONT_SMALL, "Click or press Enter to continue", L.sw / 2, ay, COL_RED);
    }
    plat_clear_clip();
    if (story.max_scroll) {
        int track = view - 8, knob = track * view / total + 4, sx = px + pw - pad / 2 - 4;
        int ky = top + 4 + (track - knob) * story.scroll / story.max_scroll;
        plat_fill_rect(sx + 1, top + 4, 2, track, COL_GREY50);
        plat_fill_rect(sx, ky, 4, knob, COL_INK);
    }
    scroll_rod(0, rod);
    scroll_rod(L.sh - rod, rod);
}

static void screen_story(const PlatInput *in, int interactive)
{
    plat_fill_rect(0, 0, L.sw, L.sh, COL_BLACK);
    if (story.index >= story.n) { run_action(story.after, 0); return; }
    int text = story_has_text();
    if (text) {
        story_text_view();
    } else {
        PlatImage *img = image(story.pages[story.index]);
        int w = L.sw, h = 0;
        if (img) plat_image_size(img, &w, &h);
        story.max_scroll = h > L.sh ? h - L.sh : 0;
        draw_centered_image(story.pages[story.index], story.scroll);
    }
    if (!interactive) return;
    ui_widget(W_STORY, 0, 0, L.sw, L.sh, 1);
    int step = plat_font_height(FONT_BODY) * 2;
    int s = crank_steps(in);
    if (in->held & BTN_DOWN) story.scroll += 4;
    if (in->held & BTN_UP) story.scroll -= 4;
    story.scroll += s * step;
    if (story.scroll < 0) story.scroll = 0;
    if (story.scroll > story.max_scroll) story.scroll = story.max_scroll;
    if (!text && story.max_scroll && story.scroll < story.max_scroll) {
        int ax = L.sw - 14, ay = L.sh - 12;
        plat_fill_rect(ax - 2, ay - 2, 14, 12, COL_BLACK);
        for (int i = 0; i < 5; i++) plat_fill_rect(ax + i, ay + i, 10 - 2 * i, 1, COL_WHITE);
    }
    if (ui_activated() == W_STORY || (in->pressed & BTN_A)) {
        if (text && story.scroll < story.max_scroll) {
            story.scroll += L.sh - 4 * L.pad - 2 * plat_font_height(FONT_BODY);
            if (story.scroll > story.max_scroll) story.scroll = story.max_scroll;
            return;
        }
        story.index = text ? story.n : story.index + 1;
        story.scroll = 0;
        if (story.index >= story.n) run_action(story.after, 0);
    } else if (in->pressed & BTN_B) {
        story.index = story.n;
        run_action(story.after, 0);
    }
}

static void screen_room(const PlatInput *in, int interactive)
{
    Player *p = current();
    if (!p) { state = S_TITLE; return; }
    audio_atrium(p->award >= MASTER_AWARD);
    if (view_dropdown_open()) {
        ui_freeze(1);
        if (L.panel_in_hud) {
            view_room(p, 0);
            view_panel(p, L.hud_x, L.hud_y, L.hud_w, L.hud_h, 0);
        } else {
            view_panel(p, 0, 0, L.sw, L.sh, 1);
        }
        ui_freeze(0);
        view_dropdown(in, interactive);
        return;
    }
    if (panel_open && !L.panel_in_hud) {
        view_panel(p, 0, 0, L.sw, L.sh, 1);
        if (interactive && (ui_activated() == W_BACK || (in->pressed & BTN_B))) {
            panel_open = 0;
            ui_set_focus(W_HOTSPOT);
        }
        return;
    }
    view_room(p, interactive);
    if (L.panel_in_hud) view_panel(p, L.hud_x, L.hud_y, L.hud_w, L.hud_h, 0);
    else view_hud(p);
    if (!interactive) return;
    int id = ui_activated();
    if (!L.panel_in_hud && (in->pressed & BTN_B)) {
        panel_open = 1;
        ui_set_focus(W_LEVEL + p->level);
        return;
    }
    if (id < W_HOTSPOT || id >= W_PANEL) return;
    int click = id - W_HOTSPOT;
    if (click <= DIR_W) {
        Room *r = maze_here(&p->maze);
        if (!maze_has_door(r, click)) return;
        if (r->opened >> click & 1) {
            walk(p, click);
            if (!msg.active) next_turn();
        } else {
            audio_sfx(SND_KNOCK);
            ask_question(p, click);
        }
    } else if (click == DIR_STAIRS) {
        stairs(p);
    } else if (click >= PAINTING_FIRST && click < PAINTING_FIRST + 9) {
        char buf[192];
        snprintf(buf, sizeof buf, "Would you like to see an article about %s?", category_names[painting_cat(click - PAINTING_FIRST)]);
        show_msg(buf, NULL, A_ARTICLE, click - PAINTING_FIRST);
        msg.cancelable = 1;
    } else if (click == ATRIUM_ID) {
        audio_mode(MUSIC_ENDING);
        speak(FINAL_SPEAKER, A_ENDING);
    } else if (click >= 7 && click < FIRST_SPEAKER + NSPEAKERS) {
        speak(click, A_NONE);
    }
}

static void source_tip(int id, int right, int top, int max_w)
{
    char text[160] = "Encarta";
    size_t len = strlen(text);
    for (int k = 0; k < qb.nedition; k++)
        if (qb.editions[id] >> k & 1)
            len += (size_t)snprintf(text + len, sizeof text - len, "%s %s", len > 7 ? "," : "", qb.edition_name[k]);
    UiLine lines[4];
    int fh = plat_font_height(FONT_SMALL), n = ui_wrap(FONT_SMALL, text, max_w - 12, lines, 4), w = 0;
    for (int i = 0; i < n; i++) {
        int lw = plat_text_width(FONT_SMALL, text + lines[i].start, lines[i].len);
        if (lw > w) w = lw;
    }
    int x = right - w - 12;
    ui_box(x, top, w + 12, n * fh + 8);
    for (int i = 0; i < n; i++)
        plat_draw_text(FONT_SMALL, text + lines[i].start, lines[i].len, x + 6, top + 4 + i * fh, COL_INK);
}

static void screen_question(const PlatInput *in, uint32_t dt, int interactive)
{
    Player *p = current();
    char buf[96];
    if (interactive && !msg.active) {
        qs.tick -= (int32_t)dt;
        while (qs.tick <= 0) {
            qs.tick += 1000;
            if (qs.timer > 0) qs.timer--;
        }
    }
    int x, y, w, h, pad = L.pad;
    int timer_w = plat_text_width(FONT_TITLE, "88", -1) + 10, timer_h = plat_font_height(FONT_TITLE) + 2;
    int fh = plat_font_height(FONT_BOLD), label_w = plat_text_width(FONT_BOLD, "D. ", -1);
    if (L.mono) {
        x = 0; y = 0; w = L.sw; h = L.sh;
    } else {
        w = L.scene_w - 40 < 560 ? L.scene_w - 40 : 560;
        int tw0 = w - 2 * pad - 4, top = plat_font_height(FONT_SMALL) + 2 + ui_text_height(FONT_BODY, qs.q.clue, tw0 - timer_w - 4);
        h = pad + (top > timer_h ? top : timer_h) + 2 * pad + pad;
        for (int s = 0; s < 4; s++) {
            UiLine tmp[4];
            h += ui_wrap(FONT_BOLD, qs.q.answer[qs.order[s]], tw0 - label_w - 4, tmp, 4) * fh + 6;
        }
        x = L.scene_x + (L.scene_w - w) / 2;
        y = (L.scene_h - h) / 2 > 8 ? (L.scene_h - h) / 2 : 8;
        if (y + h > L.sh - 8) y = L.sh - 8 - h;
    }
    view_room(p, 0);
    if (L.panel_in_hud) {
        ui_freeze(1);
        view_panel(p, L.hud_x, L.hud_y, L.hud_w, L.hud_h, 0);
        ui_freeze(0);
    }
    ui_box(x, y, w, h);
    if (!L.mono) plat_frame_rect(x + 4, y + 4, w - 8, h - 8, 1, COL_GOLD);
    int tx = x + pad + 2, tw = w - 2 * pad - 4, ty = y + pad;
    snprintf(buf, sizeof buf, "%s %d", data_ui(0x7165), p->level + 1);
    plat_draw_text(FONT_SMALL, category_names[qs.cat], -1, tx, ty, COL_RED);
    int lw = plat_text_width(FONT_SMALL, buf, -1);
    snprintf(buf, sizeof buf, "%d", qs.timer);
    plat_fill_rect(tx + tw - timer_w, ty, timer_w, timer_h, qs.timer <= 10 ? COL_RED : COL_INK);
    ui_text_centered(FONT_TITLE, buf, tx + tw - timer_w / 2, ty + 1, COL_WHITE);
    snprintf(buf, sizeof buf, "%s %d", data_ui(0x7165), p->level + 1);
    int level_x = tx + tw - timer_w - lw - 6;
    plat_draw_text(FONT_SMALL, buf, -1, level_x, ty, COL_INK);
    PlatImage *logo = L.mono || !qb.nedition ? NULL : image("ENCARTA");
    int logo_x = level_x - 22, logo_y = ty;
    if (logo) plat_draw_image(logo, logo_x, logo_y);
    ty += plat_font_height(FONT_SMALL) + 2;
    int clue_w = tw - timer_w - 4;
    ty += ui_text_block(FONT_BODY, qs.q.clue, tx, ty, ty < y + pad + timer_h ? clue_w : tw, COL_INK, 0);
    if (ty < y + pad + timer_h) ty = y + pad + timer_h;
    ty += pad;
    plat_line(tx, ty, tx + tw, ty, 1, COL_RED);
    ty += pad;
    int steps = interactive && !msg.active ? crank_steps(in) : 0;
    for (int s = 0; s < 4; s++) {
        const char *text = qs.q.answer[qs.order[s]];
        UiLine lines[4];
        int n = ui_wrap(FONT_BOLD, text, tw - label_w - 4, lines, 4);
        int rh = n * fh + 4, id = W_ANSWER + s;
        int hit = interactive && ui_widget(id, tx, ty, tw, rh, !qs.disabled[s]);
        int foc = interactive && !qs.disabled[s] && ui_lit(id);
        if (foc) plat_fill_rect(tx, ty, tw, rh, L.mono ? COL_BLACK : COL_RED);
        Color tc = qs.disabled[s] ? ui_dim() : foc ? COL_WHITE : COL_INK;
        plat_draw_text(FONT_BOLD, data_ui(0x716b + s), -1, tx + 2, ty + 2, tc);
        for (int i = 0; i < n; i++)
            plat_draw_text(FONT_BOLD, text + lines[i].start, lines[i].len, tx + 2 + label_w, ty + 2 + i * fh, tc);
        if (qs.disabled[s]) plat_line(tx + label_w, ty + 2 + fh / 2, tx + tw - 4, ty + 2 + fh / 2, 1, COL_INK);
        if (hit) answer(p, s);
        ty += rh + 2;
    }
    if (logo && in->pointer_valid && in->px >= logo_x && in->py >= logo_y && in->px < logo_x + 16 && in->py < logo_y + 16)
        source_tip(qs.q.id, logo_x + 16, logo_y + 20, tw);
    if (steps) {
        int f = ui_focus() - W_ANSWER, dir = steps > 0 ? 1 : 3, count = steps > 0 ? steps : -steps;
        if (f < 0 || f > 3) f = 0;
        while (count--) {
            int g = f;
            do g = (g + dir) % 4; while (qs.disabled[g] && g != f);
            f = g;
        }
        ui_set_focus(W_ANSWER + f);
    }
}

static void draw_msg(const PlatInput *in)
{
    int pad = L.pad * 2, w = L.mono ? L.sw - 16 : 520;
    if (w > L.sw - 16) w = L.sw - 16;
    int iw = 0, ih = 0;
    PlatImage *img = msg.image ? image(msg.image) : NULL;
    if (img) plat_image_size(img, &iw, &ih);
    int th = ui_text_height(FONT_BODY, msg.text, w - 2 * pad);
    int bh = plat_font_height(FONT_BOLD) + 6;
    int h = pad + (img ? ih + pad : 0) + th + pad + bh + pad;
    int max_h = L.sh - 12, view_h = th;
    if (h > max_h) {
        view_h = th - (h - max_h);
        h = max_h;
    }
    msg.max_scroll = th - view_h;
    int x = (L.sw - w) / 2, y = (L.sh - h) / 2;
    ui_box(x, y, w, h);
    int ty = y + pad;
    if (img) {
        plat_draw_image(img, x + (w - iw) / 2, ty);
        ty += ih + pad;
    }
    plat_set_clip(x + pad, ty, w - 2 * pad, view_h);
    ui_text_block(FONT_BODY, msg.text, x + pad, ty - msg.scroll, w - 2 * pad, COL_INK, img != NULL);
    plat_clear_clip();
    if (msg.max_scroll > 0 && msg.scroll < msg.max_scroll)
        plat_fill_rect(x + w - pad / 2 - 2, ty + view_h - 6, 4, 6, COL_RED);
    int bw = 100 > w / 3 ? w / 3 : 100;
    int ok = ui_button(W_MSG_OK, "OK", x + (w - bw) / 2, y + h - pad - bh, bw, bh, 1);
    if (msg.cancelable) {
        const char *hint = L.mono ? "\xe2\x92\xb7 cancel" : "Esc: cancel";
        int hw = plat_text_width(FONT_SMALL, hint, -1);
        plat_draw_text(FONT_SMALL, hint, -1, x + w - pad - hw, y + h - pad - bh + (bh - plat_font_height(FONT_SMALL)) / 2, ui_dim());
    }
    ui_set_focus(W_MSG_OK);
    int s = crank_steps(in);
    if (in->held & BTN_DOWN) msg.scroll += 3;
    if (in->held & BTN_UP) msg.scroll -= 3;
    msg.scroll += s * plat_font_height(FONT_BODY);
    if (msg.scroll < 0) msg.scroll = 0;
    if (msg.scroll > msg.max_scroll) msg.scroll = msg.max_scroll;
    if (ok || (in->pressed & BTN_B)) {
        msg.active = 0;
        Action a = ok || !msg.cancelable ? msg.after : A_NONE;
        msg.after = A_NONE;
        run_action(a, msg.arg);
        if (state == S_QUESTION) ui_set_focus(plat_info()->has_pointer ? -1 : W_ANSWER);
    }
}

static void screen_error(void)
{
    plat_fill_rect(0, 0, L.sw, L.sh, COL_WHITE);
    ui_text_block(FONT_BODY, "The asset pack is missing or damaged. Build it from your Encarta 96 CD with \"make assets\".",
                  10, 10, L.sw - 20, COL_BLACK, 0);
}

int game_init(void)
{
    rng_seed(plat_seed());
    const PlatInfo *pi = plat_info();
    L.sw = pi->width;
    L.sh = pi->height;
    if (data_load()) {
        state = S_ERROR;
        return 0;
    }
    layout_init();
    audio_init();
    roster_load();
    audio_mode(MUSIC_CASTLE);
    state = S_TITLE;
    return 0;
}

static int needs_redraw(const PlatInput *in, uint32_t dt)
{
    static int last_state = -1, last_px, last_py, frames_left = 2;
    static uint32_t quiet;
    int moved = in->pointer_valid && (in->px != last_px || in->py != last_py);
    last_px = in->px;
    last_py = in->py;
    if (in->pressed || in->held || in->clicked || moved || (in->crank_delta != 0 && !in->crank_docked) ||
        (int)state != last_state || state == S_QUESTION || (state == S_NAME && text_native) || state == S_TITLE || view_animating())
        frames_left = 3;
    last_state = (int)state;
    quiet += dt;
    if (frames_left > 0 || quiet >= 1000) {
        if (frames_left > 0) frames_left--;
        quiet = 0;
        return 1;
    }
    return 0;
}

static void sync_theme(void)
{
    int on = qb.edition >= 0 && !strcmp(qb.edition_name[qb.edition], "1993");
    if (!data_theme(on)) return;
    for (int i = 0; i < nparty; i++) maze_redecorate(&party[i].maze);
    audio_theme(on ? "93-" : "");
}

int game_frame(const PlatInput *in, uint32_t dt)
{
    if (dt > 100) dt = 100;
    if (state == S_ERROR) {
        screen_error();
        return 1;
    }
    sync_theme();
    audio_update(dt);
    view_update(dt);
    if (!needs_redraw(in, dt)) return 0;
    ui_begin(in, 1);
    int live = !msg.active;
    switch (state) {
    case S_TITLE: screen_title(in, live); break;
    case S_ROSTER: screen_roster(in, live); break;
    case S_NAME: screen_name(in, live); break;
    case S_STORY: screen_story(in, live); break;
    case S_ROOM: screen_room(in, live); break;
    case S_QUESTION: screen_question(in, dt, live); break;
    case S_ERROR: break;
    }
    if (msg.active) draw_msg(in);
    if (plat_info()->has_pointer) plat_set_cursor(ui_hover_id() >= 0);
    return 1;
}

void game_command(GameCommand cmd)
{
    switch (cmd) {
    case CMD_TOGGLE_SOUND:
        audio_set(!audio_sound_on(), audio_music_on());
        roster_save();
        break;
    case CMD_TOGGLE_MUSIC:
        audio_set(audio_sound_on(), !audio_music_on());
        roster_save();
        break;
    case CMD_TO_TITLE:
        if (state == S_QUESTION) audio_mode(MUSIC_CASTLE);
        msg.active = 0;
        panel_open = 0;
        nparty = 0;
        view_dropdown_close();
        audio_ambient(0);
        state = S_TITLE;
        break;
    case CMD_SHOW_MAP:
        if (state == S_ROOM && !L.panel_in_hud) panel_open = 1;
        break;
    default:
        break;
    }
}

int game_editions(void) { return qb.nedition; }

const char *game_edition_name(int index)
{
    return index >= 0 && index < qb.nedition ? qb.edition_name[index] : "All";
}

int game_edition(void) { return qb.edition; }

void game_set_edition(int index)
{
    edition_select(index);
    roster_save();
}

int game_option(GameCommand cmd)
{
    if (cmd == CMD_TOGGLE_SOUND) return audio_sound_on();
    if (cmd == CMD_TOGGLE_MUSIC) return audio_music_on();
    return 0;
}

void game_pause(void) {}
void game_resume(void) {}

void game_shutdown(void)
{
    for (int i = 0; i < ncache; i++) plat_image_free(cache[i].img);
    ncache = 0;
    data_free();
}

static void goto_room(int award)
{
    nparty = 0;
    turn = 0;
    init_player(&party[nparty++], data_ui(0x7173), -1, 0, award);
    state = S_ROOM;
    audio_ambient(1);
}

// Jumps straight to a screen for scripted captures; returns 0 on success
int game_goto(const char *name)
{
    msg.active = 0;
    panel_open = 0;
    if (!strcmp(name, "title")) {
        nparty = 0;
        state = S_TITLE;
    } else if (!strcmp(name, "roster")) {
        nparty = 0;
        state = S_ROSTER;
        memset(selected, 0, sizeof selected);
        tourist = 0;
        ui_set_focus(nroster ? W_ROSTER : W_NEW);
    } else if (!strcmp(name, "room")) {
        goto_room(0);
    } else if (!strcmp(name, "atrium")) {
        goto_room(MASTER_AWARD);
    } else if (!strcmp(name, "map")) {
        goto_room(0);
        current()->maze.lit = 1;
        if (!L.panel_in_hud) panel_open = 1;
    } else if (!strcmp(name, "question")) {
        goto_room(0);
        for (int d = 0; d <= DIR_W; d++) {
            if (maze_has_door(maze_here(&current()->maze), d)) {
                ask_question(current(), d);
                break;
            }
        }
    } else if (!strcmp(name, "talk")) {
        goto_room(0);
        speak(FIRST_SPEAKER + rng() % NSPEAKERS, A_NONE);
    } else if (!strcmp(name, "scroll")) {
        goto_room(0);
        start_story(open_pages, NOPEN, A_START);
    } else if (!strcmp(name, "ending")) {
        goto_room(MASTER_AWARD);
        const char *page = end_pages[rng() % NEND];
        start_story(&page, page ? 1 : 0, A_FINISHED);
    } else {
        return -1;
    }
    return 0;
}
