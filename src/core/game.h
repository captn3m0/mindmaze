#ifndef MM_GAME_H
#define MM_GAME_H

#include "plat.h"

typedef enum {
    CMD_TOGGLE_SOUND,
    CMD_TOGGLE_MUSIC,
    CMD_TO_TITLE,
    CMD_SHOW_MAP,
    CMD_COUNT
} GameCommand;

int game_init(void);
int game_frame(const PlatInput *in, uint32_t dt_ms);
void game_command(GameCommand cmd);
int game_option(GameCommand cmd);
void game_pause(void);
void game_resume(void);
void game_shutdown(void);
int game_goto(const char *name);

#endif
