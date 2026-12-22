// Headless platform for core unit tests: files come from $MM_PACK, drawing is ignored.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "plat.h"

static PlatInfo info = { 400, 240, 1, 0, 1, 0, 0 };
const PlatInfo *plat_info(void) { return &info; }
PlatImage *plat_image_load(const char *name) { (void)name; return NULL; }
void plat_image_free(PlatImage *img) { (void)img; }
void plat_image_size(const PlatImage *img, int *w, int *h) { (void)img; *w = *h = 0; }
void plat_draw_image(const PlatImage *img, int x, int y) { (void)img; (void)x; (void)y; }
void plat_fill_rect(int x, int y, int w, int h, Color c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void plat_frame_rect(int x, int y, int w, int h, int t, Color c) { (void)x; (void)y; (void)w; (void)h; (void)t; (void)c; }
void plat_line(int x0, int y0, int x1, int y1, int t, Color c) { (void)x0; (void)y0; (void)x1; (void)y1; (void)t; (void)c; }
void plat_set_clip(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
void plat_clear_clip(void) {}
void plat_set_cursor(int c) { (void)c; }
void plat_open_url(const char *u) { (void)u; }
int plat_font_height(FontId f) { (void)f; return 12; }
int plat_text_width(FontId f, const char *s, int len) { (void)f; int n = 0; for (int i = 0; len < 0 ? s[i] : i < len; i++) n += 6; return n; }
void plat_draw_text(FontId f, const char *s, int len, int x, int y, Color c) { (void)f; (void)s; (void)len; (void)x; (void)y; (void)c; }
void plat_sfx_play(int id) { (void)id; }
int plat_music_play(const char *name, int loop, uint32_t ms) { (void)name; (void)loop; (void)ms; return 0; }
uint32_t plat_music_position(void) { return 0; }
int plat_text_begin(const char *t, int n) { (void)t; (void)n; return 0; }
int plat_text_poll(char *b, int n) { (void)b; (void)n; return -1; }
void plat_music_stop(void) {}
int plat_music_playing(void) { return 0; }

void *plat_file_read(const char *path, size_t *len)
{
    char full[512];
    const char *pack = getenv("MM_PACK");
    snprintf(full, sizeof full, "%s/%s", pack ? pack : "build/pack/mono", path);
    FILE *f = fopen(full, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *buf = malloc(n ? (size_t)n : 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    fclose(f);
    if (len) *len = (size_t)n;
    return buf;
}

void *plat_save_read(const char *name, size_t *len) { (void)name; (void)len; return NULL; }
int plat_save_write(const char *name, const void *d, size_t len) { (void)name; (void)d; (void)len; return 0; }
void plat_free(void *p) { free(p); }
uint32_t plat_ms(void) { return 0; }
uint32_t plat_seed(void) { return 1; }
void plat_quit(void) {}

void plat_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
