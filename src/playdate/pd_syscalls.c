#include <errno.h>
#include <string.h>
#include "pd_priv.h"

#ifdef TARGET_PLAYDATE

struct _reent;
void *_malloc_r(struct _reent *r, size_t nbytes);

// newlib's calloc reads a chunk header the OS allocator lacks, so build it from malloc
void *_calloc_r(struct _reent *r, size_t count, size_t size)
{
    size_t total;
    if (__builtin_mul_overflow(count, size, &total)) {
        errno = ENOMEM;
        return NULL;
    }
    void *p = _malloc_r(r, total);
    if (p) memset(p, 0, total);
    return p;
}

void *calloc(size_t count, size_t size) { return _calloc_r(NULL, count, size); }

int _isatty(int fd) { (void)fd; return 0; }
int _kill(int pid, int sig) { (void)pid; (void)sig; return -1; }
int _getpid(void) { return 1; }
int _fstat(int fd, void *st) { (void)fd; (void)st; return -1; }
int _close(int fd) { (void)fd; return -1; }
int _lseek(int fd, int off, int whence) { (void)fd; (void)off; (void)whence; return -1; }
int _read(int fd, char *buf, int len) { (void)fd; (void)buf; (void)len; return -1; }
int _write(int fd, const char *buf, int len) { (void)fd; (void)buf; return len; }

void _exit(int code)
{
    (void)code;
    pd->system->exitToLauncher();
    for (;;) {
    }
}

#endif
