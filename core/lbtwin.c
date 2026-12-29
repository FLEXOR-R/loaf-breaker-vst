/* LOAF BREAKER VST (28 Dec 2026): one core's whole state handed to another, a second copy of the same library that is never
 * heard. The core that plays gives a copy of its variables (a few hundred KB, tens of microseconds, no lock, nothing
 * allocated); the silent one takes it and is then, variable for variable, the same machine: every list, picture, kick to
 * listen to and saved project is worked out there, by the same functions as before, while the first one only plays.
 *
 * What is copied: everything between lb_lo.c's and lb_hi.c's variables (the first and last object files linked: the C
 * library's own stay out; on a Mac this library's own sections), but the holes: the break's sound, the flash image, the DELAY's line, the screen's pixels, the
 * scratch of the FM-1's exchange (and of lbitem.c's comparison). The first two are handed over on their own when they change (LB_TWIN_SOUND, LB_TWIN_IMAGE).
 * The addresses a variable holds (the break playing, a page's list ..) are the first library's: moved to the second's as they are
 * put (both are the same file, loaded at two places). Included by lbcore.c after lbsnap.c. */
#ifdef __APPLE__                         /* (the linker's own bounds: the initialised, the static zeroed, the shared zeroed) */
extern char tw_a0[] __asm("section$start$__DATA$__data"), tw_z0[] __asm("section$end$__DATA$__data");
extern char tw_a1[] __asm("section$start$__DATA$__bss"), tw_z1[] __asm("section$end$__DATA$__bss");
extern char tw_a2[] __asm("section$start$__DATA$__common"), tw_z2[] __asm("section$end$__DATA$__common");
static char *const TW_RANGE[][2] = {{tw_a0, tw_z0}, {tw_a1, tw_z1}, {tw_a2, tw_z2}};
#else
extern char lb_lo_data[], lb_hi_data[], lb_lo_bss[], lb_hi_bss[];
static char *const TW_RANGE[][2] = {{lb_lo_data, lb_hi_data}, {lb_lo_bss, lb_hi_bss}};
#endif
#define TW_RANGES ((int)(sizeof TW_RANGE / sizeof TW_RANGE[0]))
#define TW_MAGIC 0x314C434Cu             /* "LCL1" */
#define TW_MAX 24
typedef struct { uint8_t *at; size_t n; } tw_part_t;
typedef struct { uint32_t magic, n; uint64_t lo, span; } tw_head_t;
static tw_part_t tw_part[TW_MAX];
static int tw_n = -1;
static size_t tw_total;
static uintptr_t tw_lo, tw_span;         /* (this library as loaded: every address it can hold of its own) */

static int tw_in(const void *p, size_t n)   /* (p's n bytes: in what is copied) */
{
    const char *c = (const char *)p;
    int i;
    for (i = 0; i < TW_RANGES; i++)
        if (c >= TW_RANGE[i][0] && c + n <= TW_RANGE[i][1])
            return 1;
    return 0;
}
static void tw_add(char *a, char *z, const tw_part_t *hole, int nh)   /* a..z but its holes, each part on 8 bytes */
{
    char *at = a;
    while (at < z) {
        const tw_part_t *h = 0;
        char *e;
        int i;
        for (i = 0; i < nh; i++)
            if ((char *)hole[i].at >= at && (char *)hole[i].at < z && (!h || hole[i].at < h->at))
                h = &hole[i];
        e = h ? (char *)h->at : z;
        if (e > at && tw_n < TW_MAX) {
            tw_part[tw_n].at = (uint8_t *)at;
            tw_part[tw_n].n = (size_t)(e - at);
            tw_total += tw_part[tw_n++].n;
        }
        if (!h)
            break;
        at = e + h->n;
    }
}
static int tw_ready(void)                /* 0: this library wasn't linked as it must be: nothing is handed over (the caller does all in place) */
{
    tw_part_t hole[12];
    int nh = 0, i;
    if (tw_n >= 0)
        return tw_n > 0;
    if (!brk_get_break())                /* (before lb_init: not known yet) */
        return 0;
    tw_n = 0;
    tw_total = 0;
    if (!snap_total)
        free(snap_new());
    tw_lo = snap_lo, tw_span = snap_hi - snap_lo;
#define TW_HOLE(v) do { uintptr_t a_ = ((uintptr_t)(void *)(v) + 7u) & ~(uintptr_t)7u, z_ = ((uintptr_t)(void *)(v) + sizeof(v)) & ~(uintptr_t)7u; \
        hole[nh].at = (uint8_t *)a_; hole[nh++].n = z_ - a_; } while (0)
    TW_HOLE(pcm_a);
    TW_HOLE(rf_image);
#ifndef LB_TWIN_ALL                       /* (a test: the DELAY's line too, the silent core then sounds the same to the last sample) */
    TW_HOLE(dub_line);
#endif
    TW_HOLE(rf_panel.lcd);
    TW_HOLE(cv_px);
    TW_HOLE(sy_buf);
    TW_HOLE(sy_vbuf);
    TW_HOLE(it_pair);
    TW_HOLE(pz_);
    TW_HOLE(rf_ring);
#undef TW_HOLE
    if (!tw_lo || !tw_span)
        return 0;
    for (i = 0; i < nh; i++)
        if (!tw_in(hole[i].at, hole[i].n))
            return 0;
    /* (what must be handed over is there: the settings, the screen's state, the engine's in its own files) */
    if (!tw_in(&set, sizeof set) || !tw_in(&kls, sizeof kls) || !tw_in(&kx2, sizeof kx2) || !tw_in(&pats, sizeof pats) ||
        !tw_in(&steps, sizeof steps) || !tw_in(&kmo, sizeof kmo) || !tw_in(&dx, sizeof dx) || !tw_in(&kfxm, sizeof kfxm) ||
        !tw_in(&ui, sizeof ui) || !tw_in(store, sizeof store) || !tw_in(store_len, sizeof store_len) || !tw_in(brk_get_break(), 8u) ||
        !tw_in(&brk_roles_half, 1u))
        return 0;
    for (i = 0; i < TW_RANGES; i++)
        if (TW_RANGE[i][1] > TW_RANGE[i][0])
            tw_add(TW_RANGE[i][0], TW_RANGE[i][1], hole, nh);
    return tw_n > 0;
}
static int tw_plain(const void *w);      /* (29 Dec 2026: is this word in what the player saves, never an address? lbstate.c) */
/* the bytes a copy takes: LB_TWIN_STATE all but the holes; LB_TWIN_SOUND the break playing; LB_TWIN_IMAGE the flash image; 0 = can't */
uint32_t lb_twin_size(int what)
{
    if (!tw_ready())
        return 0;
    return (uint32_t)(sizeof(tw_head_t) + (what == LB_TWIN_SOUND ? 8u + sizeof pcm_a : what == LB_TWIN_IMAGE ? sizeof rf_image : tw_total));
}
uint32_t lb_twin_serial(int what)          /* moves when the sound or the image has to be handed over again */
{
    if (what == LB_TWIN_SOUND) {           /* (another break, the same one written again, or some more of it: a change writes its second bar as it plays) */
        static uint32_t n, was[6];
        const brk_break_t *k = brk_get_break();
        uint32_t now[6] = {lb_wave(0, 0, 0, 0), k ? (uint32_t)(k->pcm - pcm_a) : 0u, k ? k->len : 0u, k ? (uint32_t)k->wr : 0u,
                           (uint32_t)gl.stage << 8 | gl.in, brk_get_break() == &brk_cur[1]};
        if (memcmp(now, was, sizeof now)) {
            memcpy(was, now, sizeof was);
            n++;
        }
        return n;
    }
    return what == LB_TWIN_IMAGE ? data_writes : 0u;
}
void lb_twin_take(int what, uint8_t *b)    /* (between two calls of the core, as any other: a plain copy) */
{
    tw_head_t h = {TW_MAGIC + (uint32_t)what, 0u, 0u, 0u};
    uint8_t *d = b + sizeof h;
    int i;
    if (!tw_ready())
        return;
    h.lo = tw_lo, h.span = tw_span;
    if (what == LB_TWIN_SOUND) {
        const brk_break_t *k = brk_get_break();
        const int16_t *p = k ? k->pcm : 0;
        uint32_t n = k ? k->len : 0u;
        if (p < pcm_a || p + n > pcm_a + CH_PCM_MAX)
            n = 0u;
        h.n = n;
        if (n) {
            uint32_t at = (uint32_t)(p - pcm_a);
            memcpy(d, &at, 4u);
            memcpy(d + 8, p, 2u * (size_t)n);
        }
    } else if (what == LB_TWIN_IMAGE) {
        h.n = sizeof rf_image;
        memcpy(d, rf_image, sizeof rf_image);
    } else {
        h.n = (uint32_t)tw_total;
        SNAP_BAR();
        for (i = 0; i < tw_n; i++) {
            memcpy(d, tw_part[i].at, tw_part[i].n);
            d += tw_part[i].n;
        }
    }
    memcpy(b, &h, sizeof h);
}
int lb_twin_put(int what, const uint8_t *b)   /* in the silent core: 1 it is the other one now, 0 not the same library */
{
    tw_head_t h;
    const uint8_t *s = b + sizeof h;
    int i;
    if (!tw_ready())
        return 0;
    memcpy(&h, b, sizeof h);
    if (h.magic != TW_MAGIC + (uint32_t)what || h.span != tw_span)
        return 0;
    if (what == LB_TWIN_SOUND) {
        uint32_t at = 0;
        memcpy(&at, s, 4u);
        if (h.n && at <= CH_PCM_MAX && h.n <= CH_PCM_MAX - at)
            memcpy(pcm_a + at, s + 8, 2u * (size_t)h.n);
        return 1;
    }
    if (what == LB_TWIN_IMAGE) {
        memcpy(rf_image, s, sizeof rf_image);
        tw_stale = 1u;
        return 1;
    }
    if (h.n != (uint32_t)tw_total)
        return 0;
    {
        uint8_t *const sb = lb_snapbuf;  /* (what stays this core's own: its copy's buffer, its places in memory, the breaks' bank) */
        const uint8_t *const bk = lb_bank_ptr;
        const uint32_t bl = lb_bank_len;
        __typeof__(snap_seg) seg;
        tw_part_t mine[TW_MAX];
        const int ns = snap_nseg, n = tw_n;
        const size_t st = snap_total, ct = tw_total;
        const uintptr_t lo = tw_lo, hi = snap_hi, span = tw_span, from = (uintptr_t)h.lo;
        memcpy(seg, snap_seg, sizeof seg);
        memcpy(mine, tw_part, sizeof mine);
        SNAP_BAR();
        for (i = 0; i < n; i++) {
            uintptr_t *w = (uintptr_t *)(void *)mine[i].at;
            size_t k, nw = mine[i].n / sizeof *w;
            memcpy(mine[i].at, s, mine[i].n);
            s += mine[i].n;
            for (k = 0; k < nw; k++)     /* (an address of the other library: this one's) */
                if (w[k] - from < span && !tw_plain(w + k))
                    w[k] = w[k] - from + lo;
        }
        SNAP_BAR();
        memcpy(tw_part, mine, sizeof mine);
        memcpy(snap_seg, seg, sizeof seg);
        tw_n = n, tw_total = ct, tw_lo = lo, tw_span = span;
        snap_nseg = ns, snap_total = st, snap_lo = lo, snap_hi = hi;
        lb_snapbuf = sb, lb_bank_ptr = bk, lb_bank_len = bl;
        tw_stale = 1u;
    }
    return 1;
}
/* the scratch lb_scan and the like keep a copy in: the same one from one copy handed over to the next (core/twintest.c) */
const void *lb_twin_scratch(void) { return lb_snapbuf; }
