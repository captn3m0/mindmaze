#ifndef MM_UI_H
#define MM_UI_H
#include "plat.h"

enum { UI_MAX = 96, UI_LINES = 64 };

typedef struct {
    int start, len;
} UiLine;

void ui_begin(const PlatInput *in, int navigate);
void ui_freeze(int on);
int ui_widget(int id, int x, int y, int w, int h, int enabled);
int ui_focused(int id);
int ui_hovered(int id);
int ui_focus_shown(int id);
int ui_lit(int id);
int ui_hover_id(void);
void ui_set_focus(int id);
int ui_focus(void);
int ui_activated(void);

int ui_wrap(FontId f, const char *s, int width, UiLine *lines, int max);
int ui_wrap_len(FontId f, const char *s, int len, int width, UiLine *lines, int max);
int ui_text_block(FontId f, const char *s, int x, int y, int w, Color c, int center);
int ui_text_height(FontId f, const char *s, int w);
void ui_text_centered(FontId f, const char *s, int cx, int y, Color c);
void ui_box(int x, int y, int w, int h);
void ui_focus_frame(int x, int y, int w, int h);
Color ui_dim(void);
int ui_button(int id, const char *label, int x, int y, int w, int h, int enabled);

#endif
