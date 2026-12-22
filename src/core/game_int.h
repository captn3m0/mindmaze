#ifndef MM_GAME_INT_H
#define MM_GAME_INT_H
#include <stdint.h>
#include "audio.h"
#include "data.h"
#include "game.h"
#include "maze.h"
#include "quiz.h"
#include "ui.h"

enum { MAX_PARTY = 5, MAX_ROSTER = 24, NAME_MAX = 24, GOAL = 20000, MASTER_AWARD = 5, TIMER_START = 66 };

enum {
    W_HOTSPOT = 100,
    W_PANEL = 200,
    W_LEVEL = 210,
    W_AREA_PREV = 220,
    W_AREA_NEXT = 221,
    W_MATCH = 222,
    W_BACK = 223,
    W_EDITION = 224,
    W_ANSWER = 300,
    W_ROSTER = 400,
    W_TOURIST = 440,
    W_NEW = 441,
    W_DELETE = 442,
    W_ENTER = 443,
    W_DOOR = 444,
    W_MSG_OK = 500,
    W_KEY = 600,
    W_TITLE = 700,
    W_STORY = 701,
    W_EDITION_ITEM = 800,
    ATRIUM_ID = 0x1e,
    PAINTING_FIRST = 0x1f,
    FINAL_SPEAKER = 29
};

typedef struct {
    int sw, sh, mono, pad;
    int scene_x, scene_y, scene_w, scene_h;
    int hud_x, hud_y, hud_w, hud_h;
    int panel_in_hud;
} Layout;

typedef struct {
    char name[NAME_MAX];
    uint32_t score;
    int award;
} RosterEntry;

typedef struct {
    char name[NAME_MAX];
    int roster;
    uint32_t score;
    int award, level, area;
    Maze maze;
    Quiz quiz;
} Player;

extern Layout L;
extern Player party[MAX_PARTY];
extern int nparty, turn;
extern RosterEntry roster[MAX_ROSTER];
extern int nroster;

PlatImage *image(const char *name);
Player *current(void);
int award_for(uint32_t score);
void format1(char *out, int cap, const char *fmt, const char *arg);

void view_room(Player *p, int interactive);
void view_hud(Player *p);
void view_panel(Player *p, int x, int y, int w, int h, int with_back);
void view_map(Maze *m, int x, int y, int size);
void view_hotspot_rect(const Item *it, int *x, int *y, int *w, int *h);
void view_toast(const char *text, uint32_t ms);
void view_update(uint32_t dt);
int view_animating(void);
int view_dropdown_open(void);
void view_dropdown(const PlatInput *in, int interactive);
void view_dropdown_close(void);

void roster_load(void);
void roster_save(void);
void roster_store(Player *p);
void roster_delete(int index);

#endif
