#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sdl_int.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

Backend sdl_be;

#ifdef __EMSCRIPTEN__
EM_JS_DEPS(mmurl, "$UTF8ToString");
EM_JS(void, mm_open_url, (const char *url), { window.open(UTF8ToString(url), '_blank', 'noopener'); });
#endif

void plat_open_url(const char *url)
{
#ifdef __EMSCRIPTEN__
    mm_open_url(url);
#else
    if (!sdl_be.headless) SDL_OpenURL(url);
#endif
}

char *sdl_pack_path(const char *rel)
{
    size_t n = strlen(sdl_be.pack) + strlen(rel) + 2;
    char *p = malloc(n);
    snprintf(p, n, "%s/%s", sdl_be.pack, rel);
    return p;
}

static void *read_all(const char *path, size_t *len)
{
    size_t n = 0;
    void *d = SDL_LoadFile(path, &n);
    if (!d) return NULL;
    void *copy = malloc(n ? n : 1);
    memcpy(copy, d, n);
    SDL_free(d);
    if (len) *len = n;
    return copy;
}

void *plat_file_read(const char *path, size_t *len)
{
    char *full = sdl_pack_path(path);
    void *d = read_all(full, len);
    free(full);
    return d;
}

static int save_path(const char *name, char *out, size_t n)
{
    for (const char *c = name; *c; c++)
        if (*c == '/' || *c == '\\' || (c[0] == '.' && c[1] == '.')) return -1;
    snprintf(out, n, "%s%s", sdl_be.save_dir, name);
    return 0;
}

void *plat_save_read(const char *name, size_t *len)
{
    char path[1200];
    if (save_path(name, path, sizeof path)) return NULL;
    return read_all(path, len);
}

int plat_save_write(const char *name, const void *data, size_t len)
{
    char path[1200], tmp[1210];
    if (save_path(name, path, sizeof path)) return -1;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    SDL_IOStream *io = SDL_IOFromFile(tmp, "wb");
    if (!io) return -1;
    int ok = SDL_WriteIO(io, data, len) == len;
    ok = SDL_CloseIO(io) && ok;
    if (!ok || !SDL_RenamePath(tmp, path)) {
        SDL_RemovePath(tmp);
        return -1;
    }
#ifdef __EMSCRIPTEN__
    EM_ASM(FS.syncfs(false, function() {}));
#endif
    return 0;
}

void plat_free(void *p) { free(p); }

uint32_t plat_ms(void) { return sdl_be.virtual_clock ? sdl_be.vclock_ms : (uint32_t)SDL_GetTicks(); }

uint32_t plat_seed(void)
{
    if (sdl_be.seed_set) return sdl_be.seed;
    return (uint32_t)time(NULL) ^ (uint32_t)SDL_GetPerformanceCounter();
}

void plat_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("[mm] ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

void plat_quit(void) { sdl_be.quit = 1; }
