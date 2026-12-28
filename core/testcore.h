/* LOAF BREAKER VST: what the core's tests share (twintest.c, wintest.c, piecetest.c): a library loaded as many times as asked, each copy a core of its own, run as the
 * plugin runs it. Before it: #define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) .., every function the test calls; then core_t's fields are
 * their names and an underscore. Linux, Windows (MinGW), Mac. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#define SO_OPEN(p) ((void *)LoadLibraryA(p))
#define SO_SYM(h, n) ((void *)(uintptr_t)GetProcAddress((HMODULE)(h), n))
#define PID() ((int)GetCurrentProcessId())
#else
#include <dlfcn.h>
#include <unistd.h>
#define SO_OPEN(p) dlopen(p, RTLD_NOW | RTLD_LOCAL)
#define SO_SYM(h, n) dlsym(h, n)
#define PID() ((int)getpid())
#endif
#include "lbcore.h"
typedef struct {
#define F(n) __typeof__(&n) n##_;
    ALL(F)
#undef F
    uint32_t ms;
    uint64_t fr;
} core_t;
static int bad, checks;
static void ok(int good, const char *what, const char *after)
{
    checks++;
    if (!good && bad++ < 20)
        printf("FAIL %s (after %s)\n", what, after);
}
static int load(core_t *c, const char *so)
{
    static int n;
    static char z[1 << 16];
    char t[1024];
    void *h;
    size_t k;
    FILE *a = fopen(so, "rb"), *b;
    snprintf(t, sizeof t, "%s.%d.%d.%s", so, PID(), n++, strstr(so, ".dll") ? "dll" : strstr(so, ".dylib") ? "dylib" : "so");
    b = fopen(t, "wb");
    if (!a || !b)
        return 0;
    while ((k = fread(z, 1, sizeof z, a)) > 0)
        fwrite(z, 1, k, b);
    fclose(a);
    fclose(b);
    memset(c, 0, sizeof *c);
    h = SO_OPEN(t);
#ifndef _WIN32
    if (!h)
        puts(dlerror());
#endif
    remove(t);
    if (!h)
        return 0;
#define G(n) if (!(c->n##_ = (__typeof__(&n))SO_SYM(h, #n))) { printf("no %s\n", #n); return 0; }
    ALL(G)
#undef G
    return 1;
}
static float lr[2 * 8192], st[3 * 8192];
static void run(core_t *c, int frames)    /* (as the plugin: a millisecond at its frame, the audio between) */
{
    while (frames > 0) {
        uint64_t nx = (uint64_t)(c->ms + 1u) * 441u / 10u;
        int m;
        if (c->fr >= nx) {
            c->lb_ms_(c->ms % 15u == 0u);
            c->ms++;
            continue;
        }
        m = (int)(nx - c->fr);
        m = m > frames ? frames : m;
        c->lb_audio_ex_(lr, st, (uint32_t)m);
        c->fr += (uint64_t)m;
        frames -= m;
    }
}
static uint32_t rs = 1;
static int R(int n)
{
    rs ^= rs << 13, rs ^= rs >> 17, rs ^= rs << 5;
    return (int)(rs % (uint32_t)n);
}
