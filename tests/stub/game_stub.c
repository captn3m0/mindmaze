// Stand-in core that exercises every plat.h call, for bringing up a backend.
#include <stdio.h>
#include <string.h>
#include "game.h"

static PlatImage *img;
static int bx = 40, by = 40, frames, music_on, sound_on = 1;
static float crank;
static char last[64] = "none";

int game_init(void)
{
    size_t n = 0;
    void *gb = plat_file_read("data/items.csv", &n);
    plat_log("stub: data/items.csv %s (%u bytes)", gb ? "found" : "missing", (unsigned)n);
    plat_free(gb);
    img = plat_image_load("TITLESCR");
    return 0;
}

static void text(FontId f, int x, int y, const char *s)
{
    plat_draw_text(f, s, -1, x, y, COL_INK);
}

int game_frame(const PlatInput *in, uint32_t dt_ms)
{
    const PlatInfo *pi = plat_info();
    char buf[128];
    frames++;
    if (in->held & BTN_LEFT) bx -= 2;
    if (in->held & BTN_RIGHT) bx += 2;
    if (in->held & BTN_UP) by -= 2;
    if (in->held & BTN_DOWN) by += 2;
    if (in->pressed & BTN_A) { if (sound_on) plat_sfx_play(33); strcpy(last, "A"); }
    if (in->pressed & BTN_B) { if (sound_on) plat_sfx_play(34); strcpy(last, "B"); }
    if (in->pressed & BTN_MENU) game_command(CMD_TOGGLE_MUSIC);
    crank += in->crank_delta;

    plat_fill_rect(0, 0, pi->width, pi->height, COL_PARCHMENT);
    if (img) plat_draw_image(img, 0, 0);
    for (int c = 0; c < COL_COUNT; c++)
        plat_fill_rect(4 + c * 18, pi->height - 22, 16, 16, (Color)c);
    plat_frame_rect(2, pi->height - 24, COL_COUNT * 18 + 4, 20, 1, COL_BLACK);
    text(FONT_TITLE, 8, 4, "MindMaze backend test");
    text(FONT_BODY, 8, 30, "Café Müller, Señor Dvořák: é ü ñ ç ß");
    text(FONT_BOLD, 8, 30 + plat_font_height(FONT_BODY) + 2, "A. Bold answer text");
    snprintf(buf, sizeof buf, "f%d dt%u held%02x last %s crank %.0f%s ptr %d,%d",
             frames, (unsigned)dt_ms, (unsigned)in->held, last, crank,
             in->crank_docked ? " docked" : "", in->px, in->py);
    text(FONT_SMALL, 8, 90, buf);
    snprintf(buf, sizeof buf, "music %s playing %d", music_on ? "on" : "off", plat_music_playing());
    text(FONT_SMALL, 8, 90 + plat_font_height(FONT_SMALL) + 2, buf);
    plat_set_clip(bx - 10, by - 10, 30, 30);
    plat_fill_rect(bx - 20, by - 20, 60, 60, COL_GREY50);
    plat_clear_clip();
    plat_frame_rect(bx, by, 20, 20, 2, COL_RED);
    plat_line(bx, by, bx + 20, by + 20, 1, COL_BLACK);
    if (in->pointer_valid) {
        plat_line(in->px - 5, in->py, in->px + 5, in->py, 1, COL_BLACK);
        plat_line(in->px, in->py - 5, in->px, in->py + 5, 1, COL_BLACK);
    }
    return 1;
}

void game_command(GameCommand cmd)
{
    if (cmd == CMD_TOGGLE_MUSIC) {
        music_on = !music_on;
        if (music_on) plat_music_play("INTRO", 1, 0);
        else plat_music_stop();
    } else if (cmd == CMD_TOGGLE_SOUND) {
        sound_on = !sound_on;
    }
}

int game_option(GameCommand cmd)
{
    return cmd == CMD_TOGGLE_MUSIC ? music_on : cmd == CMD_TOGGLE_SOUND ? sound_on : 0;
}

void game_pause(void) {}
void game_resume(void) {}
void game_shutdown(void) { plat_image_free(img); }
