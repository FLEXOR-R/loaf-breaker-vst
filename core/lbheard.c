/* LOAF BREAKER VST (28 Dec 2026): what is played, hit by hit, for the MIDI clip dragged out (lbcore.h says the calls). lb_perf_out has the hand's hits alone, by its own
 * choice; the sequencer's go straight from the render to the three voices. So the voices' own calls pass through here (lbcore.c's names, before the firmware is
 * read): handed on as they are, and, when somebody listens (never in the core that plays: a test and out), told with their sample. Included by lbcore.c. */
static struct {
    uint32_t w, r;
    uint64_t from;                       /* the frame it was asked at (lb_frames) */
    lb_hit_t e[128];
    const float *pm;                     /* the block's kicks' notes */
    float pos, rate;                     /* the break's voice where the last block left it, its samples a sample */
    int32_t slice, run;                  /* the slice begun, the one it has run on into */
    uint8_t on, rev;
} hd;
static void hd_put(uint32_t off, uint32_t what, int32_t n, int32_t semi, uint32_t rev)
{
    lb_hit_t *e = &hd.e[hd.w % 128u];
    if (hd.w - hd.r >= 128u)             /* (nobody reading: the oldest goes) */
        hd.r++;
    e->at = (uint32_t)(lb_frames - hd.from) + off;
    e->what = (uint8_t)what, e->n = (int8_t)n, e->semi = (int8_t)semi, e->rev = (uint8_t)rev;
    hd.w++;
}
static void hd_hand(uint32_t what)      /* (by hand: with the next block) */
{
    if (hd.on)
        hd_put(0u, what, 0, 0, 0);
}
void lb_tap_kick_pitches(const float *pm) { hd.pm = pm; kick_pitches(pm); }
void lb_tap_kick_render(float *out, uint32_t n, const uint16_t *at, uint32_t nat)
{
    uint32_t i;
    for (i = 0; hd.on && i < nat; i++) {
        const float f = hd.pm && hd.pm[i] != 0.0f ? brk_absf(hd.pm[i]) : 1.0f;   /* (below 0: by hand) */
        const float s = 12.0f * brk_log2f(f);
        hd_put(at[i], LB_HIT_KICK, 0, (int32_t)(s + (s < 0.0f ? -0.5f : 0.5f)), 0);
    }
    hd.pm = 0;
    kick_render(out, n, at, nat);
}
void lb_tap_perc_render(float *out, uint32_t n, const uint16_t *at, const uint8_t *who, uint32_t nat)
{
    uint32_t i;
    for (i = 0; hd.on && i < nat; i++) {
        if (who[i] >> PV_SNARE & 1u)
            hd_put(at[i], LB_HIT_SNARE, 0, 0, 0);
        if (who[i] & (1u << PV_HAT | 1u << PV_STAB))
            hd_put(at[i], who[i] >> PV_STAB & 1u ? LB_HIT_OPEN : LB_HIT_HAT, 0, 0, 0);
        if (who[i] >> PV_CLAP & 1u)
            hd_put(at[i], LB_HIT_CLAP, 0, 0, 0);
    }
    perc_render(out, n, at, who, nat);
}
/* the break: its steps and the slices begun on them are the engine's own lists; a repeat (a ROLL's, CHAOS's) and a slice that runs on into the next are read from
 * where the voice is: it jumped back to its slice's start, or it went past its end */
void lb_tap_brk_render(float *out, uint32_t n)
{
    brk_status_t st;
    uint16_t off[8];
    uint8_t ix[8];
    uint32_t i, k;
    const brk_break_t *b;
    float d;
    brk_render(out, n);
    if (!hd.on)
        return;
    brk_status(&st);
    b = brk_get_break();
    k = brk_step_events(off, ix, 8u);
    for (i = 0; i < k; i++)
        hd_put(off[i], LB_HIT_STEP, ix[i], 0, 0);
    k = brk_hit_events(off, ix, 8u);
    if (!b || st.slice < 0 || (uint32_t)st.slice >= b->nslices || !set.brk_level || kbrk_g <= 0.5f || gap_live) {   /* (nothing of it is heard: the FADER down, KBR, the GAP) */
        if (hd.slice >= 0)
            hd_put(0u, LB_HIT_REST, 0, 0, 0);
        hd.slice = -1;
        return;
    }
    d = st.pos - hd.pos;
    if (k) {
        for (i = 0; i < k; i++)
            hd_put(off[i], LB_HIT_SLICE, st.slice, 0, st.key_rev);
        hd.slice = hd.run = st.slice, hd.rev = st.key_rev;
        if (off[k - 1u] + 32u < n)
            hd.rate = brk_absf(st.pos - (float)(st.key_rev ? b->slice[st.slice + 1] : b->slice[st.slice])) / (float)(n - off[k - 1u]);
    } else if (hd.slice < 0 || st.slice != hd.slice || st.key_rev != hd.rev || (st.key_rev ? d > 0.0f : d < 0.0f)) {
        const float lo = (float)b->slice[st.slice], hi = (float)b->slice[st.slice + 1], in = st.key_rev ? hi - st.pos : st.pos - lo;
        const int round = hd.slice >= 0 && !st.key_rev && st.slice == hd.slice && (in < 0.0f || st.pos < 2.0f * hd.rate * (float)n) && hd.pos + 2.0f * hd.rate * (float)n > (float)b->len;
        if (round)                       /* (past the break's end: its first slice) */
            hd_put(0u, LB_HIT_RUN, hd.run = 0, 0, 0);
        else {
            const float o = hd.rate > 0.0f && in >= 0.0f ? (float)n - in / hd.rate : 0.0f;
            hd_put(o > 0.0f && o < (float)n ? (uint32_t)o : 0u, LB_HIT_SLICE, st.slice, 0, st.key_rev);
            hd.slice = hd.run = st.slice, hd.rev = st.key_rev;
        }
    } else {
        hd.rate = brk_absf(d) / (float)n;
        for (i = (uint32_t)hd.run; !st.key_rev && i + 1u < b->nslices && (float)b->slice[i + 1u] <= st.pos; i++) {
            const float o = hd.rate > 0.0f ? (float)n - (st.pos - (float)b->slice[i + 1u]) / hd.rate : 0.0f;
            hd_put(o > 0.0f ? (uint32_t)o : 0u, LB_HIT_RUN, (int32_t)i + 1, 0, 0);
            hd.run = (int32_t)i + 1;
        }
    }
    hd.pos = st.pos;
}
LB_API void lb_heard(int on)
{
    memset(&hd, 0, sizeof hd);
    hd.from = lb_frames;
    hd.slice = -1;
    hd.on = (uint8_t)(on != 0);
}
LB_API int lb_heard_out(lb_hit_t *o, int max)
{
    int n = 0;
    while (n < max && hd.r != hd.w)
        o[n++] = hd.e[hd.r++ % 128u];
    return n;
}
LB_API void lb_heard_play(int on)        /* (PLAY's own transport: on KICK KEYS' page the button plays a kick, with SYNC it waits for a tick) */
{
    set.clk_in = 0u;
    ext.run = ext.pend = 0u;
    if ((playing_now() != 0) != (on != 0))
        transport(on != 0, 0);
}
LB_API int lb_loop16(float *bpm)
{
    *bpm = brk_get_tempo();
    return (int)pat_full16();
}
