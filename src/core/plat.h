#ifndef MM_PLAT_H
#define MM_PLAT_H

// Services every platform backend provides to the portable core; see docs/PLATFORM.md.
#include <stddef.h>
#include <stdint.h>

typedef struct PlatImage PlatImage;

typedef enum {
    COL_BLACK,
    COL_WHITE,
    COL_GREY25,
    COL_GREY50,
    COL_GREY75,
    COL_PARCHMENT,
    COL_INK,
    COL_RED,
    COL_GOLD,
    COL_HILITE,
    COL_COUNT
} Color;

typedef enum {
    FONT_SMALL,
    FONT_BODY,
    FONT_BOLD,
    FONT_TITLE,
    FONT_ITALIC,
    FONT_OLD,
    FONT_INITIAL,
    FONT_COUNT
} FontId;

enum {
    BTN_LEFT = 1 << 0,
    BTN_RIGHT = 1 << 1,
    BTN_UP = 1 << 2,
    BTN_DOWN = 1 << 3,
    BTN_A = 1 << 4,
    BTN_B = 1 << 5,
    BTN_MENU = 1 << 6
};

typedef struct {
    uint32_t held;
    uint32_t pressed;
    int pointer_valid;
    int px, py;
    int clicked;
    int crank_docked;
    float crank_delta;
} PlatInput;

typedef struct {
    int width, height;
    int mono;
    int has_pointer;
    int has_crank;
    int has_browser;
    int native_menu;
} PlatInfo;

const PlatInfo *plat_info(void);

PlatImage *plat_image_load(const char *name);
void plat_image_free(PlatImage *img);
void plat_image_size(const PlatImage *img, int *w, int *h);
void plat_draw_image(const PlatImage *img, int x, int y);

void plat_fill_rect(int x, int y, int w, int h, Color c);
void plat_frame_rect(int x, int y, int w, int h, int thickness, Color c);
void plat_line(int x0, int y0, int x1, int y1, int thickness, Color c);
void plat_set_cursor(int clickable);
void plat_open_url(const char *url);
void plat_set_clip(int x, int y, int w, int h);
void plat_clear_clip(void);

int plat_font_height(FontId f);
int plat_text_width(FontId f, const char *utf8, int len);
void plat_draw_text(FontId f, const char *utf8, int len, int x, int y, Color c);

void plat_sfx_play(int id);
int plat_music_play(const char *name, int loop, uint32_t start_ms);
uint32_t plat_music_position(void);
void plat_music_stop(void);
int plat_music_playing(void);

int plat_text_begin(const char *initial, int max_bytes);
int plat_text_poll(char *buf, int cap);

void *plat_file_read(const char *path, size_t *len);
void *plat_save_read(const char *name, size_t *len);
int plat_save_write(const char *name, const void *data, size_t len);
void plat_free(void *p);

uint32_t plat_ms(void);
uint32_t plat_seed(void);
void plat_log(const char *fmt, ...);
void plat_quit(void);

#endif
