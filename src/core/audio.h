#ifndef MM_AUDIO_H
#define MM_AUDIO_H
#include <stdint.h>

enum {
    SND_AMB_COUNT = 24,
    SND_DOOROPEN = 24,
    SND_FOOT1 = 25,
    SND_KNOCK = 30,
    SND_MATCH1 = 31,
    SND_MATCH2 = 32,
    SND_RIGHT = 33,
    SND_WRONG = 34
};

typedef enum { MUSIC_NONE, MUSIC_CASTLE, MUSIC_QUESTION, MUSIC_ATRIUM, MUSIC_ENDING } MusicMode;

void audio_init(void);
void audio_update(uint32_t dt_ms);
void audio_mode(MusicMode m);
void audio_atrium(int in_atrium);
void audio_sfx(int id);
void audio_ambient(int on);
void audio_set(int sound_on, int music_on);
int audio_sound_on(void);
int audio_music_on(void);
void audio_theme(const char *prefix);

#endif
