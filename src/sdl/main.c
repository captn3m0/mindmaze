#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "sdl_int.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#define FRAME_MS 33

typedef struct {
    enum { S_WAIT, S_PRESS, S_DOWN, S_UP, S_SHOT, S_CRANK, S_LOG, S_QUIT, S_MOVE, S_CLICK, S_CMD, S_TYPE } op;
    int a, b;
    char text[256];
} ScriptCmd;

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *target;
static SDL_Surface *hsurf;
static int dirty = 1;
static uint32_t kb_held, pad_held, script_held, ev_pressed, prev_held;
static int ptr_valid, ptr_x, ptr_y, clicked;
static float crank_acc;
static SDL_Gamepad *pad;
static ScriptCmd *script;
static int nscript, spos, sbusy;
static uint32_t srelease_mask;
static const char *shots_dir = "shots";
static int shot_every, frame_no, max_frames = -1;
static int has_script;
static uint64_t last_ns;
static int cur_scale = 1;

// resizes the colour render target to the window's real pixel density
static void rescale(void)
{
    int pw = 0, ph = 0;
    if (!win || sdl_mono || !SDL_GetWindowSizeInPixels(win, &pw, &ph) || pw <= 0 || ph <= 0) return;
    float f = SDL_min((float)pw / LOGICAL_W, (float)ph / LOGICAL_H);
    int s = (int)(f + 0.5f);
    if (s < 1) s = 1;
    if (s > 4) s = 4;
    if (s == cur_scale) return;
    SDL_Texture *nt = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, LOGICAL_W * s, LOGICAL_H * s);
    if (!nt) return;
    SDL_SetTextureScaleMode(nt, SDL_SCALEMODE_PIXELART);
    SDL_SetRenderTarget(ren, nt);
    SDL_SetRenderScale(ren, 1.f, 1.f);
    SDL_RenderTexture(ren, target, NULL, NULL);
    SDL_DestroyTexture(target);
    target = nt;
    cur_scale = s;
    sdl_gfx_set_scale(s);
    dirty = 1;
}

static uint32_t btn_by_name(const char *s)
{
    static const char *n[] = { "left", "right", "up", "down", "a", "b", "menu" };
    for (int i = 0; i < 7; i++) if (!strcmp(s, n[i])) return 1u << i;
    return 0;
}

static int text_on;
static void text_append(const char *t);

static int load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512];
    int cap = 0;
    if (!f) return -1;
    while (fgets(line, sizeof line, f)) {
        char w[64] = "", s1[256] = "", *p = line;
        ScriptCmd c = { 0 };
        int x = 0, k;
        line[strcspn(line, "\r\n")] = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#') continue;
        k = sscanf(p, "%63s %255s %d", w, s1, &x);
        if (!strcmp(w, "wait")) { c.op = S_WAIT; c.a = atoi(s1); }
        else if (!strcmp(w, "press")) { c.op = S_PRESS; c.a = (int)btn_by_name(s1); c.b = k >= 3 ? x : 2; }
        else if (!strcmp(w, "down")) { c.op = S_DOWN; c.a = (int)btn_by_name(s1); }
        else if (!strcmp(w, "up")) { c.op = S_UP; c.a = (int)btn_by_name(s1); }
        else if (!strcmp(w, "shot")) { c.op = S_SHOT; snprintf(c.text, sizeof c.text, "%s", s1); }
        else if (!strcmp(w, "crank")) { c.op = S_CRANK; c.a = (int)(atof(s1) * 16); }
        else if (!strcmp(w, "log")) { c.op = S_LOG; snprintf(c.text, sizeof c.text, "%s", p + 3 < line + strlen(line) ? p + 4 : ""); }
        else if (!strcmp(w, "quit")) c.op = S_QUIT;
        else if (!strcmp(w, "type")) { c.op = S_TYPE; snprintf(c.text, sizeof c.text, "%s", p + 4 < line + strlen(line) ? p + 5 : ""); }
        else if (!strcmp(w, "move") || !strcmp(w, "click")) {
            c.op = w[0] == 'm' ? S_MOVE : S_CLICK;
            c.a = atoi(s1);
            c.b = x;
        } else if (!strcmp(w, "cmd")) {
            c.op = S_CMD;
            c.a = !strcmp(s1, "sound") ? CMD_TOGGLE_SOUND : !strcmp(s1, "music") ? CMD_TOGGLE_MUSIC
                : !strcmp(s1, "title") ? CMD_TO_TITLE : CMD_SHOW_MAP;
        } else {
            fprintf(stderr, "script: unknown command '%s'\n", w);
            fclose(f);
            return -1;
        }
        if ((c.op == S_PRESS || c.op == S_DOWN || c.op == S_UP) && !c.a) {
            fprintf(stderr, "script: bad button '%s'\n", s1);
            fclose(f);
            return -1;
        }
        if (nscript == cap) {
            cap = cap ? cap * 2 : 64;
            script = realloc(script, (size_t)cap * sizeof *script);
        }
        script[nscript++] = c;
    }
    fclose(f);
    return 0;
}

static SDL_Surface *grab(void)
{
    if (sdl_mono) {
        SDL_Surface *m = SDL_CreateSurfaceFrom(SDL_MONO_W, SDL_MONO_H, SDL_PIXELFORMAT_RGBA32, (void *)sdl_mono_rgba(), SDL_MONO_W * 4);
        SDL_Surface *copy = m ? SDL_DuplicateSurface(m) : NULL;
        SDL_DestroySurface(m);
        return copy;
    }
    if (target) SDL_SetRenderTarget(ren, target);
    SDL_Surface *s = SDL_RenderReadPixels(ren, NULL);
    if (target) SDL_SetRenderTarget(ren, NULL);
    return s;
}

static void write_shot(const char *name)
{
    char path[1100];
    SDL_Surface *s = grab();
    if (!s) {
        plat_log("shot failed: %s", SDL_GetError());
        return;
    }
    SDL_CreateDirectory(shots_dir);
    snprintf(path, sizeof path, "%s/%s.png", shots_dir, name);
    if (!SDL_SavePNG(s, path)) plat_log("shot write failed: %s", SDL_GetError());
    SDL_DestroySurface(s);
}

// returns nonzero when the script is finished
static int script_step(void)
{
    ScriptCmd *c;
    if (!has_script) return 0;
    if (sbusy > 0) {
        if (--sbusy == 0 && srelease_mask) {
            script_held &= ~srelease_mask;
            srelease_mask = 0;
            sbusy = 1;
        }
        if (sbusy > 0) return 0;
    }
    while (spos < nscript) {
        c = &script[spos++];
        switch (c->op) {
        case S_WAIT: sbusy = c->a; if (sbusy > 0) return 0; break;
        case S_PRESS: script_held |= (uint32_t)c->a; srelease_mask = (uint32_t)c->a; sbusy = c->b > 0 ? c->b : 1; return 0;
        case S_DOWN: script_held |= (uint32_t)c->a; break;
        case S_UP: script_held &= ~(uint32_t)c->a; break;
        case S_SHOT: write_shot(c->text); break;
        case S_CRANK: crank_acc += (float)c->a / 16.f; break;
        case S_LOG: plat_log("[script] %s", c->text); break;
        case S_QUIT: sdl_be.quit = 1; return 1;
        case S_TYPE: if (text_on) text_append(c->text); break;
        case S_MOVE: ptr_valid = 1; ptr_x = c->a; ptr_y = c->b; break;
        case S_CLICK: ptr_valid = 1; ptr_x = c->a; ptr_y = c->b; clicked = 1; sbusy = 1; return 0;
        case S_CMD: game_command((GameCommand)c->a); break;
        }
    }
    return 1;
}

static uint32_t key_btn(SDL_Keycode k)
{
    switch (k) {
    case SDLK_LEFT: return BTN_LEFT;
    case SDLK_RIGHT: return BTN_RIGHT;
    case SDLK_UP: return BTN_UP;
    case SDLK_DOWN: return BTN_DOWN;
    case SDLK_Z: case SDLK_RETURN: case SDLK_SPACE: return BTN_A;
    case SDLK_X: case SDLK_BACKSPACE: case SDLK_ESCAPE: return BTN_B;
    case SDLK_TAB: return BTN_MENU;
    default: return 0;
    }
}

static uint32_t pad_btn(int b)
{
    switch (b) {
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return BTN_LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return BTN_RIGHT;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return BTN_UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return BTN_DOWN;
    case SDL_GAMEPAD_BUTTON_SOUTH: return BTN_A;
    case SDL_GAMEPAD_BUTTON_EAST: return BTN_B;
    case SDL_GAMEPAD_BUTTON_START: return BTN_MENU;
    default: return 0;
    }
}

static int text_on, text_state, text_max;
static char text_buf[256];

static void text_append(const char *t)
{
    size_t n = strlen(text_buf);
    while (*t) {
        size_t k = 1;
        while ((t[k] & 0xc0) == 0x80) k++;
        if (n + k > (size_t)text_max) break;
        memcpy(text_buf + n, t, k);
        n += k;
        t += k;
    }
    text_buf[n] = 0;
}

int plat_text_begin(const char *initial, int max_bytes)
{
    text_max = max_bytes < (int)sizeof text_buf - 1 ? max_bytes : (int)sizeof text_buf - 1;
    text_buf[0] = 0;
    text_append(initial ? initial : "");
    text_on = 1;
    text_state = 0;
    kb_held = 0;
    if (win) SDL_StartTextInput(win);
    return 1;
}

int plat_text_poll(char *buf, int cap)
{
    int s = text_state;
    snprintf(buf, (size_t)cap, "%s", text_buf);
    if (s) {
        text_on = 0;
        text_state = 0;
        if (win) SDL_StopTextInput(win);
    }
    return s;
}

static void handle_event(SDL_Event *e)
{
    uint32_t b;
    if (text_on && e->type == SDL_EVENT_TEXT_INPUT) {
        text_append(e->text.text);
        return;
    }
    if (text_on && e->type == SDL_EVENT_KEY_DOWN) {
        size_t n = strlen(text_buf);
        if (e->key.key == SDLK_BACKSPACE && n) {
            do n--; while (n && (text_buf[n] & 0xc0) == 0x80);
            text_buf[n] = 0;
        } else if (e->key.key == SDLK_RETURN || e->key.key == SDLK_KP_ENTER) {
            text_state = 1;
        } else if (e->key.key == SDLK_ESCAPE) {
            text_state = -1;
        }
        return;
    }
    switch (e->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: sdl_be.quit = 1; break;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) break;
        if (e->key.key == SDLK_F1) game_command(CMD_TOGGLE_SOUND);
        else if (e->key.key == SDLK_F2) game_command(CMD_TOGGLE_MUSIC);
        else if (e->key.key == SDLK_F10) game_command(CMD_TO_TITLE);
        else if (e->key.key == SDLK_M) game_command(CMD_SHOW_MAP);
        else if ((b = key_btn(e->key.key))) { kb_held |= b; ev_pressed |= b; }
        break;
    case SDL_EVENT_KEY_UP:
        if ((b = key_btn(e->key.key))) kb_held &= ~b;
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (!pad) pad = SDL_OpenGamepad(e->gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (pad && SDL_GetGamepadID(pad) == e->gdevice.which) { SDL_CloseGamepad(pad); pad = NULL; pad_held = 0; }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if ((b = pad_btn(e->gbutton.button))) { pad_held |= b; ev_pressed |= b; }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if ((b = pad_btn(e->gbutton.button))) pad_held &= ~b;
        break;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        SDL_ConvertEventToRenderCoordinates(ren, e);
        {
            float x = e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.x : e->button.x;
            float y = e->type == SDL_EVENT_MOUSE_MOTION ? e->motion.y : e->button.y;
            ptr_valid = 1;
            ptr_x = (int)x;
            ptr_y = (int)y;
            if (e->type == SDL_EVENT_MOUSE_BUTTON_UP && e->button.button == SDL_BUTTON_LEFT
                && x >= 0 && y >= 0 && x < plat_info()->width && y < plat_info()->height)
                clicked = 1;
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL: crank_acc += e->wheel.y * 15.f; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: game_pause(); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: game_resume(); break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: dirty = 1; break;
    default: break;
    }
}

static void present(void)
{
    if (!win) return;
    if (sdl_mono) SDL_UpdateTexture(target, NULL, sdl_mono_rgba(), SDL_MONO_W * 4);
    else {
        SDL_SetRenderTarget(ren, NULL);
        SDL_SetRenderScale(ren, 1.f, 1.f);
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderTexture(ren, target, NULL, NULL);
    SDL_RenderPresent(ren);
    if (!sdl_mono) {
        SDL_SetRenderTarget(ren, target);
        SDL_SetRenderScale(ren, (float)cur_scale, (float)cur_scale);
    }
}

static void usage(void)
{
    fputs("usage: mindmaze [--pack DIR] [--scale N] [--headless] [--frames N] [--script FILE]\n"
          "                [--shots DIR] [--shot-every K] [--seed N] [--mono] [--lcd] [--font PATH]\n", stderr);
}

static int exists(const char *p)
{
    SDL_PathInfo pi;
    return SDL_GetPathInfo(p, &pi);
}

static int step(void)
{
    SDL_Event ev;
    uint32_t dt = FRAME_MS;
    while (SDL_PollEvent(&ev)) handle_event(&ev);
    rescale();
    if (sdl_be.headless) {
        sdl_be.vclock_ms += FRAME_MS;
    } else {
        uint64_t now = SDL_GetTicksNS();
        dt = (uint32_t)((now - last_ns) / 1000000);
        if (dt > 100) dt = 100;
        last_ns = now;
    }
    int done = script_step();
    PlatInput in = { 0 };
    in.held = kb_held | pad_held | script_held;
    in.pressed = (in.held & ~prev_held) | ev_pressed;
    prev_held = in.held;
    ev_pressed = 0;
    in.pointer_valid = ptr_valid;
    in.px = ptr_x;
    in.py = ptr_y;
    in.clicked = clicked;
    clicked = 0;
    in.crank_delta = crank_acc;
    crank_acc = 0;
    if (text_on) {
        if (in.pressed & BTN_A) text_state = 1;
        else if (in.pressed & BTN_B) text_state = -1;
        memset(&in, 0, sizeof in);
    }
    if (game_frame(&in, dt) || dirty) {
        present();
        dirty = 0;
    }
    frame_no++;
    if (sdl_be.headless) sdl_audio_mix_virtual(FRAME_MS);
    if (shot_every > 0 && frame_no % shot_every == 0) {
        char nm[32];
        snprintf(nm, sizeof nm, "frame_%05d", frame_no);
        write_shot(nm);
    }
    if (max_frames >= 0 && frame_no >= max_frames) return 1;
    if (done && has_script && max_frames < 0) return 1;
    #ifndef __EMSCRIPTEN__
    if (!sdl_be.headless) {
        uint64_t el = (SDL_GetTicksNS() - last_ns) / 1000000;
        if (el < FRAME_MS) SDL_Delay((uint32_t)(FRAME_MS - el));
    }
    #endif
    return sdl_be.quit;
}

#ifdef __EMSCRIPTEN__
static void web_step(void)
{
    step();
}
#endif

int main(int argc, char **argv)
{
    const char *script_path = NULL;
    int scale = 0, lw, lh;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        int more = i + 1 < argc;
        if (!strcmp(a, "--pack") && more) snprintf(sdl_be.pack, sizeof sdl_be.pack, "%s", argv[++i]);
        else if (!strcmp(a, "--scale") && more) scale = atoi(argv[++i]);
        else if (!strcmp(a, "--mono")) sdl_mono = 1;
        else if (!strcmp(a, "--lcd")) sdl_lcd = 1;
        else if (!strcmp(a, "--headless")) sdl_be.headless = 1;
        else if (!strcmp(a, "--frames") && more) max_frames = atoi(argv[++i]);
        else if (!strcmp(a, "--script") && more) script_path = argv[++i];
        else if (!strcmp(a, "--shots") && more) shots_dir = argv[++i];
        else if (!strcmp(a, "--shot-every") && more) shot_every = atoi(argv[++i]);
        else if (!strcmp(a, "--seed") && more) { sdl_be.seed = (uint32_t)strtoul(argv[++i], NULL, 0); sdl_be.seed_set = 1; }
        else if (!strcmp(a, "--font") && more) snprintf(sdl_be.font, sizeof sdl_be.font, "%s", argv[++i]);
        else { usage(); return 2; }
    }
#ifdef __EMSCRIPTEN__
    if (!sdl_be.pack[0]) snprintf(sdl_be.pack, sizeof sdl_be.pack, "/pack");
    if (!sdl_be.font[0]) snprintf(sdl_be.font, sizeof sdl_be.font, "/fonts/NotoSerif-Regular.ttf");
#endif
    if (!sdl_be.pack[0]) {
        const char *base = SDL_GetBasePath();
        char cand[1000];
        const char *fb = sdl_mono ? "build/pack/mono" : "build/pack/color";
        snprintf(cand, sizeof cand, "%spack", base ? base : "./");
        snprintf(sdl_be.pack, sizeof sdl_be.pack, "%s", exists(cand) ? cand : fb);
    }
    lw = sdl_mono ? SDL_MONO_W : LOGICAL_W;
    lh = sdl_mono ? SDL_MONO_H : LOGICAL_H;
    sdl_be.virtual_clock = sdl_be.headless;
    if (sdl_be.headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        if (max_frames < 0 && !script_path) max_frames = 60;
    }
    if (script_path) {
        if (load_script(script_path)) { fprintf(stderr, "cannot load script %s\n", script_path); return 2; }
        has_script = 1;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD | (sdl_be.headless ? 0 : SDL_INIT_AUDIO))) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (sdl_be.headless) {
        if (sdl_mono || scale < 1) scale = 1;
        hsurf = SDL_CreateSurface(lw * scale, lh * scale, SDL_PIXELFORMAT_RGBA32);
        ren = SDL_CreateSoftwareRenderer(hsurf);
        if (ren && scale > 1) SDL_SetRenderScale(ren, (float)scale, (float)scale);
        cur_scale = scale;
        char *sd = NULL;
        if (asprintf(&sd, "%s/save/", shots_dir) > 0) {
            snprintf(sdl_be.save_dir, sizeof sdl_be.save_dir, "%s", sd);
            free(sd);
        }
    } else {
        if (scale <= 0) {
            SDL_Rect r;
            scale = SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r) && r.w >= lw * 2 + 120 && r.h >= lh * 2 + 120 ? 2 : 1;
        }
        SDL_WindowFlags wf = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef __EMSCRIPTEN__
        wf |= SDL_WINDOW_FILL_DOCUMENT;
#endif
        win = SDL_CreateWindow("MindMaze", lw * scale, lh * scale, wf);
        ren = win ? SDL_CreateRenderer(win, NULL) : NULL;
        if (ren) {
            SDL_SetRenderLogicalPresentation(ren, lw, lh, SDL_LOGICAL_PRESENTATION_LETTERBOX);
            target = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, sdl_mono ? SDL_TEXTUREACCESS_STREAMING : SDL_TEXTUREACCESS_TARGET, lw, lh);
            SDL_SetTextureScaleMode(target, SDL_SCALEMODE_PIXELART);
            if (!sdl_mono) SDL_SetRenderTarget(ren, target);
        }
        char *pp = SDL_GetPrefPath("MindMazePort", "MindMaze");
        if (pp) snprintf(sdl_be.save_dir, sizeof sdl_be.save_dir, "%s", pp);
        SDL_free(pp);
    }
    if (!ren) {
        fprintf(stderr, "renderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_CreateDirectory(sdl_be.save_dir);
    if (sdl_gfx_init(ren, target != NULL)) return 1;
    if (sdl_be.headless && cur_scale > 1) { int s = cur_scale; cur_scale = 1; sdl_gfx_set_scale(s); cur_scale = s; }
    sdl_audio_init(sdl_be.headless);
    if (game_init()) {
        plat_log("game_init failed");
        return 1;
    }

    last_ns = SDL_GetTicksNS();
    int status = 0;
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(web_step, 0, 1);
#endif
    while (!step()) {
    }
    if (sdl_be.headless) sdl_audio_report();
    game_shutdown();
    sdl_audio_shutdown();
    sdl_gfx_shutdown();
    if (target) SDL_DestroyTexture(target);
    SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    if (hsurf) SDL_DestroySurface(hsurf);
    SDL_Quit();
    free(script);
    return status;
}
