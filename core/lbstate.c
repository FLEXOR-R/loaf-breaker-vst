/* LOAF BREAKER VST (28 Dec 2026): everything a SAVE keeps, as one block of memory, taken and put back while the music goes on:
 * UNDO / REDO for every setting, A | B, a preset or a kick loaded without a stop. (Included by lbcore.c after lbtwin.c.)
 *
 * lb_state_get and the merges run in the SILENT core (lbtwin.c), just handed the other's state: they put everything in its
 * place as SAVE does (the kick in hand into its memory, the keys into their break, the group of patterns into the store) and move
 * about in it. In the core that plays, lb_state_put is a plain copy, then the firmware's own words to the engine, as RESET, EVERYTHING
 * says them (settings_apply, pat_apply ..): the transport, the held keys, the tails, the place in the loop go on; another break
 * comes in at the loop's end, as one picked by hand.
 *
 * Two forms of the same state. RAW: as it is, to the last bit. PLAIN: KICK 1 in hand, the first break, pattern 1: what two
 * states are compared by, and a step undone in, when the kick, the break or the group in hand isn't the one it was made on (a kick left
 * and come back to is rounded as the FM-1 rounds it, 1 / 65535 on its FX). */
#define ST_MAGIC 0x31535455u             /* "UTS1" */
typedef struct { void *at; uint32_t n; } st_part_t;
static const st_part_t ST_PART[] = {
    {&set, sizeof set}, {&kls, sizeof kls}, {&kx2, sizeof kx2}, {&pats, sizeof pats}, {&steps, sizeof steps}, {&kmo, sizeof kmo},
    {&dx, sizeof dx}, {&kfxm, sizeof kfxm}, {&pl_scr, sizeof pl_scr}, {&plx_scr, sizeof plx_scr}, {&pl_scr_at, sizeof pl_scr_at},
    {&pl_bare, sizeof pl_bare}, {mk_s, sizeof mk_s}, {&k2_was, sizeof k2_was}, {&wk_brk, sizeof wk_brk}, {dx_kept, sizeof dx_kept},
    {&grp_sum, sizeof grp_sum}, {&un_at, sizeof un_at}, {store_len, sizeof store_len}, {store, sizeof store},
    {&brk_roles_half, sizeof brk_roles_half}
};
#define ST_PARTS ((int)(sizeof ST_PART / sizeof ST_PART[0]))
typedef struct {
    uint32_t magic, n;
    int32_t kick, brk, pat;              /* where it stands: KICK 0..19, the break, P 0..63 */
    int32_t kick0, brk0, pat0;           /* where the playing core stood when it was made (lb_state_put 1: it still must) */
    int32_t bsq;                         /* the BRK SEQ pattern in hand, a code of its wheel or THE BREAK: the pattern's own, else the one playing; -1 a BRK CHAIN's */
    uint32_t plain, sync, pad;           /* PLAIN; the tempo follows the host's */
} st_head_t;
static uint32_t st_pad(uint32_t n) { return (n + 7u) & ~7u; }
uint32_t lb_state_size(void)
{
    uint32_t n = (uint32_t)sizeof(st_head_t);
    int i;
    for (i = 0; i < ST_PARTS; i++)
        n += st_pad(ST_PART[i].n);
    return n;
}
static uint32_t st_off(const void *v)      /* (a variable's place in the block; 0 none) */
{
    uint32_t o = (uint32_t)sizeof(st_head_t);
    int i;
    for (i = 0; i < ST_PARTS; i++) {
        const uint8_t *a = (const uint8_t *)ST_PART[i].at;
        if ((const uint8_t *)v >= a && (const uint8_t *)v < a + ST_PART[i].n)
            return o + (uint32_t)((const uint8_t *)v - a);
        o += st_pad(ST_PART[i].n);
    }
    return 0u;
}
static int st_follows(void) { return set.clk_in && lb_hbpm > 0.0f; }
static uint8_t st_chain;                 /* (st_settle: a BRK CHAIN played or was asked, on a pattern with no BRK SEQ of its own) */
static void st_copy(uint8_t *b, uint32_t plain)
{
    st_head_t h;
    uint8_t *d = b + sizeof h;
    int i;
    memset(&h, 0, sizeof h);
    h.magic = ST_MAGIC, h.n = lb_state_size(), h.plain = plain, h.sync = (uint32_t)st_follows();
    h.kick = h.kick0 = (int32_t)ks_now(), h.brk = h.brk0 = (int32_t)set.brk, h.pat = h.pat0 = (int32_t)pat_cur(), h.bsq = st_chain ? -1 : (int32_t)pl_in();
    memcpy(b, &h, sizeof h);
    for (i = 0; i < ST_PARTS; i++) {
        memcpy(d, ST_PART[i].at, ST_PART[i].n);
        memset(d + ST_PART[i].n, 0, st_pad(ST_PART[i].n) - ST_PART[i].n);
        d += st_pad(ST_PART[i].n);
    }
}
static void st_vars(const uint8_t *b)
{
    const uint8_t *s = b + sizeof(st_head_t);
    int i;
    for (i = 0; i < ST_PARTS; i++) {
        memcpy(ST_PART[i].at, s, ST_PART[i].n);
        s += st_pad(ST_PART[i].n);
    }
    park.on = grp_new = grp_unsaved = dx_old = 0u;   /* (every group is in the store: lb_state_get's SAVE) */
    drop_kick_back = 0u;                 /* (a build's own kick, a break asked ahead for a pattern to come: the player's in hand, st_settle) */
    sc_b0 = 0u;
    store_writes++;
}
static void st_settle(void)              /* (the silent core: everything to its place, as SAVE; nothing of what only lasts) */
{
    if ((apply_due || apply_kick) && set2.kps[ks_now()].old[3])   /* (its kick changed, not yet with the engine: to be heard again, ag_sent's mark) */
        set2.kps[ks_now()].old[3] |= 128u, set2.kps[ks_now()].old[5] = 0u;
    sy_boxes_there();
    lu_all_stop();
    if (drop_kick_back)
        kick_mem_go(drop_kick_back - 1u);
    drop_kick_back = 0u;
    if (sc_b0) {
        set.brk = (uint8_t)(sc_b0 - 1u);
        (void)wk_take();
        sc_b0 = 0u;
    }
    if (chs_held())
        kx2.ch_sw = CH_SW | 1u;
    pl_bare &= 1u;                       /* (BRK SEQ heard over THE BREAK by the BSQ key: a hand's, as a key held) */
    {
        const uint32_t o = pl_free ? PL_SAME : pl_own_get(pat_cur());
        uint32_t c = PL_SAME;
        st_chain = 0u;
        if (bch_run >= 0 || bch_pend >= 0) {   /* (a BRK CHAIN's place now is nobody's setting: the pattern's own, else the chain's first) */
            const uint8_t *r = kfxm.bchn[bch_pend >= 0 ? bch_pend : bch_run];
            int f = 0;
            while (f < 7 && !r[f])
                f++;
            c = o != PL_SAME ? o : r[f] ? r[f] - 1u : PL_SAME;
            st_chain = o == PL_SAME;
        } else if (pl_next != PL_SAME) {   /* (one picked, in at the bar's end: the pick is what counts) */
            pl_set(pl_next);
            pl_assign();
        } else
            c = o;                       /* (the pattern has just moved, its own not in yet: pbp_poll; a build's pick, a key held: not a setting) */
        if (c != PL_SAME && c != pl_in())
            pl_set(c);
    }
    if (set2.pl_cur < PL_PATS || set2.pl_cur >= PL_WHEEL) {   /* (no ready one in hand: none kept unpacked) */
        pl_scr_at = 0xFFu;
        memset(&pl_scr, 0, sizeof pl_scr);
        memset(&plx_scr, 0, sizeof plx_scr);
    } else
        (void)pl_empty(poly_now, polyx_now);
    pl_next = PL_SAME;
    bch_run = bch_pend = -1;
    (void)store_all();
    apply_due = apply_kick = apply_fx = 0u;
}
static void st_nav(int kick, int brk, int pat)   /* (the silent core, settled: another kick, break, pattern in hand; -1 as it is) */
{
    if (pat >= 0) {
        uint32_t g = (uint32_t)pat / NPAT % NGRP;
        if (g != set.pgrp)
            grp_load(g);
        set.pattern = (uint8_t)((uint32_t)pat % NPAT);
    }
    if (kick >= 0 && (uint32_t)kick % KICK_MEMS != ks_now())
        kick_mem_go((uint32_t)kick);
    if (brk >= 0 && brk != (int)set.brk) {
        set.brk = (uint8_t)brk;
        (void)wk_take();
    }
}
/* a group of patterns saved because it was gone by (a chain, the wheel), empty: as one never saved. (The silent core, group 0 in hand) */
static void st_blank_groups(void)
{
    static uint8_t p[sizeof pats.p], kn[KH_SIZE], b[sizeof steps.b], ok;
    uint32_t g, i;
    if (!ok) {                           /* (what grp_load makes of one that isn't there) */
        static uint8_t p0[sizeof pats.p], kn0[KH_SIZE], b0[sizeof steps.b];
        memcpy(p0, pats.p, sizeof p0), memcpy(kn0, pats.kn, sizeof kn0), memcpy(b0, steps.b, sizeof b0);
        grp_blank();
        memcpy(p, pats.p, sizeof p), memcpy(kn, pats.kn, sizeof kn), memcpy(b, steps.b, sizeof b);
        memcpy(pats.p, p0, sizeof p0), memcpy(pats.kn, kn0, sizeof kn0), memcpy(steps.b, b0, sizeof b0);
        ok = 1u;
    }
    for (g = 1; g < NGRP; g++) {
        const uint32_t o[3] = {OBJ_PG0 + g, OBJ_KG0 + g, OBJ_SG0 + g};
        if (!grp_has(g) || memcmp(store[o[0]], p, sizeof p) || memcmp(store[o[1]], kn, sizeof kn) || memcmp(store[o[2]], b, sizeof b))
            continue;
        for (i = 0; i < 3u; i++) {
            memset(store[o[i]], 0, sizeof store[0]);
            store_len[o[i]] = -1;
        }
    }
}
/* the state the silent core has just been given: raw (0: not asked) and plain. The silent core stands on raw after it */
void lb_state_get(uint8_t *raw, uint8_t *plain)
{
    st_settle();
    if (raw)
        st_copy(raw, 0u);
    if (!plain)
        return;
    {
        const int32_t k = (int32_t)ks_now(), b = (int32_t)set.brk, p = (int32_t)pat_cur(), q = st_chain ? -1 : (int32_t)pl_in();
        st_head_t h;
        st_nav(0, 0, 0);
        if (rt_on(L_DROP))               /* (31 Dec 2026: one of eight by chance: which one came is nobody's choice) */
            drop_go(0u);
        (void)store_all();
        st_blank_groups();
        st_copy(plain, 1u);
        memcpy(&h, plain, sizeof h);
        h.kick = h.kick0 = k, h.brk = h.brk0 = b, h.pat = h.pat0 = p, h.bsq = q;
        memcpy(plain, &h, sizeof h);
    }
    if (raw)
        st_vars(raw);
}
void lb_state_at(const uint8_t *b, int32_t *kick, int32_t *brk, int32_t *pat)
{
    st_head_t h;
    memcpy(&h, b, sizeof h);
    *kick = h.kick, *brk = h.brk, *pat = h.pat;
}
/* what differs between two PLAIN states, a bit a kind (LB_ST_*); what moves by itself (how loud AUTO GAIN hears a kick, the latched
 * keys SAVE notes, the host's tempo, the mark, a kick memory's own volume: one for all) isn't a difference */
typedef struct { void *at; uint32_t n, kind; } st_kind_t;
#define K_(v, k) {(void *)&(v), sizeof(v), LB_ST_##k}
static const st_kind_t ST_KIND[] = {     /* (the settings' fields by kind; the rest of each object: its own, below) */
    K_(set.tempo_x10, TEMPO), K_(set.pitch, BREAK), K_(set.swing, BREAK), K_(set.gen, BREAK), K_(set.fx, FX), K_(set.brk, 0),
    K_(set.pitch_keep, BREAK), K_(set.grain_ms, BREAK), K_(set.gate, BREAK), K_(set.brk_level, MIX), K_(set.drums_chain, MIX),
    K_(set.pattern, 0), K_(set.bta_on, 0), K_(set.click_gone, MIX), K_(set.pads, KEYS), K_(set.keys, BREAK), K_(set.slx, BREAK), K_(set.kick, KICK),
    K_(set.perc, DRUMS), K_(set.ovl_amt, KEYS), K_(set.ovl_rate, KEYS), K_(set.ovl_sweep, KEYS), K_(set.ovl_latch, KEYS), K_(set.mbc, FX),
    K_(set.fxx, FX), K_(set.kick_dj, MIX), K_(set.half_mt_off, KEYS), K_(set.ovl_pad, KEYS), K_(set.vinyl, KEYS), K_(set.kslot, 0),
    K_(set.duck, MIX), K_(set.kmem, KICK), K_(set.pmore, DRUMS), K_(set.pslot, DRUMS), K_(set.drop_brk, DROP), K_(set.pmem, DRUMS), K_(set.comp, MIX),
    K_(set.keq, KICK), K_(set.bkeys, KEYS), K_(set.smem, DRUMS), K_(set.drop_bars, DROP), K_(set.drop_after, DROP), K_(set.drop_crash, DROP),
    K_(set.kfx, KICK), K_(set.kfxx, KICK), K_(set.kmbc, KICK), K_(set.duck_att, MIX), K_(set.duck_rel, MIX), K_(set.duck_what, MIX),
    K_(set.comp_ratio, MIX), K_(set.comp_att, MIX), K_(set.comp_rel, MIX), K_(set.max_out, MIX), K_(set.selk_asg, KEYS), K_(set.selk_asg2, KEYS),
    K_(set.drop_style, DROP), K_(set.drop_sweep, DROP), K_(set.drop_riser, DROP), K_(set.drop_gap, DROP), K_(set.ksyn, KICK), K_(set.ksmem, KICK),
    K_(set.kbass, KICK), K_(set.drop_accel, DROP), K_(set.csub, KICK), K_(set.kmorph, KICK), K_(set.kmorph_to, KICK), K_(set.drop_kick, DROP),
    K_(set.selk_hi, KICK), K_(set.pgrp, 0), K_(set.fill_cfg, KEYS), K_(set.mel_vol, 0), K_(set.novice, 0), K_(set.tut, 0),
    K_(set2.skx, KEYS), K_(set2.skxm, KEYS), K_(set2.hk4, KEYS), K_(set2.ch, BRKSEQ), K_(set2.bft, MIX), K_(set2.freso, MIX), K_(set2.ohd, DRUMS),
    K_(set2.ohl, DRUMS), K_(set2.slab, DRUMS), K_(set2.sl_style, DRUMS), K_(set2.hlab, DRUMS), K_(set2.clab, DRUMS), K_(set2.hl_style, DRUMS),
    K_(set2.cl_style, DRUMS), K_(set2.bc, BRKSEQ), K_(set2.ptest, MIX), K_(set2.pl, BRKSEQ), K_(set2.pl_cur, 0), K_(set2.pl_off, BRKSEQ),
    K_(set2.plx, BRKSEQ), K_(set2.plpk, BRKSEQ), K_(set2.sw, 0), K_(set2.oct, KEYS), K_(set2.kwr, KICK), K_(set2.kps, KICK), K_(set2.ltok, 0),
    K_(set2.lgrp, 0), K_(set2.kil_link, KEYS), K_(set2.pbp, BRKSEQ), K_(set2.un_tag, 0), K_(set2.un_base, 0), K_(set2.un_n, 0), K_(set2.uname, 0),
    K_(set2.nte, KEYS), K_(set2.chn, PATTERN), K_(set2.news, 0), K_(set2.agm, KICK), K_(set2.space, FX), K_(set2.chp, 0),
    K_(klab, KICK), K_(kx2.m, KICK), K_(kx2.selk, KEYS), K_(kx2.rsv, KEYS), K_(kx2.sp, BREAK), K_(kx2.chaos, BRKSEQ), K_(kx2.ch_sw, BRKSEQ),
    K_(kx2.wk, BREAK), K_(kx2.wks, BREAK), K_(kx2.px, KICK), K_(kx2.kkb_sel, KEYS), K_(kx2.kkb, KEYS),
    K_(pats.p, 0), K_(pats.kn, 0), K_(pats.hits, 0), K_(pats.trk, PATTERN), K_(pats.mem, FX), K_(pats.kfm, KICK), K_(pats.kfm_ok, KICK),
    K_(steps.b, 0), K_(steps.tb, PATTERN), K_(steps.tk, PATTERN), K_(steps.kx, KICK), K_(steps.kxh, KICK), K_(steps.kpre, KEYS), K_(steps.dm, DROP),
    K_(steps.dsel, DROP), K_(kmo, KICK), K_(dx.b, PATTERN), K_(dx.airl, 0),
    K_(dx.rt[0].last, 0), K_(dx.rt[1].last, 0), K_(dx.rt[2].last, 0), K_(dx.rt[3].last, 0), K_(dx.rt[4].last, 0),   /* (what came last, what VARY drew) */
    K_(dx.rt[5].last, 0), K_(dx.rt[6].last, 0), K_(dx.rt[7].last, 0), K_(dx.rt[8].last, 0),
    K_(dx.rt[0].dv, 0), K_(dx.rt[1].dv, 0), K_(dx.rt[2].dv, 0), K_(dx.rt[3].dv, 0), K_(dx.rt[4].dv, 0),
    K_(dx.rt[5].dv, 0), K_(dx.rt[6].dv, 0), K_(dx.rt[7].dv, 0), K_(dx.rt[8].dv, 0),
    K_(dx.dp, DROP), K_(dx.rt, DROP), K_(kfxm.rtb, DROP), K_(kfxm.rtd, DROP),
    K_(dx, KICK),
    K_(kfxm.k, KICK), K_(kfxm.bchn, BRKSEQ), K_(kfxm.spg, BREAK), K_(kfxm.spd, BREAK), K_(kfxm.spl, BREAK), K_(kfxm.spc, BREAK),
    K_(kfxm.kwv, KICK), K_(kfxm.kme, KICK), K_(kfxm.sck, PATTERN), K_(kfxm.scb, PATTERN), K_(kfxm.cth, PATTERN), K_(kfxm, KEYS),
    K_(set, SETUP), K_(kls, SETUP), K_(kx2, SETUP), K_(pats, SETUP), K_(steps, SETUP),
    K_(pl_scr, 0), K_(plx_scr, 0),       /* (the BRK SEQ pattern in hand: st_head_t's) */
};
#undef K_
static uint8_t st_map_ok;
static uint8_t st_map[sizeof set + sizeof kls + sizeof kx2 + sizeof pats + sizeof steps + sizeof kmo + sizeof dx + sizeof kfxm + sizeof pl_scr +
                      sizeof plx_scr + 256u];   /* (a byte's kind, 0 not looked at: the parts from `set` to `kfxm`, then the rest) */
/* (29 Dec 2026, for lbtwin.c) is this word in what the player saves: bytes that are never an address, whatever they look like. On a Mac a library is loaded near
 * 0x100000000, so four settings and a 1 behind them can be one of its addresses to the bit: the knobs' functions of KICK 17 to 20 (15 each) and
 * the KICK LAB after them read as 0x10F0F0F0F, and two of the four were "moved" to the second library, then saved from it. The rest of what is
 * copied is either an address or this instant's (a voice's place, a picture), never saved */
static int tw_plain(const void *w)
{
    static const struct { const void *at; size_t n; } P[] = {
#define TW_P(v) {&(v), sizeof(v)}
        TW_P(set), TW_P(kls), TW_P(kx2), TW_P(pats), TW_P(steps), TW_P(kmo), TW_P(dx), TW_P(kfxm), TW_P(store), TW_P(store_len),
        TW_P(lb_bu_buf), TW_P(mk_s), TW_P(dx_kept), TW_P(st_map), TW_P(sy_was), TW_P(ui), TW_P(pl_scr), TW_P(plx_scr),
#undef TW_P
    };
    const char *c = (const char *)w;
    unsigned i;
    for (i = 0; i < sizeof P / sizeof P[0]; i++)
        if (c + sizeof(uintptr_t) > (const char *)P[i].at && c < (const char *)P[i].at + P[i].n)
            return 1;
    return 0;
}
static uint32_t st_kind(uint32_t off)
{
    return off < sizeof st_map ? st_map[off] : 0u;
}
static void st_mapped(void)
{
    uint32_t i, j, k, o;
    if (st_map_ok)
        return;
    st_map_ok = 1u;
    memset(st_map, 0xFF, sizeof st_map);
    for (i = 0; i < sizeof ST_KIND / sizeof ST_KIND[0]; i++) {   /* (the first that names a byte) */
        o = st_off(ST_KIND[i].at);
        for (j = 0; j < ST_KIND[i].n && o + j < sizeof st_map; j++)
            if (st_map[o + j] == 0xFFu)
                st_map[o + j] = (uint8_t)ST_KIND[i].kind;
    }
    for (i = 0; i < sizeof st_map; i++)
        if (st_map[i] == 0xFFu)
            st_map[i] = 0u;
    for (k = 0; k < KICK_MEMS; k++) {
        o = st_off(&set2.kps[k].old[3]);
        st_map[o] = st_map[o + 2u] = 0u;
        o = st_off(&kmem_at(k)->volume);
        for (j = 0; j < 4u; j++)
            st_map[o + j] = 0u;
    }
}
uint32_t lb_state_diff(const uint8_t *a, const uint8_t *b)
{
    uint32_t r = 0u, i, g;
    st_head_t x, y;
    memcpy(&x, a, sizeof x);
    memcpy(&y, b, sizeof y);
    if (x.magic != ST_MAGIC || y.magic != ST_MAGIC || !x.plain || !y.plain)
        return 0u;
    st_mapped();
    for (i = (uint32_t)sizeof x; i < sizeof st_map; i++)
        if (a[i] != b[i] && st_map[i])
            r |= 1u << st_map[i];
    i = st_off(&brk_roles_half);
    if (a[i] != b[i])
        r |= 1u << LB_ST_BREAK;
    if (x.sync || y.sync)
        r &= ~(1u << LB_ST_TEMPO);
    for (g = 0; g < NGRP; g++) {         /* (the sixty-four patterns: the store's) */
        const uint32_t o[3] = {OBJ_PG0 + g, OBJ_KG0 + g, OBJ_SG0 + g};
        for (i = 0; i < 3u; i++) {
            uint32_t s = st_off(store[o[i]]), l = st_off(&store_len[o[i]]);
            if (memcmp(a + l, b + l, sizeof store_len[0]) || memcmp(a + s, b + s, sizeof store[0]))
                r |= 1u << LB_ST_PATTERN;
        }
    }
    if (x.pat == y.pat)                  /* (another kick or break in hand, the pattern the same: picked; with another pattern, the song's own) */
        r |= (x.kick != y.kick ? 1u << LB_ST_KICKSEL : 0u) | (x.brk != y.brk ? 1u << LB_ST_BRKSEL : 0u) | (x.bsq != y.bsq && x.bsq >= 0 && y.bsq >= 0 ? 1u << LB_ST_BRKSEQ : 0u);
    return r;
}
/* a step undone in the state there is now: every word that differs from `from` to `to` becomes to's, the rest stays (what the song, a DAW's
 * automation or a MIDI knob has moved since). Raw if all three stand on the same kick, break and group, else plain; the silent core is then
 * on the result (out: raw, to be put in the playing core), its place kept but where the step itself moved it */
static void st_merge(uint8_t *out, const uint8_t *now, const uint8_t *from, const uint8_t *to)
{
    uint32_t n = lb_state_size() / 4u, i;
    const uint32_t *w = (const uint32_t *)(const void *)now, *f = (const uint32_t *)(const void *)from, *t = (const uint32_t *)(const void *)to;
    uint32_t *o = (uint32_t *)(void *)out;
    for (i = 0; i < n; i++)
        o[i] = i * 4u >= sizeof(st_head_t) && f[i] != t[i] ? t[i] : w[i];
}
static void st_out(uint8_t *out, const st_head_t *n)   /* (what the silent core is on, for the one that plays, which stands where n says) */
{
    st_head_t h;
    (void)store_all();
    grp_sum = grp_hash();
    st_copy(out, 0u);
    memcpy(&h, out, sizeof h);
    h.kick0 = n->kick, h.brk0 = n->brk, h.pat0 = n->pat;
    memcpy(out, &h, sizeof h);
}
void lb_state_step(uint8_t *out, const uint8_t *now_raw, const uint8_t *now_plain, const uint8_t *from_raw, const uint8_t *from_plain,
                   const uint8_t *to_raw, const uint8_t *to_plain)
{
    st_head_t n, f, t;
    int32_t k, b, q, follows;
    memcpy(&n, now_raw, sizeof n);
    memcpy(&f, from_raw, sizeof f);
    memcpy(&t, to_raw, sizeof t);
    k = f.pat == t.pat && f.kick != t.kick ? t.kick : n.kick;   /* (the kick, the break the step picked; else the one there is) */
    b = f.pat == t.pat && f.brk != t.brk ? t.brk : n.brk;
    q = f.pat == t.pat && f.bsq != t.bsq && f.bsq >= 0 && t.bsq >= 0 && n.bsq >= 0 && (n.pat == f.pat || pl_free) ? t.bsq : n.bsq;
    follows = f.pat == t.pat && f.bsq != t.bsq && t.bsq >= 0 && n.bsq == f.bsq && n.pat != f.pat ? t.bsq : -1;
    if (n.kick == f.kick && n.brk == f.brk && n.pat == f.pat && f.pat == t.pat && !lb_state_diff(now_plain, from_plain)) {
        st_vars(to_raw);                 /* (nothing else has moved: the state itself, to the last bit) */
        if (n.sync)
            set.tempo_x10 = ((const settings_t *)(const void *)(now_raw + st_off(&set)))->tempo_x10;
    } else if (n.kick == f.kick && f.kick == t.kick && n.brk == f.brk && f.brk == t.brk && n.pat / (int32_t)NPAT == f.pat / (int32_t)NPAT &&
        f.pat / (int32_t)NPAT == t.pat / (int32_t)NPAT) {
        st_merge(out, now_raw, from_raw, to_raw);
        st_vars(out);
        set.pattern = (uint8_t)(n.pat % (int32_t)NPAT);
    } else {
        st_merge(out, now_plain, from_plain, to_plain);
        st_vars(out);
        st_nav(k, b, n.pat);
    }
    if (follows >= 0 && pl_own_get((uint32_t)n.pat) == PL_SAME)
        q = follows;                     /* (29 Dec 2026: picked on one pattern, still playing on another with none of its own: taken back there too) */
    if (q >= 0 && q != (int32_t)pl_in())
        pl_set((uint32_t)q);
    st_out(out, &n);
}
/* a whole state in place of the one there is now (A | B, a preset): its kick and its break, the pattern there is (keep 1) or its own (0); the
 * tempo there is if it is the host's; what the tutorial and the news have said stays said */
void lb_state_whole(uint8_t *out, const uint8_t *now_raw, const uint8_t *to_raw, int keep)
{
    st_head_t n;
    const settings_t *was = (const settings_t *)(const void *)(now_raw + st_off(&set));
    const set2_t *was2 = (const set2_t *)(const void *)(now_raw + st_off(&set2));
    memcpy(&n, now_raw, sizeof n);
    st_vars(to_raw);
    if (keep) {
        st_nav(-1, -1, n.pat);
        if (!pl_free && pl_own_get((uint32_t)n.pat) != PL_SAME)
            pl_set(pl_own_get((uint32_t)n.pat));
    }
    if (n.sync)
        set.tempo_x10 = was->tempo_x10;
    set.tut = was->tut, set.novice = was->novice, set2.news = was2->news;
    st_out(out, &n);
}
/* how 0: the silent core, its variables alone. 1: the core that plays, between two calls: refused (0) if it has moved to another pattern, kick or
 * break since the block was made (made again, then); 2: whatever it has done */
int lb_state_put(const uint8_t *b, int how)
{
    st_head_t h;
    const int32_t brk_was = (int32_t)set.brk;
    const uint32_t kick_was = ks_now(), sp_was = sp_get(set.brk);
    const uint8_t spd_was = set.brk < WK_NB ? kfxm.spd[set.brk] : 0u, roles_was = brk_roles_half;
    uint8_t ag_was[3], key;
    uint32_t pick;
    int asked;
    memcpy(&h, b, sizeof h);
    if (h.magic != ST_MAGIC || h.n != lb_state_size())
        return 0;
    if (!how) {
        st_vars(b);
        return 1;
    }
    if (how == 1 && (h.kick0 != (drop_kick_back ? (int32_t)drop_kick_back - 1 : (int32_t)kick_was) ||
                     h.brk0 != (sc_b0 ? (int32_t)sc_b0 - 1 : brk_was) || h.pat0 != (int32_t)pat_cur()))
        return 0;
    lu_all_stop();
    memcpy(ag_was, &set2.kps[kick_was].old[3], 3u);
#define ST_SAME(v) (!memcmp(b + st_off(&(v)), &(v), sizeof(v)))
    if (!ST_SAME(set.bkeys) || !ST_SAME(kx2.selk) || !ST_SAME(kx2.rsv) || !ST_SAME(set2.oct) || !ST_SAME(kfxm.bk4)
#if LB_MYK
        || !ST_SAME(kfxm.myk)
#endif
        ) {                              /* (the keys' layout another: what one holds lets go of what it was, as on RESET) */
        ovl_latched = 0u;
        bk_release_all();
        rec_layer_off();
#if LB_MYK
        my_clear();
#endif
    }
#undef ST_SAME
    asked = brk_next >= 0 || brk_pick >= 0;
    key = pl_bare == 3u ? 2u : 0u, pick = pbp_drop ? pl_in() : PL_SAME;
    st_vars(b);
    if (pl_bare)
        pl_bare |= key;                  /* (BRK SEQ over THE BREAK by its key: it goes on) */
    brk_pick = -1;
    if (bch_run >= 0 && kfxm.bchn[bch_run][bch_pos & 7])   /* (a BRK CHAIN playing goes on from its place) */
        pl_set(kfxm.bchn[bch_run][bch_pos & 7] - 1u);
    else {
        bch_run = -1;
        if (bch_pend < 0)
            pl_next = PL_SAME;           /* (what was picked for the bar's end was the other state's) */
        if (pick != PL_SAME)
            pl_set(pick);                /* (a build's pick, in already: its drop gives it to the pattern it brings) */
    }
    undo_idx = 0xFFu;                    /* (SEL + SAVE's was another state's) */
    if (set.kslot != kick_was || ((ag_was[0] ^ set2.kps[set.kslot].old[3]) & 127u) || ag_was[1] != set2.kps[set.kslot].old[4])
        ag_came = 1u;                    /* (AUTO GAIN: another kick, or the one it was before a preset: its own gain) */
    ui.kpreset = (uint8_t)kpre_mem(set.kslot);
    if (brk_roles_half != roles_was) {   /* (a project of before: its slices sorted as then) */
        brk_auto_roles((brk_break_t *)(uintptr_t)brk_get_break());
#if LB_FX2
        brk_fol_roles((brk_break_t *)(uintptr_t)brk_get_break());
#endif
    }
    apply_due = apply_kick = apply_fx = 0u;
    chaos_push();
    settings_apply();
    {                                    /* (how loud its kick is heard: the state's own word, true of the kick it has; ag_sent has just marked it to be
                                          * heard again, as a kick a knob has changed: an FM-1 taken in went back out a bit another) */
        uint8_t *v = &set2.kps[ks_now()].old[3];
        const uint8_t *w = b + st_off(v);
        v[0] = w[0], v[2] = w[2];
        ag.need = !v[0] || v[0] & 128u;
    }
    pat_apply();
    split_push();
    ovl_push();
    ext.used = 0.0f;                     /* (the host's tempo, if it is followed: said again, to its last digit) */
    if ((int32_t)set.brk != brk_was || asked || sp_get(set.brk) != sp_was || (set.brk < WK_NB && kfxm.spd[set.brk] != spd_was)) {
        if (spv_on)                      /* (as break_ask: a BLEND between two breaks plays its last loop) */
            spv_l = 0u;
        brk_next = (int32_t)set.brk;
        brk_again = 1u;
    }
    set_dirty = 1u;
    foot_dirty = 1u;
    ui.redraw = RG_ALL;
    return 1;
}
