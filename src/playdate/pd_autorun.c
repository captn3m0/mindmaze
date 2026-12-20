// Scripted captures: autorun.txt in the data folder drives game_goto and saves frames to shots/.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "pd_priv.h"
#include "rng.h"

static char *text;
static size_t pos;
static int wait_frames;

void pd_autorun_load(void)
{
    SDFile *f = pd->file->open("autorun.txt", kFileReadData);
    if (!f) return;
    pd->file->seek(f, 0, SEEK_END);
    int size = pd->file->tell(f);
    pd->file->seek(f, 0, SEEK_SET);
    if (size > 0) {
        text = pd->system->realloc(NULL, (size_t)size + 1);
        int got = pd->file->read(f, text, (unsigned)size);
        text[got > 0 ? got : 0] = 0;
        plat_log("autorun: %d bytes", size);
    }
    pd->file->close(f);
}

static void shot(const char *name)
{
    char path[96];
    uint8_t row[LCD_COLUMNS / 8];
    snprintf(path, sizeof path, "shots/%s.pbm", name);
    pd->file->mkdir("shots");
    SDFile *f = pd->file->open(path, kFileWrite);
    if (!f) {
        plat_log("autorun: cannot write %s", path);
        return;
    }
    const uint8_t *frame = pd->graphics->getFrame();
    pd->file->write(f, "P4\n400 240\n", 11);
    for (int y = 0; y < LCD_ROWS; y++) {
        for (int x = 0; x < LCD_COLUMNS / 8; x++) row[x] = (uint8_t)~frame[y * LCD_ROWSIZE + x];
        pd->file->write(f, row, sizeof row);
    }
    pd->file->close(f);
    plat_log("autorun: wrote %s", path);
}

// Runs after each drawn frame; returns 1 when the script asks to quit
int pd_autorun_step(void)
{
    if (!text) return 0;
    if (wait_frames > 0) {
        wait_frames--;
        return 0;
    }
    while (text[pos]) {
        char *line = text + pos, *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        pos += strlen(line) + (nl ? 1 : 0);
        char *save, *cmd = strtok_r(line, " \t\r", &save), *arg = strtok_r(NULL, " \t\r", &save);
        if (!cmd || cmd[0] == '#') continue;
        if (!strcmp(cmd, "wait") && arg) {
            wait_frames = atoi(arg);
            return 0;
        } else if (!strcmp(cmd, "seed") && arg) {
            rng_seed((uint32_t)strtoul(arg, NULL, 0));
        } else if (!strcmp(cmd, "state") && arg) {
            if (game_goto(arg)) plat_log("autorun: unknown state '%s'", arg);
        } else if (!strcmp(cmd, "shot") && arg) {
            shot(arg);
        } else if (!strcmp(cmd, "quit")) {
            return 1;
        } else {
            plat_log("autorun: bad command '%s'", cmd);
        }
    }
    return 0;
}
