#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "pd_priv.h"

static void *read_all(const char *path, FileOptions opt, size_t *len)
{
    FileStat st;
    if (len) *len = 0;
    if (pd->file->stat(path, &st) != 0) return NULL;
    SDFile *f = pd->file->open(path, opt);
    if (!f) return NULL;
    uint8_t *buf = malloc((size_t)st.size + 1);
    size_t got = 0;
    while (buf && got < (size_t)st.size) {
        int n = pd->file->read(f, buf + got, (unsigned)(st.size - got));
        if (n <= 0) break;
        got += (size_t)n;
    }
    pd->file->close(f);
    if (!buf || got != (size_t)st.size) {
        free(buf);
        return NULL;
    }
    buf[got] = 0;
    if (len) *len = got;
    return buf;
}

void *plat_file_read(const char *path, size_t *len) { return read_all(path, kFileRead, len); }
void *plat_save_read(const char *name, size_t *len) { return read_all(name, kFileReadData, len); }
void plat_free(void *p) { free(p); }

int plat_save_write(const char *name, const void *data, size_t len)
{
    char tmp[96];
    snprintf(tmp, sizeof tmp, "%s.tmp", name);
    SDFile *f = pd->file->open(tmp, kFileWrite);
    if (!f) return 0;
    size_t done = 0;
    while (done < len) {
        int n = pd->file->write(f, (const uint8_t *)data + done, (unsigned)(len - done));
        if (n <= 0) break;
        done += (size_t)n;
    }
    int ok = done == len && pd->file->flush(f) >= 0;
    ok = pd->file->close(f) == 0 && ok;
    if (!ok) {
        pd->file->unlink(tmp, 0);
        return 0;
    }
    if (pd->file->rename(tmp, name) != 0) {
        pd->file->unlink(name, 0);
        if (pd->file->rename(tmp, name) != 0) return 0;
    }
    return 1;
}

uint32_t plat_ms(void) { return pd->system->getCurrentTimeMilliseconds(); }

uint32_t plat_seed(void)
{
    unsigned ms = 0;
    unsigned s = pd->system->getSecondsSinceEpoch(&ms);
    return s ^ ms ^ (pd->system->getCurrentTimeMilliseconds() * 2654435761u);
}

void plat_log(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    pd->system->logToConsole("%s", buf);
}
