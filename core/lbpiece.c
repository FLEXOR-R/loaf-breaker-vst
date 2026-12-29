/* The one window's sounds, patterns, chains, rhythms and breaks (28 Dec 2026): see lbcore.h, ABI 37. Compiled with the firmware (lbcore.c includes it after
 * lbtwin.c and lbstate.c). A READ call runs in the silent core and leaves its variables as they were; a HAND call in the one that plays, on the audio thread:
 * nothing allocated, a few KB moved at the most, the change made by the firmware's own words where it has them. */
static void lb_tick1(void);
static int lb_snap_ready(void);

/* ---- a block: its letters, its version, its length, then what it holds under a checksum: one cut short, of another kind or damaged is refused before a
 * byte of it is used. (A kick's is lb_kick_read's, "LBK1", as the .lbkick files have always been) ---- */
#define PC_VER 1u
typedef struct { uint8_t mg[4]; uint16_t ver, len; uint32_t crc; } pc_head_t;
static void pc_seal(void *b, const char *mg, uint32_t n)
{
    pc_head_t *h = (pc_head_t *)b;
    memcpy(h->mg, mg, 4);
    h->ver = PC_VER, h->len = (uint16_t)n;
    h->crc = sy_crc((const uint8_t *)b + sizeof *h, n - (uint32_t)sizeof *h, 0);
}
static int pc_good(const uint8_t *b, const char *mg, uint32_t n)
{
    pc_head_t h;
    if (!b)
        return 0;
    memcpy(&h, b, sizeof h);
    return !memcmp(h.mg, mg, 4) && h.ver == PC_VER && h.len == n && h.crc == sy_crc(b + sizeof h, n - (uint32_t)sizeof h, 0);
}

/* ---- a pattern ----
 * All that is one pattern's: its steps, its KICK's notes, each step's settings, the drums' bars 3 and 4, its own KICK, BREAK and BRK SEQ. Not in it, for they
 * are not the pattern's: SWING (one for all), which MOTION it plays (its eight are shared; the FM-1's own COPY leaves it too), the sounds themselves. */
typedef struct {
    pc_head_t h;
    uint16_t bpm;                        /* its break's tempo x100 (0 not known: the FM-1's own) */
    uint8_t kick, brk, seq, rsv[3];      /* 0 none; 1 + the kick; 1 + the break as this core numbers it, PC_NAMED by its name alone; 1 + BRK SEQ's code,
                                          * 255 THE BREAK (set2.pbp's) */
    char brkname[12], seqname[12];       /* (the names count, the numbers are where they are looked for first) */
    pat_t p;
    uint16_t dx[6];
    uint8_t b[STEPB_N], kn[13], hits[NDRUMS_SAVED], pad[6];
} pc_pat_t;
_Static_assert(sizeof(pc_pat_t) == sizeof(pc_head_t) + 32u + sizeof(pat_t) + 12u + STEPB_N + 24u, "a pattern's block: the same on every machine");
#define PC_PAT "LBP1"
#define PC_NAMED 255u
static uint32_t pc_brk_named(const char *nm, uint32_t at)   /* this bank's break of that name (`at` looked at first): 1 + it, 0 none */
{
    const bank_slot_t *s = sy_vslot(at);
    uint32_t i;
    if (!nm[0])
        return 0u;
    if (s && !strncmp(s->name, nm, 12))
        return at + 1u;
    for (i = 0; (s = sy_vslot(i)) != 0; i++)
        if (!strncmp(s->name, nm, 12))
            return i + 1u;
    return 0u;
}
static uint32_t pc_near(uint32_t bpm, const bank_slot_t *(*slot)(uint32_t), uint32_t n)   /* (as the exchange, sy_maps: the nearest tempo, the first of two) */
{
    uint32_t i, best = 0u, bd = ~0u;
    const bank_slot_t *s;
    for (i = 0; bpm && i < n && (s = slot(i)) != 0; i++) {
        uint32_t d = s->bpm_x100 > bpm ? s->bpm_x100 - bpm : bpm - s->bpm_x100;
        if (d < bd)
            bd = d, best = i;
    }
    return best;
}
static uint32_t pc_seq(const pc_pat_t *q)   /* its BRK SEQ pattern here: set2.pbp's byte; 0 SAME, not here */
{
    char t[24];
    uint32_t c;
    if (!q->seq || q->seq == 0xFFu)
        return q->seq;
    c = q->seq - 1u;
    if (c < PL_PATS)                     /* (BP1-BP16: whatever this side has there) */
        return q->seq;
    if (c < PL_WHEEL && (pl_name(c, t), !strncmp(t, q->seqname, sizeof q->seqname)))
        return q->seq;
    for (c = PL_PATS; c < PL_WHEEL; c++)
        if (pl_name(c, t), !strncmp(t, q->seqname, sizeof q->seqname))
            return c + 1u;
    return 0u;
}
static void pc_pat_seal(const sy_pat_t *c, int fm1, uint8_t *blob)   /* a pattern taken out of this core, or of an FM-1's save (sy_who done), as a block */
{
    pc_pat_t q;
    const bank_slot_t *s = 0;
    char t[24];
    memset(&q, 0, sizeof q);
    q.p = c->p;
    memcpy(q.dx, c->dx, sizeof q.dx);
    memcpy(q.b, c->b, sizeof q.b);
    memcpy(q.kn, c->kn, sizeof q.kn);
    memcpy(q.hits, c->hits, sizeof q.hits);
    q.kick = c->sck;
    if (c->scb) {
        uint32_t f = c->scb - 1u, j;
        int32_t v = fm1 ? sy_fv(f) : (int32_t)f;
        s = v >= 0 ? sy_vslot((uint32_t)v) : 0;
        if (s)
            q.brk = (uint8_t)(v + 1);
        else if (fm1 && f >= sy_unb && f < sy_unb + sy_unn) {   /* (one of the FM-1's own, that isn't here: its name) */
            memcpy(q.brkname, sy_unm[f - sy_unb], sizeof q.brkname);
            q.brk = q.brkname[0] ? PC_NAMED : 0u;
        } else
            for (j = 0; fm1 && j < sy_nf; j++)
                if (sy_fno(j) == f)
                    s = sy_fslot(j), q.brk = PC_NAMED;
        if (s) {
            strncpy(q.brkname, s->name, sizeof q.brkname);
            q.bpm = (uint16_t)(s->bpm_x100 < 65535u ? s->bpm_x100 : 65535u);
        }
    }
    if (c->pbp == 0xFFu || (c->pbp && c->pbp <= PL_WHEEL)) {
        q.seq = c->pbp;
        pl_name(c->pbp == 0xFFu ? PL_THEBREAK : c->pbp - 1u, t);
        strncpy(q.seqname, t, sizeof q.seqname);
    }
    pc_seal(&q, PC_PAT, sizeof q);
    memcpy(blob, &q, sizeof q);
}
static int pc_pat_open(const uint8_t *blob, sy_pat_t *c, pc_pat_t *q)   /* and back: 0 not one. Its break in this core's numbers */
{
    uint32_t b;
    if (!pc_good(blob, PC_PAT, sizeof *q))
        return 0;
    memcpy(q, blob, sizeof *q);
    memset(c, 0, sizeof *c);
    c->p = q->p;
    memcpy(c->dx, q->dx, sizeof c->dx);
    memcpy(c->b, q->b, sizeof c->b);
    memcpy(c->kn, q->kn, sizeof c->kn);
    memcpy(c->hits, q->hits, sizeof c->hits);
    c->has_dx = c->has_sc = c->has_pbp = 1u;
    c->sck = q->kick <= KICK_MEMS ? q->kick : 0u;
    b = q->brk ? pc_brk_named(q->brkname, q->brk - 1u) : 0u;
    c->scb = (uint8_t)(b || !q->brk || !q->brkname[0] ? b : pc_near(q->bpm, sy_vslot, BANK_NSLOTS) + 1u);
    c->pbp = (uint8_t)pc_seq(q);
    return 1;
}
typedef struct { pat_t p[NPAT]; uint8_t sb[NPAT][STEPB_N], kh[KH_SIZE]; } pc_grp_t;   /* (the steps' bytes right after the patterns: pat_scan's) */
static int pc_grp_get(uint32_t g, pc_grp_t *o)   /* a group that is in the store alone, as grp_load reads it: 0 never saved, 16 empty ones */
{
    uint32_t i;
    if (grp_has(g) && lbs_load(OBJ_PG0 + g, o->p, sizeof o->p) == (int)sizeof o->p && lbs_load(OBJ_KG0 + g, o->kh, KH_SIZE) == (int)KH_SIZE &&
        lbs_load(OBJ_SG0 + g, o->sb, sizeof o->sb) == (int)sizeof o->sb) {
        for (i = 0; dx_old && i < NPAT; i++)
            PAT_LEN(&o->p[i]) &= 0x1Fu;  /* (dx_lens) */
        return 1;
    }
    memset(o, 0, sizeof *o);
    for (i = 0; i < NPAT; i++) {
        sy_pat_t e;
        sy_pat_blank(&e);
        o->p[i] = e.p;
    }
    return 0;
}
static void pc_pat_get(uint32_t P, sy_pat_t *c)   /* pattern P as it is now: the group in RAM, the one parked, or the store's */
{
    const uint32_t g = P / NPAT, i = P % NPAT;
    const uint8_t *kh;
    pc_grp_t o;
    sy_pat_blank(c);
    memcpy(c->dx, dx.b[g][i], sizeof c->dx);
    if (g == set.pgrp % NGRP) {
        c->p = pats.p[i];
        memcpy(c->b, steps.b[i], STEPB_N);
        kh = pats.kn[0];
    } else if (grp_parked(g)) {
        c->p = parkd.p[i];
        memcpy(c->b, parkd.sb[i], STEPB_N);
        kh = parkd.kh;
    } else {
        if (!pc_grp_get(g, &o))
            memset(c->dx, 0, sizeof c->dx);
        c->p = o.p[i];
        memcpy(c->b, o.sb[i], STEPB_N);
        kh = o.kh;
    }
    memcpy(c->kn, kh + 13u * i, 13);
    memcpy(c->hits, kh + 13u * NPAT + NDRUMS_SAVED * i, NDRUMS_SAVED);
    c->sck = kfxm.sck[P], c->scb = kfxm.scb[P], c->pbp = set2.pbp[P];
    c->has_dx = c->has_sc = c->has_pbp = 1u;
}
static int pc_grp_put(uint32_t g, const pc_grp_t *o)
{
    if (plat_store_save(OBJ_PG0 + g, o->p, sizeof o->p) || plat_store_save(OBJ_KG0 + g, o->kh, KH_SIZE) || plat_store_save(OBJ_SG0 + g, o->sb, sizeof o->sb))
        return 0;
    set2.lgrp = (uint8_t)(set2.lgrp & ~(1u << g));   /* (as grp_save: the group is LOAF BREAKER's) */
#if LB_HANDS
    pfull[g] = pat_scan(o->p);
#endif
    return 1;
}
static int pc_pat_set(uint32_t P, const sy_pat_t *c)   /* c in P's place, wherever that is; the pattern in hand: heard from its next step, as a PASTE */
{
    const uint32_t g = P / NPAT, i = P % NPAT;
    uint8_t sc[3];
    if (wiped)
        return 0;
    if (g == set.pgrp % NGRP) {
        undo_what = UNDO_PASTE, undo_idx = (uint8_t)i;   /* (SEL + SAVE takes it back, as a PASTE) */
        pat_take(&undo_pat, i);
        undo_re &= 2u;
        undo_t = plat_ms();
        pats.p[i] = c->p;
        memcpy(pats.kn[i], c->kn, sizeof c->kn);
        memcpy(pats.hits[i], c->hits, sizeof c->hits);
        memcpy(steps.b[i], c->b, STEPB_N);
    } else if (grp_parked(g)) {
        parkd.p[i] = c->p;
        memcpy(parkd.kh + 13u * i, c->kn, sizeof c->kn);
        memcpy(parkd.kh + 13u * NPAT + NDRUMS_SAVED * i, c->hits, sizeof c->hits);
        memcpy(parkd.sb[i], c->b, STEPB_N);
#if LB_HANDS
        {
            pc_grp_t o;
            memcpy(o.p, parkd.p, sizeof o.p);
            memcpy(o.sb, parkd.sb, sizeof o.sb);
            pfull[g] = pat_scan(o.p);
        }
#endif
    } else {
        pc_grp_t o;
        uint32_t k;
        if (dx_old)                      /* (a save from before the 64 steps: its groups' lengths cleaned now, or this one's would be cut as it comes in) */
            for (k = 0; k < NGRP; k++)
                if (k != g && k != set.pgrp % NGRP && !grp_parked(k) && pc_grp_get(k, &o))
                    (void)pc_grp_put(k, &o);
        if (!pc_grp_get(g, &o))
            memset(dx.b[g], 0, sizeof dx.b[g]);
        if (dx_old && !dx_save())
            dx_old = 0u;
        o.p[i] = c->p;
        memcpy(o.kh + 13u * i, c->kn, sizeof c->kn);
        memcpy(o.kh + 13u * NPAT + NDRUMS_SAVED * i, c->hits, sizeof c->hits);
        memcpy(o.sb[i], c->b, STEPB_N);
        if (!pc_grp_put(g, &o))
            return 0;
    }
    memcpy(dx.b[g][i], c->dx, sizeof c->dx);
    if (P == pat_cur())
        pat_apply();
    sc[0] = c->sck, sc[1] = c->scb;
    sc[2] = (uint8_t)(c->pbp == 0xFFu ? PL_THEBREAK : c->pbp && c->pbp <= PL_WHEEL ? c->pbp - 1u : PL_SAME);
    scene_put(P, sc);
    dirty_bf();
    return 1;
}
LB_API uint32_t lb_pat_size(void) { return (uint32_t)sizeof(pc_pat_t); }
LB_API int lb_pat_read(const uint8_t *img, uint32_t n, int p, uint8_t *blob)
{
    sy_pat_t c;
    if (p < 0 || p >= (int)NPAT_ALL || (img && sy_parse(img, n)))
        return 0;
    if (img) {
        sy_who(1);
        (void)sy_pat_get(1, (uint32_t)p, &c);
    } else
        pc_pat_get((uint32_t)p, &c);
    pc_pat_seal(&c, img != 0, blob);
    return 1;
}
LB_API int lb_pat_info(const uint8_t *blob, lb_patinfo_t *o)
{
    pc_pat_t q;
    sy_pat_t c;
    const pat_t *const tp = dx_tp;
    uint16_t was[6];
    uint32_t d, b, j, m, bm = 0u;
    uint8_t *k = o->pic;
    memset(o, 0, sizeof *o);
    if (!pc_pat_open(blob, &c, &q))
        return 0;
    memcpy(was, dx.b[dx_tg % NGRP][dx_ts % NPAT], sizeof was);   /* (the drums' bars 3 and 4 are found by a place in dx: lent, given back) */
    memcpy(dx.b[dx_tg % NGRP][dx_ts % NPAT], c.dx, sizeof was);
    dx_tp = &c.p;
    for (d = 0; d < NDRUMS; d++) {       /* (edx_bank's forty bytes) */
        m = drum_bars(&c.p, d);
        o->bars = (int)m > o->bars ? (int)m : o->bars;
        *k++ = (uint8_t)m;
    }
    for (d = 0; d < NDRUMS; d++)
        for (b = 0; b < 4u; b++) {
            m = drum_bar(&c.p, d, b);
            *k++ = (uint8_t)m, *k++ = (uint8_t)(m >> 8);
            for (j = 0; j < 16u && b < drum_bars(&c.p, d); j++)
                o->hits[d] += (int)(m >> j & 1u);
        }
    dx_tp = tp;
    memcpy(dx.b[dx_tg % NGRP][dx_ts % NPAT], was, sizeof was);
    for (j = 0; j < PAT_STEPS; j++) {
        const uint8_t *st_ = c.p.st[j];
        bm |= st_[0] ? 1u << j : 0u;
        o->hits[4] += st_[0] != 1u || st_[1] || st_[2] & 7u;
    }
    sy_w32(k, bm);
    o->kick = c.sck;
    o->brk = (int)(q.brk ? pc_brk_named(q.brkname, q.brk - 1u) : 0u);
    o->bseq = c.pbp;
    memcpy(o->brkname, q.brkname, sizeof q.brkname);
    memcpy(o->bseqname, q.seqname, sizeof q.seqname);
    return 1;
}
LB_API int lb_pat_put(int p, const uint8_t *blob)
{
    pc_pat_t q;
    sy_pat_t c;
    if (p < 0 || p >= (int)NPAT_ALL)
        return 0;
    if (!blob)
        sy_pat_blank(&c);
    else if (!pc_pat_open(blob, &c, &q))
        return 0;
    return pc_pat_set((uint32_t)p, &c);
}
static uint32_t pc_brk_fm1(const pc_pat_t *q)   /* its break on the FM-1 whose save is in sy_buf (sy_who done): 1 + its number there; as sy_to_fm1, the names first */
{
    uint32_t v, i;
    if (!q->brk || !q->brkname[0])
        return 0u;
    if ((v = pc_brk_named(q->brkname, q->brk - 1u)) != 0u)
        return sy_to_fm1(v - 1u) + 1u;
    for (i = 0; i < sy_nf; i++)
        if (!strncmp(sy_fslot(i)->name, q->brkname, 12))
            return sy_fno(i) + 1u;
    for (i = 0; i < sy_unn; i++)
        if (!strncmp(sy_unm[i], q->brkname, 12))
            return sy_unb + i + 1u;
    return sy_fno(pc_near(q->bpm, sy_fslot, sy_nf)) + 1u;
}
LB_API uint32_t lb_fm1_put_pats(const uint8_t *fm1, uint32_t n, const uint8_t *blobs, const uint8_t *to, int np, uint8_t *out, uint32_t cap)
{
    int i;
    for (i = 0; i < np; i++)             /* (a bad one: nothing is sent, not the others without it) */
        if (to[i] >= NPAT_ALL || !pc_good(blobs + (uint32_t)i * sizeof(pc_pat_t), PC_PAT, sizeof(pc_pat_t)))
            return 0;
    if (sy_parse(fm1, n))
        return 0;
    sy_who(1);
    for (i = 0; i < np; i++) {
        pc_pat_t q;
        sy_pat_t c;
        uint8_t *sc;
        (void)pc_pat_open(blobs + (uint32_t)i * sizeof q, &c, &q);
        c.scb = 0u;
        sy_pat_put(1, to[i], &c);
        if ((sc = sy_sc(1)) != 0)
            sc[NPAT_ALL + to[i]] = (uint8_t)pc_brk_fm1(&q);
    }
    return sy_build(out, cap);
}
static float pc_sink[2 * APP_BLOCK];
static void pc_alone(void)               /* the silent core, a copy of it kept: stopped, no hand on it, no chain, drop or track, what still rings heard out */
{
    uint32_t i, k, still = 0u;
    lb_blind = 1;
    lu_all_stop();
    if (ui.trk_on)
        track_stop("");
    ch_run = ch_pend = bch_run = bch_pend = -1;
    ch_next = -1;
    pat_next = -1;
    rf_panel.buttons = rf_panel.buttons_tap = 0u;
    memset(rf_panel.key_vel, 0, sizeof rf_panel.key_vel);
    for (i = 0; i < RF_NKEY; i++)
        lb_key_raw((int)i, 0, 0);
    ovl_latched = 0u;
    kr_lat = kr_key = -1;
    kk_cn = 0u;
    bk_release_all();
    brk_play(0);
    for (i = 0; i < 700u && still < 8u; i++) {   /* (4 s at the most) */
        float m = 0.0f;
        for (k = 0; k < 6u; k++)
            lb_ms(!k && !(i % 3u));
        lb_audio(pc_sink, APP_BLOCK);
        for (k = 0; k < 2u * APP_BLOCK; k++)
            m = brk_absf(pc_sink[k]) > m ? brk_absf(pc_sink[k]) : m;
        still = m < 2e-5f ? still + 1u : 0u;
    }
}
LB_API uint32_t lb_pat_render(const uint8_t *blob, float *lr, uint32_t frames)
{
    pc_pat_t q;
    sy_pat_t c;
    uint32_t at = 0u, n, j, ms = 0u;
    if (!pc_pat_open(blob, &c, &q) || !lb_snap_ready())
        return 0;
    snap_take(lb_snapbuf);
    pc_alone();
    {
        const uint32_t i = set.pattern % NPAT, P = pat_cur();
        const float t = brk_get_tempo();
        pats.p[i] = c.p;
        memcpy(pats.kn[i], c.kn, sizeof c.kn);
        memcpy(steps.b[i], c.b, STEPB_N);
        memcpy(dx.b[set.pgrp % NGRP][i], c.dx, sizeof c.dx);
        kfxm.sck[P] = c.sck, kfxm.scb[P] = c.scb, set2.pbp[P] = c.pbp;
        if (c.sck && c.sck - 1u != set.kslot)
            kick_mem_go(c.sck - 1u);
        if (c.pbp && !pl_free)
            pl_set(c.pbp == 0xFFu ? PL_THEBREAK : c.pbp - 1u);
        if (c.scb && c.scb <= n_breaks && c.scb - 1u != set.brk) {
            brk_pick = -1;
            break_ask(c.scb - 1u);       /* (stopped: written whole in the frames that follow) */
        }
        pat_apply();
        for (j = 0; j < 90u; j++)
            lb_ms(j % 15u == 0u);
        lb_audio(pc_sink, APP_BLOCK), lb_audio(pc_sink, APP_BLOCK);
        n = (uint32_t)((float)pat_full16() * (60.0f / 4.0f * 44100.0f) / t + 0.5f);
    }
    n = n < frames ? n : frames;
    lb_blk_at = APP_BLOCK;               /* (its first step is the first sample) */
    brk_play(1);
    while (at < n) {
        uint32_t f = n - at < 44u ? n - at : 44u;
        lb_audio(lr + 2u * at, f);
        at += f;
        while ((uint64_t)ms * 441u < (uint64_t)at * 10u)
            lb_ms(++ms % 15u == 0u);
    }
    snap_put(lb_snapbuf);
    return n;
}
LB_API void lb_pat_owns(uint8_t *out)
{
    uint32_t p;
    for (p = 0; p < NPAT_ALL; p++, out += 3) {
        const uint32_t b = set2.pbp[p];
        out[0] = kfxm.sck[p] <= KICK_MEMS ? kfxm.sck[p] : 0u;
        out[1] = kfxm.scb[p] <= n_breaks ? kfxm.scb[p] : 0u;
        out[2] = (uint8_t)(b <= PL_WHEEL || b == 0xFFu ? b : 0u);
    }
}
LB_API int lb_pat_own(int p, int what, int v)
{
    uint8_t s[3];
    if (p < 0 || p >= (int)NPAT_ALL || what < 0 || what > 2 || v < 0 || (what == 2 ? (uint32_t)v > PL_WHEEL && v != 255 : (uint32_t)v > (what ? n_breaks : KICK_MEMS)))
        return 0;
    scene_get((uint32_t)p, s);
    s[what] = (uint8_t)(what < 2 ? v : v == 255 ? (int)PL_THEBREAK : v ? v - 1 : (int)PL_SAME);
    scene_put((uint32_t)p, s);
    dirty_bf();
    return 1;
}

/* ---- a kick (its block lb_kick_read's, "LBK1") ---- */
static int pc_kick_open(const uint8_t *b, sy_kick_t *c)   /* 0 not one, or one that says what no knob can (a file damaged past its letters) */
{
    uint32_t i;
    float f[sizeof(kick_t) / 4u];
    if (!b || !sy_kblob_ok(b))
        return 0;
    sy_kblob_get(b, c);
    memcpy(f, &c->k, sizeof f);
    for (i = 0; i < KICK_LAYERS; i++)    /* (each layer's effect and spare bytes: no numbers) */
        f[i * sizeof(kick_layer_t) / 4u + offsetof(kick_layer_t, fx) / 4u] = 0.0f;
    for (i = 0; i < sizeof f / sizeof f[0]; i++)
        if (!(f[i] > -8.0f && f[i] < 8.0f))
            return 0;
    for (i = 0; i < KICK_LAYERS; i++)
        if (c->k.l[i].fx >= KICK_FX)
            return 0;
    return 1;
}
static void pc_kick_live(sy_kobjs_t *o)  /* this core's kicks where they are, rather than their saved objects */
{
    memset(o, 0, sizeof *o);
    o->S = &set, o->ST = &steps, o->K2 = &km2, o->KL = &klab, o->KF = &kfxm, o->X = kx2.m, o->P = kx2.px, o->S2 = &set2, o->W = kfxm.kwv, o->ME = kfxm.kme;
#if LB_KM2
    o->SR = dx.k;
#endif
}
static uint32_t pc_kick_crc(const sy_kick_t *k)
{
    sy_kick_t c = *k;
#if LB_KM2
    const uint32_t end = (uint32_t)(offsetof(sy_kick_t, src) + sizeof c.src);
#else
    const uint32_t end = (uint32_t)(offsetof(sy_kick_t, me) + sizeof c.me);
#endif
    c.k.volume = 0.0f;
    c.ps.old[3] = c.ps.old[5] = 0u;
    return sy_crc((const uint8_t *)&c, end, 0) | 1u;   /* (a file of before 28 Dec 2026: anything in the bytes past its last field) */
}
/* ---- a drum's sound: its knobs, its extras (perc_x), its LAB, as a memory of the FM-1 holds it; a hit out of a break by that break's name. Not in it: the open
 * hat's DECAY and LEVEL (one for all the hats); the player's own SAMPLE is said, its sound stays where it is ---- */
typedef struct {
    pc_head_t h;
    uint8_t v, rsv;
    uint16_t bpm;                        /* the hit's break's (0: none) */
    char brkname[12];
    float f[6];
    uint8_t x[PX_N], lab[PL_N];
} pc_drum_t;
#define PC_DRUM "LBD1"
_Static_assert(sizeof(perc_voice_t) == 24u && sizeof(pc_drum_t) == sizeof(pc_head_t) + 40u + PX_N + PL_N && !(sizeof(pc_drum_t) & 3u),
               "a drum's block: the same on every machine");
/* the same sound or pattern, wherever it comes from: what a block says without what only its place says (a break's number, a BRK SEQ's; how loud AUTO GAIN
 * heard the kick, the volume of the mix it was taken from); 0 not a block */
LB_API uint32_t lb_piece_crc(const uint8_t *blob)
{
    if (pc_good(blob, PC_PAT, sizeof(pc_pat_t))) {
        pc_pat_t q;
        memcpy(&q, blob, sizeof q);
        q.brk = q.brk != 0u, q.seq = q.seq != 0u;
        return sy_crc((const uint8_t *)&q + sizeof q.h, sizeof q - sizeof q.h, 0) | 1u;
    }
    if (blob && sy_kblob_ok(blob)) {
        sy_kick_t c;
        sy_kblob_get(blob, &c);
        return pc_kick_crc(&c);
    }
    if (pc_good(blob, PC_DRUM, sizeof(pc_drum_t))) {
        pc_drum_t q;
        memcpy(&q, blob, sizeof q);
        if (q.brkname[0])
            q.x[PX_DTIME] = 1u;
        return sy_crc((const uint8_t *)&q + sizeof q.h, sizeof q - sizeof q.h, 0) | 1u;
    }
    return 0u;
}
LB_API int lb_kick_put(int k, const uint8_t *blob)
{
    sy_kobjs_t o;
    sy_kick_t c, was;
    if (k < -1 || k >= (int)KICK_MEMS || !pc_kick_open(blob, &c))
        return 0;
    lu_all_stop();                       /* (AUTO GAIN going round the kicks in silence: back on the player's first) */
    if (k < 0)
        k = drop_kick_back ? drop_kick_back - 1 : (int)ks_now();   /* (a build with a kick of its own: the player's, back at the drop) */
    pc_kick_live(&o);
    memset(&was, 0, sizeof was);
    sy_kick_get(&o, (uint32_t)k, &was);
    if (pc_kick_crc(&was) == pc_kick_crc(&c))
        return 1;                        /* (the very kick that is there: not said again to the engine, not a hair of it moves) */
    sy_kick_put(&o, (uint32_t)k, &c);
#if LB_KM2
    mk_forget((uint32_t)k);              /* (MAKE: this one its OWN now, as a copy) */
#endif
    if ((uint32_t)k == ks_now()) {
#if LB_AG
        ag_came = 1u;                    /* (its own gain at once) */
#endif
        ui.kpreset = (uint8_t)kpre_mem((uint32_t)k);
        changed_fx();
    }
    changed_kick();                      /* (one of another memory too: a STACK takes its attack from it) */
    ui.redraw |= RG_HEAD | RG_BLOCKS | RG_FOOT;
    return 1;
}
LB_API int lb_kick_pic_of(const uint8_t *blob, int n, int ms, float *out)
{
    sy_kobjs_t o;
    sy_kick_t c;
    int r;
    if (!pc_kick_open(blob, &c) || !lb_snap_ready())
        return 0;
    snap_take(lb_snapbuf);
    pc_kick_live(&o);
    sy_kick_put(&o, ks_now(), &c);
    r = lb_pic(0, n, ms, out);
    snap_put(lb_snapbuf);
    return r;
}
LB_API int lb_kick_name(const uint8_t *blob, char *out, int cap)
{
    sy_kick_t c;
    uint32_t i, j, n = 0u, most = 0u;
    if (cap < 1)
        return 0;
    out[0] = 0;
    if (!pc_kick_open(blob, &c))
        return 0;
    for (i = 0; !c.lab.pre && i < KICK_PRESETS_MEM; i++) {   /* (never a PRESET picked: the built-in of its memory, which a block doesn't say; the one it has the
                                          * most of) */
        kick_t b = c.k;
        const uint8_t *x = (const uint8_t *)&b, *y = (const uint8_t *)&c.k;
        uint32_t same = 0u;
        kick_preset(&b, i);
        for (j = 0; j < sizeof b; j += 4u)
            same += !memcmp(x + j, y + j, 4);
        if (same > most)
            most = same, n = i;
    }
    sy_kick_said(&c, n, out, (uint32_t)cap);
    return (int)strlen(out);
}
/* Which bytes of a kick are which of its parts (28 Dec 2026), from every knob of lb_x_parts turned and what moved looked at (piecetest does it again): the
 * parts are the menu's tabs, HIT its CLICK, TOK and STACK, PUNCH the note's fall too, SUB with GRIT, TAIL with END, GATE, BASS and SUSTAIN, DIRT with FX1 and FX2.
 * LEVEL has what is of no part: VOLUME, THIS KICK's gain, MORPH, its preset's name, its knobs' functions. A byte shared by two parts is cut in bits below. */
#define PC_K(m) (uint16_t)offsetof(sy_kick_t, m), (uint8_t)sizeof(((sy_kick_t *)0)->m)
static const struct { uint16_t at; uint8_t n, part; } PC_PART[] = {
    {PC_K(k.l[KL_CLICK]), LB_KP_HIT}, {PC_K(k.l[KL_PUNCH]), LB_KP_PUNCH}, {PC_K(k.l[KL_SUB]), LB_KP_SUB}, {PC_K(k.l[KL_GRIT]), LB_KP_SUB},
    {PC_K(k.l[KL_SUB].rsv), LB_KP_DIRT}, {PC_K(k.l[KL_PUNCH].rsv), LB_KP_DIRT}, {PC_K(k.l[KL_GRIT].rsv), LB_KP_DIRT}, {PC_K(k.l[KL_CLICK].rsv), LB_KP_DIRT},
    {PC_K(k.l[KL_GRIT].rsv[1]), LB_KP_TAIL}, {PC_K(k.l[KL_CLICK].rsv[2]), LB_KP_TAIL},   /* (SUSTAIN's two; the rest there DISTO's, SCREAM's) */
    {PC_K(k.intensity), LB_KP_DIRT},
    {PC_K(ks[KS_DROP]), LB_KP_PUNCH}, {PC_K(ks[KS_TIME]), LB_KP_PUNCH}, {PC_K(ks[KS_SHAPE]), LB_KP_SUB}, {PC_K(ks[KS_HOLD]), LB_KP_SUB},
    {PC_K(ks[KS_RUMBLE]), LB_KP_TAIL}, {PC_K(ks[KS_RTIME]), LB_KP_TAIL}, {PC_K(ks[KS_ASYM]), LB_KP_SUB}, {PC_K(ks[KS_TUNE]), LB_KP_SUB},
    {PC_K(kx[2]), LB_KP_SUB}, {PC_K(kx[3]), LB_KP_SUB}, {PC_K(kx[4]), LB_KP_TAIL}, {PC_K(kx[5]), LB_KP_TAIL}, {PC_K(kx[6]), LB_KP_TAIL},   /* (CLEAN
                                          * SUB, GLIDE; REV BASS and its two) */
    {PC_K(lab), LB_KP_TAIL}, {PC_K(lab.note), LB_KP_SUB}, {PC_K(lab.curve), LB_KP_PUNCH}, {PC_K(lab.src), LB_KP_HIT}, {PC_K(lab.cross), LB_KP_HIT},
    {PC_K(lab.fade), LB_KP_HIT}, {PC_K(lab.pre), LB_KP_LEVEL},
    {PC_K(fx), LB_KP_DIRT}, {PC_K(eq), LB_KP_EQ},
    {PC_K(x2), LB_KP_HIT}, {PC_K(x2.gate), LB_KP_TAIL}, {PC_K(x2.gate_len), LB_KP_TAIL}, {PC_K(x2.gate_fade), LB_KP_TAIL},
    {PC_K(px), LB_KP_DIRT}, {PC_K(px.eq_g), LB_KP_EQ}, {PC_K(px.eq_f), LB_KP_EQ}, {PC_K(px.eq_q), LB_KP_EQ}, {PC_K(px.eq_qe), LB_KP_EQ},
    {PC_K(wr), LB_KP_DIRT}, {PC_K(ps.hm), LB_KP_DIRT}, {PC_K(ps.de), LB_KP_DIRT}, {PC_K(ps.keq_q), LB_KP_EQ}, {PC_K(wv), LB_KP_DIRT},
    {PC_K(me), LB_KP_EQ}, {PC_K(me.push), LB_KP_DIRT}, {PC_K(me.clip), LB_KP_DIRT}, {PC_K(me.out), LB_KP_DIRT},
#if LB_KM2
    {PC_K(src), LB_KP_DIRT}, {PC_K(src.sub), LB_KP_SUB}, {PC_K(src.col), LB_KP_SUB}, {PC_K(src.punch), LB_KP_PUNCH}, {PC_K(src.p), LB_KP_PUNCH},
    {PC_K(src.hit), LB_KP_HIT}, {PC_K(src.h), LB_KP_HIT}, {PC_K(src.roll), LB_KP_TAIL}, {PC_K(src.air), LB_KP_TAIL},
#if LB_KM3
    {PC_K(src.mov), LB_KP_TAIL}, {PC_K(src.tmp), LB_KP_SUB},
#endif
#endif
};
static uint8_t pc_bits(uint32_t parts, const uint8_t *map, uint32_t n)   /* the bits of a byte that are those parts' (map: each bit's) */
{
    uint32_t i, m = 0u;
    for (i = 0; i < n; i++)
        m |= parts & map[i] ? 1u << i : 0u;
    return (uint8_t)m;
}
#define PC_MIX(d, s, m) ((d) = (uint8_t)(((d) & ~(m)) | ((s) & (m))))
LB_API int lb_kick_mix(const uint8_t *from, const uint8_t *keep, uint32_t parts, uint8_t *out)
{
    enum { H = LB_KP_HIT, P = LB_KP_PUNCH, S = LB_KP_SUB, T = LB_KP_TAIL, D = LB_KP_DIRT, E = LB_KP_EQ, L = LB_KP_LEVEL };
    static const uint8_t KXH[8] = {L, L, L, L, D, D, S, L}, XOFF[8] = {D, E, D, D, D, D, D, D}, XOFF2[8] = {D, P, S, H, E, S, D, D}, FIX[8] = {T, S, D, D, D, T, D, D},
                         CO0[8] = {D, D, D, E, D, D, D, D}, CO1[8] = {T, S, T, D, T, S, H, D};   /* (switches: DST DRV SUB; XO, PEQ; DEN PNC GRT CLK MEQ MOD;
                                          * KICK_FIX_*; the CPU page's stages) */
    sy_kick_t a, b, c;
    uint8_t *const d = (uint8_t *)&c;
    const uint8_t *const s = (const uint8_t *)&b;
    uint32_t i, j, m;
    uint8_t of[sizeof c];
    if (!pc_kick_open(from, &a) || !pc_kick_open(keep, &b))
        return 0;
    c = a;
    memset(of, LB_KP_LEVEL, sizeof of);
    for (i = 0; i < sizeof PC_PART / sizeof PC_PART[0]; i++)   /* (the later ones over the earlier) */
        memset(of + PC_PART[i].at, PC_PART[i].part, PC_PART[i].n);
    for (j = 0; j < sizeof c; j++)
        if (of[j] & parts)
            d[j] = s[j];
    c.kxh = a.kxh, c.px.xoff = a.px.xoff, c.px.xoff2 = a.px.xoff2;
    PC_MIX(c.kxh, b.kxh, pc_bits(parts, KXH, 8));
    PC_MIX(c.px.xoff, b.px.xoff, pc_bits(parts, XOFF, 8));
    PC_MIX(c.px.xoff2, b.px.xoff2, pc_bits(parts, XOFF2, 8));
#if LB_KM2
    c.src.fix = a.src.fix;
    PC_MIX(c.src.fix, b.src.fix, pc_bits(parts, FIX, 8));
#endif
    if ((parts & 127u) == 127u)
        memcpy(&c.ps.co_tag, &b.ps.co_tag, 3);
    else if (!(parts & 127u))
        memcpy(&c.ps.co_tag, &a.ps.co_tag, 3);
    else {                               /* (a stage switched off goes with its part) */
        for (j = 0; j < 2u; j++) {
            c.ps.co[j] = a.ps.co_tag == CO_TAG ? a.ps.co[j] : 0u;
            m = pc_bits(parts, j ? CO1 : CO0, 8);
            PC_MIX(c.ps.co[j], b.ps.co_tag == CO_TAG ? b.ps.co[j] : 0u, m);
        }
        c.ps.co_tag = c.ps.co[0] | c.ps.co[1] ? CO_TAG : 0u;
    }
    sy_w32(out, SY_KBLOB_MAGIC);
    sy_w32(out + 4, sizeof c);
    memcpy(out + 8, &c, sizeof c);
    return 1;
}

/* ---- the breaks ---- */
static int pc_bank_ok(const uint8_t *p, uint32_t n)   /* every slot read before one is played: nothing of a bad one is ever used */
{
    const bank_header_t *h = (const bank_header_t *)(const void *)p;
    uint32_t i, j;
    if (!p || ((uintptr_t)p & 3u) || n < 16u + 168u || h->magic != BANK_MAGIC || h->version != BANK_VERSION || !h->nslots || h->nslots > BANK_NSLOTS ||
        h->data_size > n - 16u)
        return 0;
    for (i = 0; i < h->nslots; i++) {
        const bank_slot_t *s = bank_check(p, n, i), *w = sy_vslot(i);
        if (!s || s->data_off < 16u + 168u * h->nslots || (s->data_off & 3u) || s->rate < 4000u || s->rate > 192000u ||
            !s->bars || s->bars > 4u || !s->nslices || !s->name[0])
            return 0;
        for (j = 0; j < s->nslices; j++)
            if (s->slice[j] > s->slice[j + 1u])
                return 0;
        if (i < n_bank && (!w || strncmp(w->name, s->name, 12)))   /* (the numbers of before keep theirs) */
            return 0;
    }
    return h->nslots >= n_bank;
}
static void pc_bar_move(bar_rd_t *b, const uint8_t *old, uint32_t on, const uint8_t *p, uint32_t n)   /* a break being written as it plays (glide_*): on from the
                                          * same sample of the new bank, the old one can go */
{
    const uint8_t *r = b->r.p;
    uint32_t i;
    if (!r || (uintptr_t)r - (uintptr_t)old >= on)   /* (its first bar whole, it may still wait for the loop to read the second from there) */
        return;
    for (i = 0; i < n_bank; i++) {
        const bank_slot_t *a = bank_check(old, on, i), *z = bank_check(p, n, i);
        if (a && z && r >= old + a->data_off && r < old + a->data_off + a->data_len) {
            b->r.p = p + z->data_off + (r - (old + a->data_off));
            return;
        }
    }
}
LB_API int lb_bank_swap(const uint8_t *p, uint32_t n)
{
    const uint8_t *const old = BANK_PTR;
    const uint32_t on = BANK_LEN;
#if LB_BHIT
    uint32_t was;
    uint16_t k0, k1;
#endif
    if (!pc_bank_ok(p, n))
        return 0;
    pc_bar_move(&bar_a, old, on, p, n);
    pc_bar_move(&bar_b, old, on, p, n);
    lb_bank(p, n);
#if LB_BHIT
    k0 = bh.key[0], k1 = bh.key[1], was = n_breaks;
    breaks_count();                      /* (bh_stale: a SNARE's and a HAT's own hit, taken from a break that is where it was: not cut to be taken again) */
    if ((k0 >> 8) - 1u < was)
        bh.key[0] = k0;
    if ((k1 >> 8) - 1u < was)
        bh.key[1] = k1;
#else
    breaks_count();
#endif
    un_fix();
    ui.redraw = RG_ALL;
    return 1;
}

/* ---- the chains of patterns: the firmware's (set2.chn, seq.c chain_pick, track.c chain_poll) ---- */
_Static_assert(TH_N <= 12u, "lb_chains_t's names of THEN");
LB_API void lb_chains(lb_chains_t *o)
{
    uint32_t c, r;
    memset(o, 0, sizeof *o);
    for (c = 0; c < 8u; c++) {
        for (r = 0; r < 8u; r++)
            o->it[c][r] = set2.chn[c][r] <= NPAT_ALL ? set2.chn[c][r] : 0u;
        o->then[c] = (uint8_t)ch_then(c);
    }
    for (c = 0; MS_THEN && c < TH_N; c++)
        lb_cp(o->thenname[c], TH_NAME[c], sizeof o->thenname[c]);
    o->nthen = MS_THEN ? (int)TH_N : 0;
    o->run = o->ask = -1;
    if (TRK_ON)
        return;
    o->run = ch_run;
    if (ch_run >= 0)
        o->pos = ch_pos, o->round = ch_rnd;
    if (ch_pend >= 0 && chain_ok((uint32_t)ch_pend))   /* (one that can't play is the wheel's place alone) */
        o->ask = ch_pend;
}
static void pc_ch_leave(void)            /* no chain any more, nor the pattern one had asked for at the loop's end: the one playing goes round */
{
    int32_t r = ch_pend >= 0 ? chain_after(set2.chn, (uint32_t)ch_pend, 7u) : -1;
    if (r >= 0 && pat_next == (int32_t)set2.chn[ch_pend][r] - 1)
        pat_next = -1;
    if (ch_run >= 0 && ch_next >= 0 && pat_next == ch_next)
        pat_next = -1;
    ch_run = ch_pend = -1;
    ch_nrow = ch_nrun = -1;
    ch_next = -1;
    ch_adv = ch_end = 0u;
}
LB_API int lb_chain_do(int op, int a, int b, int c)
{
    uint8_t *t = set2.chn[a & 7];
    int h, on = ch_run == a && !TRK_ON;
    if (MS_NOCHAIN || op < 0 || op > 5 || (op != 4 && (a < 0 || a > 7)))
        return 0;
    if (op == 0) {
        if (b < 0 || b > 7 || c < -1 || c >= (int)NPAT_ALL)
            return 0;
        if (c >= 0)
            t[b] = (uint8_t)(c + 1);
        else {                           /* (taken out: the ones after it move up; the one playing is followed) */
            memmove(t + b, t + b + 1, (size_t)(7 - b));
            t[7] = 0u;
            if (on && ch_pos >= b)
                ch_pos--;                /* (it was the one playing: on from the place before it, -1 the start, and what came after comes next) */
            if (!chain_count((uint32_t)a) && (on || ch_pend == a))
                pc_ch_leave();
        }
    } else if (op == 1) {                /* (before place b, 8 at the end: the first empty place after it is taken, else the last one before) */
        if (b < 0 || b > 8 || c < 0 || c >= (int)NPAT_ALL || chain_count((uint32_t)a) > 7u)
            return 0;
        for (h = b; h < 8 && t[h]; h++) {}
        if (h < 8) {
            memmove(t + b + 1, t + b, (size_t)(h - b));
            if (on && ch_pos >= b && ch_pos < h)
                ch_pos++;
        } else {
            for (h = b - 1; t[h]; h--) {}
            memmove(t + h, t + h + 1, (size_t)(b - 1 - h));
            b--;
            if (on && ch_pos > h && ch_pos <= b)
                ch_pos--;
        }
        t[b] = (uint8_t)(c + 1);
    } else if (op == 2) {
        if (!MS_THEN || c < 0 || c >= (int)TH_N)
            return 0;
        kfxm.cth[a] = (uint8_t)c;
    } else if (op == 3) {                /* (4 or 8 patterns: the FM-1's rule) */
        if (!chain_ok((uint32_t)a))
            return 0;
        if (TRK_ON)
            track_stop("STOPPED");
        chain_pick((uint32_t)a);
        return ch_run == a || (ch_pend == a && pat_next >= 0);   /* (SAVE OR STOP: grp_blocked) */
    } else if (op == 4) {
        pc_ch_leave();
        return 1;
    } else {
        if (on || ch_pend == a)
            pc_ch_leave();
        memset(t, 0, 8);
        kfxm.cth[a] = 0u;
    }
    dirty();
    ui.redraw |= RG_HEAD | RG_BLOCKS;
    return 1;
}

/* ---- HOME › KICKS: the white keys as rhythms ---- */
_Static_assert(sizeof KK_ORD <= 6u, "lb_kkeys_t's modes");
LB_API void lb_kkeys(lb_kkeys_t *o)
{
    const uint32_t b = kkb_sel(), md = kk_rkil() ? 5u : kk_mode;
    char t[24];
    uint32_t k;
    memset(o, 0, sizeof *o);
    o->nmode = (int)sizeof KK_ORD;
    for (k = 0; k < sizeof KK_ORD; k++) {
        lb_cp(o->modename[k], KK_ORD[k] == 5u ? "R KILL" : KK_NAME[KK_ORD[k] % 5u], sizeof o->modename[k]);
        if (KK_ORD[k] == md)
            o->mode = (int)k;
    }
    o->bank = (int)b;
    for (k = 0; k < 15u; k++) {
        o->m[k] = b ? kx2.kkb[b - 1u].m[k] : KR_MASK[k];
        o->tri = (uint16_t)(o->tri | kr_tri(k) << k);
        kr_name(k, t);
        lb_cp(o->name[k], t, sizeof o->name[k]);
    }
    lb_cp(o->name[15], "THE KICK, ONCE", sizeof o->name[15]);
    o->held = kr_key, o->latched = kr_lat, o->lat = kk_lat != 0u;
    o->chn = kk_mode == 4u ? (int)kk_cn : 0;
    for (k = 0; k < 4u; k++)
        o->chain[k] = (int)k < o->chn ? kk_chn[k] : -1;
    for (k = 0; k < 3u; k++) {
        lb_cp(o->k16[k][0], K16_KNOB[k < 2u ? k : 3u], sizeof o->k16[k][0]);
        k16_value(k, t);
        lb_cp(o->k16[k][1], t, sizeof o->k16[k][1]);
    }
}
LB_API int lb_kkeys_do(int op, int a, int b)
{
    kk_bank_t *q;
    if (op < 0 || op > 7)
        return 0;
    kkb_fix();                           /* (the four banks made from the FM-1's own, the first time) */
    q = kk_bank();
    if (op < 3 || op == 5) {             /* a key's rhythm: the player's banks' alone */
        if (!q || a < 0 || a > 14)
            return 0;
        if (op == 0) {
            if (b < 0 || b > 15 || kr_tri((uint32_t)a))   /* (triplets have no 16ths, as on the FM-1) */
                return 0;
            kk_put((uint32_t)a, q->m[a] ^ 1u << b);
        } else if (op == 1) {
            if (b < 0 || b > 0xFFFF)
                return 0;
            kk_put((uint32_t)a, (uint32_t)b);
        } else if (op == 2) {
            kk_mark((uint32_t)a);
            q->tri = (uint16_t)(b ? q->tri | 1u << a : q->tri & ~(1u << a));
        } else {
            kk_put((uint32_t)a, KR_MASK[a]);
            if (a == 3)
                q->tri |= 1u << 3;
        }
        dirty_bf();
    } else if (op == 3) {
        if (a < 0 || a > (int)KKB_N)
            return 0;
        kx2.kkb_sel = (uint8_t)a;
        dirty();
    } else if (op == 4) {
        if (a < 0 || a >= (int)sizeof KK_ORD)
            return 0;
        kx2.kkb_rsv[0] = (uint8_t)(KKM_TAG | KK_ORD[a]);
        changed();
    } else if (op == 6)
        kk_lat = a != 0;                 /* (not saved, as on the FM-1) */
    else {
        if (a < 0 || a > 2 || !b)
            return 0;
        k16_turn((uint32_t)a, b);
    }
    ui.redraw |= RG_BLOCKS | RG_FOOT;
    return 1;
}

/* ---- a drum's sound (its block pc_drum_t, above) ---- */
static int pc_is_hit(uint32_t v, const uint8_t *x) { return v < 2u && x[PX_RSV] == PX_HIT; }
static void pc_drum_get(uint32_t v, uint32_t k, pc_drum_t *q)
{
    const bank_slot_t *s;
    memset(q, 0, sizeof *q);
    q->v = (uint8_t)v;
    memcpy(q->f, k == set.pslot[v] ? perc_voice(v) : perc_mem(v, k), sizeof q->f);
    memcpy(q->x, perc_xm(v, k), PX_N);
    memcpy(q->lab, lab_of(v, k), PL_N);
    if (pc_is_hit(v, q->x) && q->x[PX_DTIME] && (s = sy_vslot(q->x[PX_DTIME] - 1u)) != 0) {
        strncpy(q->brkname, s->name, sizeof q->brkname);
        q->bpm = (uint16_t)(s->bpm_x100 < 65535u ? s->bpm_x100 : 65535u);
    }
    pc_seal(q, PC_DRUM, sizeof *q);
}
static int pc_drum_open(const uint8_t *b, pc_drum_t *q)   /* 0 not one. Its break in this core's numbers: by its name, else the nearest tempo's, as the exchange */
{
    uint32_t i;
    if (!pc_good(b, PC_DRUM, sizeof *q))
        return 0;
    memcpy(q, b, sizeof *q);
    for (i = 0; i < 6u; i++)
        if (!(q->f[i] >= 0.0f && q->f[i] <= 1.0f))
            return 0;
    if (q->v > 2u)
        return 0;
    if (pc_is_hit(q->v, q->x) && q->brkname[0]) {
        i = pc_brk_named(q->brkname, q->x[PX_DTIME] - 1u);
        q->x[PX_DTIME] = (uint8_t)(i ? i : pc_near(q->bpm, sy_vslot, BANK_NSLOTS) + 1u);
    }
    return 1;
}
static void pc_drum_set(uint32_t v, uint32_t k, const pc_drum_t *q)
{
    memcpy(perc_xm(v, k), q->x, PX_N);
    memcpy(lab_of(v, k), q->lab, PL_N);
    memcpy(k == set.pslot[v] ? perc_voice(v) : perc_mem(v, k), q->f, sizeof q->f);
    if (k == set.pslot[v])
        dr_own[v].kept = 0u;             /* (SOUND's wheel: OWN) */
}
static int pc_drum_at(int v, int *k)     /* (which memory; 0 no such one) */
{
    if (LB_CUT_DRUMS || v < 0 || v > 2 || *k < -1 || *k >= (int)PERC_MEMS)
        return 0;
    *k = *k < 0 ? set.pslot[v] % (int)PERC_MEMS : *k;
    return 1;
}
LB_API uint32_t lb_drum_size(void) { return (uint32_t)sizeof(pc_drum_t); }
LB_API int lb_drum_read(int v, int k, uint8_t *blob)
{
    pc_drum_t q;
    if (!blob || !pc_drum_at(v, &k))
        return 0;
    pc_drum_get((uint32_t)v, (uint32_t)k, &q);
    memcpy(blob, &q, sizeof q);
    return 1;
}
LB_API int lb_drum_put(int v, int k, const uint8_t *blob)
{
    pc_drum_t q, was;
    if (!pc_drum_at(v, &k) || !pc_drum_open(blob, &q) || q.v != v)   /* (a snare's sounds are not a hat's) */
        return 0;
    pc_drum_get((uint32_t)v, (uint32_t)k, &was);
    if (!memcmp(was.f, q.f, sizeof q.f + PX_N + PL_N))
        return 1;                        /* (the very one that is there) */
    pc_drum_set((uint32_t)v, (uint32_t)k, &q);
    changed();
    ui.redraw |= RG_BLOCKS | RG_FOOT;
    return 1;
}
LB_API int lb_drum_name(const uint8_t *blob, char *out, int cap)
{
    pc_drum_t q, was;
    uint32_t v, k;
    if (!out || cap < 1 || LB_CUT_DRUMS || !pc_drum_open(blob, &q))
        return 0;
    v = q.v, k = set.pslot[v];
    pc_drum_get(v, k, &was);
    memcpy(perc_xm(v, k), q.x, PX_N);
    lb_cp(out, pc_is_hit(v, q.x) && !q.brkname[0] ? "" : pp_now(v), cap);
    memcpy(perc_xm(v, k), was.x, PX_N);
    return (int)strlen(out);
}
LB_API uint32_t lb_drum_render(int v, const uint8_t *blob, float *lr, uint32_t frames)
{
    pc_drum_t q;
    uint32_t i, k, at = 0u, ms = 0u;
    if (LB_CUT_DRUMS || !pc_drum_open(blob, &q) || q.v != v || !lb_snap_ready())
        return 0;
    snap_take(lb_snapbuf);
    pc_alone();
    pc_drum_set(q.v, set.pslot[v], &q);
    changed();
    for (i = 0; i < 400u && (i < 12u || (pc_is_hit(q.v, q.x) && bh_key(q.v) && bh.key[v] != bh_key(q.v))); i++) {   /* (a hit out of a break: the bars read for it) */
        for (k = 0; k < 6u; k++)
            lb_ms(!k && !(i % 3u));
        lb_audio(pc_sink, APP_BLOCK);
    }
    perc_hit(q.v);
    while (at < frames) {
        uint32_t f = frames - at < 44u ? frames - at : 44u;
        lb_audio(lr + 2u * at, f);
        at += f;
        while ((uint64_t)ms * 441u < (uint64_t)at * 10u)
            lb_ms(++ms % 15u == 0u);
    }
    snap_put(lb_snapbuf);
    return frames;
}
