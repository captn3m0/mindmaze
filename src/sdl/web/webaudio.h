// C side of Module.mmAudio (see pre.js); the browser plays OGG directly.
#ifndef WEBAUDIO_H
#define WEBAUDIO_H
#include <emscripten.h>

EM_JS_DEPS(mmaudio, "$UTF8ToString");

EM_JS(void, mm_sfx_play, (const char *name), { Module.mmAudio.sfx(UTF8ToString(name)); });
EM_JS(int, mm_music_play, (const char *name, int loop, int ms), { return Module.mmAudio.musicPlay(UTF8ToString(name), loop, ms); });
EM_JS(void, mm_music_stop, (void), { Module.mmAudio.musicStop(); });
EM_JS(int, mm_music_playing, (void), { return Module.mmAudio.musicPlaying(); });
EM_JS(int, mm_music_pos, (void), { return Module.mmAudio.musicPos(); });

#endif
