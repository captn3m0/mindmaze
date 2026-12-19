// Music sequencing from 0x4dba62/0x4dbc14: intro, random loops, and n-m transitions.
#include <stdio.h>
#include "audio.h"
#include "plat.h"
#include "rng.h"

typedef enum { PH_IDLE, PH_INTRO, PH_LOOP, PH_TRANS, PH_QUESTION } Phase;

static Phase phase;
static MusicMode mode;
static int loop_no = 1, next_loop = 1, sound_on = 1, music_on = 1, ambient_on;
static int32_t ambient_ms, retry_ms;
static char cur_name[16], bg_name[16];
static Phase bg_phase;
static uint32_t bg_pos;

static void play_at(const char *name, int loop, uint32_t ms)
{
    snprintf(cur_name, sizeof cur_name, "%s", name);
    if (music_on && !plat_music_play(name, loop, ms) && retry_ms <= 0) {
        plat_log("music %s unavailable", name);
        retry_ms = 30000;
    }
}

static void play(const char *name, int loop)
{
    play_at(name, loop, 0);
}

static void play_loop(int n)
{
    char name[16];
    snprintf(name, sizeof name, "BGLOOP%d", n);
    loop_no = n;
    phase = PH_LOOP;
    play(name, 0);
}

static void rearm_ambient(void)
{
    ambient_ms = (rng() % 30 + 8) * 1000;
}

void audio_init(void)
{
    phase = PH_IDLE;
    mode = MUSIC_NONE;
    rearm_ambient();
}

void audio_mode(MusicMode m)
{
    if (m == mode) return;
    MusicMode old = mode;
    mode = m;
    if (m == MUSIC_NONE) {
        plat_music_stop();
        phase = PH_IDLE;
    } else if (m == MUSIC_QUESTION) {
        bg_name[0] = 0;
        if (old == MUSIC_CASTLE && plat_music_playing()) {
            snprintf(bg_name, sizeof bg_name, "%s", cur_name);
            bg_pos = plat_music_position();
            bg_phase = phase;
        }
        phase = PH_QUESTION;
        play("QUESTION", 1);
    } else if (old == MUSIC_QUESTION) {
        if (bg_name[0]) {
            phase = bg_phase;
            play_at(bg_name, 0, bg_pos);
        } else {
            play_loop(loop_no);
        }
    } else {
        phase = PH_INTRO;
        play("INTRO", 0);
    }
}

void audio_update(uint32_t dt_ms)
{
    if (ambient_on && sound_on) {
        ambient_ms -= (int32_t)dt_ms;
        if (ambient_ms <= 0) {
            plat_sfx_play(rng() % SND_AMB_COUNT);
            rearm_ambient();
        }
    }
    if (retry_ms > 0) {
        retry_ms -= (int32_t)dt_ms;
        return;
    }
    if (!music_on || mode != MUSIC_CASTLE || plat_music_playing()) return;
    if (phase == PH_INTRO || phase == PH_IDLE) {
        play_loop(rng() % 3 + 1);
    } else if (phase == PH_LOOP) {
        char name[8];
        do next_loop = rng() % 3 + 1; while (next_loop == loop_no);
        snprintf(name, sizeof name, "%d-%d", loop_no, next_loop);
        phase = PH_TRANS;
        play(name, 0);
    } else if (phase == PH_TRANS) {
        play_loop(next_loop);
    }
}

void audio_sfx(int id)
{
    if (sound_on) plat_sfx_play(id);
}

void audio_ambient(int on)
{
    if (on && !ambient_on) rearm_ambient();
    ambient_on = on;
}

void audio_set(int s, int m)
{
    sound_on = s;
    if (m == music_on) return;
    music_on = m;
    if (!m) {
        plat_music_stop();
    } else if (mode == MUSIC_QUESTION) {
        play("QUESTION", 1);
    } else if (mode == MUSIC_CASTLE) {
        play_loop(loop_no);
    }
}

int audio_sound_on(void) { return sound_on; }
int audio_music_on(void) { return music_on; }
