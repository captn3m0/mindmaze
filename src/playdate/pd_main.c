#include <string.h>
#include "data.h"
#include "game.h"
#include "pd_priv.h"

PlaydateAPI *pd;

static int init_failed;
static int quit_requested;
static unsigned last_ms;
static PDMenuItem *item_audio, *item_edition;

static int use_lua;
static char kb_text[256];
static int kb_max, kb_done, kb_active;

static int frame(int kb_visible)
{
    PDButtons cur, pushed, released;
    PlatInput in;
    unsigned now = pd->system->getCurrentTimeMilliseconds();
    unsigned dt = now - last_ms;
    last_ms = now;
    if (init_failed) return 1;
    memset(&in, 0, sizeof in);
    in.crank_docked = pd->system->isCrankDocked();
    pd->system->getButtonState(&cur, &pushed, &released);
    if (!kb_visible) {
        in.held = (cur & kButtonLeft ? BTN_LEFT : 0) | (cur & kButtonRight ? BTN_RIGHT : 0) | (cur & kButtonUp ? BTN_UP : 0) |
                  (cur & kButtonDown ? BTN_DOWN : 0) | (cur & kButtonA ? BTN_A : 0) | (cur & kButtonB ? BTN_B : 0);
        in.pressed = (pushed & kButtonLeft ? BTN_LEFT : 0) | (pushed & kButtonRight ? BTN_RIGHT : 0) | (pushed & kButtonUp ? BTN_UP : 0) |
                     (pushed & kButtonDown ? BTN_DOWN : 0) | (pushed & kButtonA ? BTN_A : 0) | (pushed & kButtonB ? BTN_B : 0);
        in.crank_delta = in.crank_docked ? 0.0f : pd->system->getCrankChange();
    } else {
        pd->system->getCrankChange();
    }
    int drew = game_frame(&in, dt > 100 ? 100 : dt);
    if (pd_autorun_step()) quit_requested = 1;
    if (quit_requested) pd->system->exitToLauncher();
    return drew;
}

static int update(void *ud)
{
    (void)ud;
    return frame(0);
}

static void set_text(const char *t)
{
    size_t n = strlen(t);
    if (n >= sizeof kb_text) n = sizeof kb_text - 1;
    memcpy(kb_text, t, n);
    kb_text[n] = 0;
}

static int lua_frame(lua_State *L)
{
    (void)L;
    frame(pd->lua->getArgBool(1));
    return 0;
}

static int lua_text(lua_State *L)
{
    (void)L;
    set_text(pd->lua->getArgString(1));
    return 0;
}

static int lua_done(lua_State *L)
{
    (void)L;
    kb_done = pd->lua->getArgBool(1) ? 1 : -1;
    set_text(pd->lua->getArgString(2));
    return 0;
}

int plat_text_begin(const char *initial, int max_bytes)
{
    const char *err = NULL;
    if (!use_lua) return 0;
    set_text(initial ? initial : "");
    kb_max = max_bytes;
    kb_done = 0;
    kb_active = 1;
    pd->lua->pushString(kb_text);
    if (!pd->lua->callFunction("mm_show", 1, &err)) {
        plat_log("keyboard: %s", err ? err : "failed");
        kb_active = 0;
        return 0;
    }
    return 1;
}

int plat_text_poll(char *buf, int cap)
{
    int n = (int)strlen(kb_text), done = kb_done;
    if (kb_max > 0 && n > kb_max) n = kb_max;
    if (n > cap - 1) n = cap - 1;
    while (n > 0 && (kb_text[n] & 0xc0) == 0x80) n--;
    memcpy(buf, kb_text, (size_t)n);
    buf[n] = 0;
    if (!kb_active) return -1;
    if (done) {
        kb_active = 0;
        kb_done = 0;
    }
    return done;
}

static void edition_cb(void *ud)
{
    (void)ud;
    game_set_edition(pd->system->getMenuItemValue(item_edition));
}

static void restart_cb(void *ud)
{
    (void)ud;
    game_command(CMD_TO_TITLE);
}

// Audio choices: 0 all, 1 music only, 2 sound only
static int audio_value(void)
{
    int s = game_option(CMD_TOGGLE_SOUND), m = game_option(CMD_TOGGLE_MUSIC);
    if (!s && !m) {
        game_command(CMD_TOGGLE_SOUND);
        return 2;
    }
    return s && m ? 0 : m ? 1 : 2;
}

static void audio_cb(void *ud)
{
    static const int want_sound[] = { 1, 0, 1 }, want_music[] = { 1, 1, 0 };
    int v = pd->system->getMenuItemValue(item_audio);
    (void)ud;
    if (v < 0 || v > 2) return;
    if ((game_option(CMD_TOGGLE_SOUND) != 0) != want_sound[v]) game_command(CMD_TOGGLE_SOUND);
    if ((game_option(CMD_TOGGLE_MUSIC) != 0) != want_music[v]) game_command(CMD_TOGGLE_MUSIC);
}

// The core may change toggles itself, so the choice is refreshed whenever the menu opens
static void sync_menu(void)
{
    if (item_audio) pd->system->setMenuItemValue(item_audio, audio_value());
    if (item_edition) pd->system->setMenuItemValue(item_edition, game_edition());
}

static void build_menu(void)
{
    static const char *audio_opts[] = { "All", "Music only", "Sound only" };
    item_audio = pd->system->addOptionsMenuItem("Audio", audio_opts, 3, audio_cb, NULL);
    pd->system->setMenuItemValue(item_audio, audio_value());
    static const char *editions[MAX_EDITIONS + 1];
    int n = game_editions();
    for (int i = 0; i <= n; i++) editions[i] = game_edition_name(i);
    if (n) {
        item_edition = pd->system->addOptionsMenuItem("Edition", editions, n + 1, edition_cb, NULL);
        pd->system->setMenuItemValue(item_edition, game_edition());
    }
    pd->system->addMenuItem("Restart", restart_cb, NULL);
}

void plat_quit(void) { quit_requested = 1; }

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI *playdate, PDSystemEvent event, uint32_t arg)
{
    (void)arg;
    switch (event) {
    case kEventInit:
        pd = playdate;
        pd->display->setRefreshRate(30);
        {
            FileStat st;
            use_lua = pd->file->stat("main.pdz", &st) == 0;
        }
        if (!use_lua) pd->system->setUpdateCallback(update, NULL);
        pd_gfx_init();
        pd_audio_init();
        last_ms = pd->system->getCurrentTimeMilliseconds();
        if (game_init() != 0) {
            init_failed = 1;
            pd_show_error("MindMaze could not start: game data missing. See the log.");
        }
        if (!init_failed) pd_autorun_load();
        build_menu();
        break;
    case kEventInitLua: {
        const char *err = NULL;
        if (!pd->lua->addFunction(lua_frame, "mm.frame", &err) || !pd->lua->addFunction(lua_text, "mm.text", &err) ||
            !pd->lua->addFunction(lua_done, "mm.done", &err))
            plat_log("lua register: %s", err ? err : "failed");
        break;
    }
    case kEventPause:
        if (!init_failed) {
            sync_menu();
            game_pause();
        }
        break;
    case kEventResume:
        if (!init_failed) game_resume();
        last_ms = pd->system->getCurrentTimeMilliseconds();
        break;
    case kEventTerminate:
        if (!init_failed) game_shutdown();
        pd_audio_shutdown();
        pd_gfx_shutdown();
        break;
    default:
        break;
    }
    return 0;
}
