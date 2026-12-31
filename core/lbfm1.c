/* A real FM-1 beside the plugin (28 Dec 2026): see lbcore.h, its last chapter. Compiled with the firmware (lbcore.c includes it last). */
#define X_RUNS 256
static lb_xrun_t x_run[X_RUNS];
static uint16_t x_run_n;
static uint8_t x_run_lost;
static void x_ran(int knob, int d)       /* (one detent, or an effect's wheel: lb_x_turn1's) */
{
    lb_xrun_t *r = x_run_n ? &x_run[x_run_n - 1u] : 0;
    /* (said as a message of the FM-1's Studio can: the band in hand is its page's K4's to choose, a band of MID TYPE is a knob of its page) */
    if (knob >= 0 && knob < 4 && (x_fix >> knob & 1))
        return;
    if (x_ad_now.kind == 1u && x_mty())
        x_ad_now.c = 0u, knob = x_band - 1;
    else if (x_ad_now.kind == 1u && x_bands(x_ad_now) && pg_part() != KD_MTY) {
        if (knob == 3)
            return;
        x_ad_now.c = (uint8_t)(1u + (pg_part() == KD_MID ? me_band & 3u : kq_b[pg_part() == KD_EQ]));
    } else if (x_fx())
        x_ad_now.c = ui.fx_page;
    if (r && r->knob == knob && r->kick == (uint8_t)(ks_now() + 1u) && !memcmp(&r->ad, &x_ad_now, sizeof r->ad) && (r->n > 0) == (d > 0) && r->n > -9999 && r->n < 9999) {
        r->n = (int16_t)(r->n + d);
        return;
    }
    if (x_run_n >= X_RUNS) {
        x_run_lost = 1u;
        return;
    }
    r = &x_run[x_run_n++];
    r->ad = x_ad_now, r->knob = (int8_t)knob, r->kick = (uint8_t)(ks_now() + 1u), r->n = (int16_t)d;
}
LB_API int lb_x_runs(lb_xrun_t *out, int max, int *lost)
{
    int n = x_run_n < max ? x_run_n : max;
    if (lost)
        *lost = x_run_lost || n < x_run_n;
    memcpy(out, x_run, sizeof *out * (size_t)n);
    x_run_n = 0u;
    x_run_lost = 0u;
    return n;
}
/* (28 Dec 2026) the last 16th begun in what the engine has made: its number since PLAY, and how many of the frames handed out since are behind it (less than
 * 0: it is in the block being handed out, still to come). Two cores put in step to the frame */
LB_API int lb_step_at(uint32_t *step, int *ago)
{
    uint16_t off[8];
    uint8_t idx[8];
    uint32_t n = lb_blk_at <= APP_BLOCK && rf_booted ? brk_step_events(off, idx, 8u) : 0u;
    if (!n || !playing_now())
        return 0;
    *step = brk_play_n();
    *ago = (int)lb_blk_at - (int)off[n - 1u];
    return 1;
}
LB_API uint32_t lb_fm1_says(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    hsx_n = 0u;
    if (!app_sysex(in, n) || hsx_n > cap)
        return 0;
    memcpy(out, hsx_out, hsx_n);
    return hsx_n;
}

/* ---- the rest of a save, its kicks and patterns aside, in the pieces a player knows (28 Dec 2026): each can go across alone (lb_pick_t's
 * LB_PICK_PIECE) and is told alone (lb_fm1_diff's rest). A row: whose the bytes are; the first that says so; anything else of the settings, the steps, the
 * patterns' object and set2: the SETTINGS'. PZ_OWN: a kick's, a pattern's (they go as themselves), or the machine's own mark, never taken across ---- */
enum { PZ_SET = LB_PIECE_SETTINGS, PZ_MIX, PZ_DRUM, PZ_BREAK, PZ_BSEQ, PZ_CHAIN, PZ_DROP, PZ_KEYS, PZ_OWN = 255 };
#define PZ_KINDS ((1u << LB_PIECES) - 1u)
typedef struct { uint16_t at, n; uint8_t of; } pz_row_t;
#define PZ_R(t, a, z, of) {(uint16_t)offsetof(t, a), (uint16_t)(offsetof(t, z) + sizeof(((t *)0)->z) - offsetof(t, a)), of}
#define PZ_S2(a, z, of) {(uint16_t)(sizeof(klab_obj_t) + offsetof(set2_t, a)), (uint16_t)(offsetof(set2_t, z) + sizeof(((set2_t *)0)->z) - offsetof(set2_t, a)), of}
static const pz_row_t PZ_SETTINGS[] = {
    PZ_R(settings_t, magic, magic, PZ_OWN), PZ_R(settings_t, pitch, pitch, PZ_OWN), PZ_R(settings_t, bta_on, bta_on, PZ_OWN),
    PZ_R(settings_t, mel_vol, mel_vol, PZ_OWN), PZ_R(settings_t, tut, tut, PZ_OWN), PZ_R(settings_t, kick.volume, kick.volume, PZ_MIX),
    PZ_R(settings_t, kick, kick, PZ_OWN), PZ_R(settings_t, kmem, kmem, PZ_OWN), PZ_R(settings_t, ksyn, ksmem, PZ_OWN), PZ_R(settings_t, kbass, kbass, PZ_OWN),
    PZ_R(settings_t, kfx, kmbc, PZ_OWN), PZ_R(settings_t, keq, keq, PZ_OWN), PZ_R(settings_t, selk_asg, selk_asg2, PZ_OWN), PZ_R(settings_t, csub, kmorph_to, PZ_OWN),
    PZ_R(settings_t, selk_hi, selk_hi, PZ_OWN), PZ_R(settings_t, kslot, kslot, PZ_OWN), PZ_R(settings_t, pgrp, pgrp, PZ_OWN),
    PZ_R(settings_t, fx, fx, PZ_MIX), PZ_R(settings_t, brk_level, drums_chain, PZ_MIX), PZ_R(settings_t, click_gone, click_gone, PZ_MIX),
    PZ_R(settings_t, mbc, fxx, PZ_MIX), PZ_R(settings_t, kick_dj, kick_dj, PZ_MIX), PZ_R(settings_t, duck, duck, PZ_MIX), PZ_R(settings_t, comp, comp, PZ_MIX),
    PZ_R(settings_t, duck_att, max_out, PZ_MIX),
    PZ_R(settings_t, perc, perc, PZ_DRUM), PZ_R(settings_t, pmore, pslot, PZ_DRUM), PZ_R(settings_t, pmem, pmem, PZ_DRUM), PZ_R(settings_t, smem, smem, PZ_DRUM),
    PZ_R(settings_t, pxv, pxv, PZ_DRUM),
    PZ_R(settings_t, gen, gen, PZ_BREAK), PZ_R(settings_t, brk, brk, PZ_BREAK), PZ_R(settings_t, pitch_keep, snap, PZ_BREAK), PZ_R(settings_t, keys, slx, PZ_BREAK),
    PZ_R(settings_t, drop_brk, drop_brk, PZ_DROP), PZ_R(settings_t, drop_bars, drop_crash, PZ_DROP), PZ_R(settings_t, drop_style, drop_gap, PZ_DROP),
    PZ_R(settings_t, drop_accel, drop_accel, PZ_DROP), PZ_R(settings_t, drop_kick, drop_kick, PZ_DROP),
    PZ_R(settings_t, pads, pads, PZ_KEYS), PZ_R(settings_t, ovl_amt, ovl_rsv, PZ_KEYS), PZ_R(settings_t, half_mt_off, ovl_pad, PZ_KEYS),
    PZ_R(settings_t, vinyl, vinyl, PZ_KEYS), PZ_R(settings_t, bkeys, bkeys, PZ_KEYS), PZ_R(settings_t, fill_cfg, fill_cfg, PZ_KEYS), {0, 0, PZ_SET}};
static const pz_row_t PZ_PAT[] = {PZ_R(pats_t, magic, p, PZ_OWN), PZ_R(pats_t, kn, hits, PZ_OWN), PZ_R(pats_t, mem, kfm_rsv, PZ_MIX), {0, 0, PZ_SET}};
static const pz_row_t PZ_STEP[] = {PZ_R(steps_t, magic, b, PZ_OWN), PZ_R(steps_t, kx, kx, PZ_OWN), PZ_R(steps_t, kxh, kxh, PZ_OWN), PZ_R(steps_t, kpre, kpre, PZ_KEYS),
                                   PZ_R(steps_t, dm, dtag, PZ_DROP), {0, 0, PZ_SET}};
static const pz_row_t PZ_KLAB[] = {
    {0, (uint16_t)sizeof(klab_obj_t), PZ_OWN}, PZ_S2(magic, skxm, PZ_OWN), PZ_S2(kwr, kps, PZ_OWN), PZ_S2(ltok, lgrp, PZ_OWN), PZ_S2(pbp, pbp, PZ_OWN),
    PZ_S2(un_tag, uname, PZ_OWN), PZ_S2(news, news, PZ_OWN), PZ_S2(hk4, hk4, PZ_KEYS), PZ_S2(oct, oct, PZ_KEYS), PZ_S2(kil_link, kil_link, PZ_KEYS), PZ_S2(nte, nte, PZ_KEYS),
    PZ_S2(ch, ch, PZ_BREAK), PZ_S2(bc, bc, PZ_BREAK), PZ_S2(bft, freso, PZ_MIX), PZ_S2(ptest, ptest, PZ_MIX), PZ_S2(space, space, PZ_MIX),
    PZ_S2(ohd, ohl, PZ_DRUM), PZ_S2(slab, cl_style, PZ_DRUM), PZ_S2(pl, plx, PZ_BSEQ), PZ_S2(plpk, plpk, PZ_BSEQ), PZ_S2(chn, chn_off, PZ_CHAIN),
    PZ_S2(chp, chp, PZ_CHAIN), {0, 0, PZ_SET}};
#if LB_KM2
static const pz_row_t PZ_DX[] = {PZ_R(dx_t, air, mofn, PZ_KEYS),
                                 PZ_R(dx_t, dp, rt, PZ_DROP),
                                 {0, 0, PZ_OWN}};
#endif
#define PZ_KX2(t) PZ_R(t, selk, rsv, PZ_KEYS), PZ_R(t, sp_tag, ch_sw, PZ_BREAK), PZ_R(t, selrec, selrec, PZ_KEYS), PZ_R(t, px_rsv, px_rsv, PZ_KEYS), PZ_R(t, kkb_tag, kkb, PZ_KEYS)
static const pz_row_t PZ_KX2F[] = {PZ_KX2(kx2_fm1_t), {offsetof(kx2_fm1_t, wk[FM1_WK_NB]), 2u * BRK_KEYS, PZ_KEYS},   /* (EFFECTS 2's settings in that row) */
                                   PZ_R(kx2_fm1_t, wk, wks, PZ_BREAK), {0, 0, PZ_OWN}};   /* (the FM-1's own layouts, whole) */
static const pz_row_t PZ_KFXMF[] = {PZ_R(kfxm_t, bchn, bchn, PZ_CHAIN), {KFXM_SPL, FM1_KFXM_WV - KFXM_SPL, PZ_BREAK},
                                    {FM1_KFXM_SC + 2u * NPAT_ALL, sizeof kfxm.cth, PZ_CHAIN}, {FM1_KFXM_MY, FM1_KFXM_BLK - FM1_KFXM_MY, PZ_KEYS}, {0, 0, PZ_OWN}};
static const pz_row_t PZ_KX2V[] = {PZ_R(kx2_t, selk, rsv, PZ_KEYS), PZ_R(kx2_t, ch_tag, ch_sw, PZ_BREAK), PZ_R(kx2_t, selrec, selrec, PZ_KEYS),   /* (the VST's: the splits */
                                   PZ_R(kx2_t, px_rsv, px_rsv, PZ_KEYS), PZ_R(kx2_t, kkb_tag, kkb, PZ_KEYS), {0, 0, PZ_OWN}};                    /* break by break) */
static const pz_row_t PZ_KFXMV[] = {PZ_R(kfxm_t, bchn, bchn, PZ_CHAIN), PZ_R(kfxm_t, spc, spc, PZ_BREAK), PZ_R(kfxm_t, cth, cth, PZ_CHAIN), PZ_R(kfxm_t, myk, myk, PZ_KEYS),
                                    PZ_R(kfxm_t, bk4, o2k, PZ_KEYS), PZ_R(kfxm_t, rtb, rtd, PZ_DROP), {0, 0, PZ_OWN}};

static uint32_t pz_of(const pz_row_t *r, uint32_t at)
{
    while (r->n && (at < r->at || at >= (uint32_t)r->at + r->n))
        r++;
    return r->of;
}
static const pz_row_t *pz_rows(uint32_t obj)   /* (0: all of it kicks' and patterns') */
{
    return obj == OBJ_SETTINGS ? PZ_SETTINGS : obj == OBJ_PAT ? PZ_PAT : obj == OBJ_STEP ? PZ_STEP : obj == OBJ_KLAB ? PZ_KLAB :
#if LB_KM2
           obj == OBJ_DX ? PZ_DX :
#endif
           obj == OBJ_KX2 ? PZ_KX2F : obj == OBJ_KFXM ? PZ_KFXMF : 0;
}
static uint32_t pz_apart(uint32_t obj, const uint8_t *a, const uint8_t *b, uint32_t n)   /* the pieces that differ (it_load's: no kicks, no patterns) */
{
    const pz_row_t *r = pz_rows(obj);
    uint32_t i, m = 0, k;
    for (i = 0; i < n; i++)
        if (a[i] != b[i]) {
            k = r ? pz_of(r, i) : PZ_OWN;
            m |= 1u << (k == PZ_OWN ? PZ_SET : k);   /* (whatever it is, never kept quiet) */
        }
    return m;
}
static uint32_t pz_put(const pz_row_t *r, uint8_t *a, const uint8_t *b, uint32_t n, uint32_t mask)   /* b's bytes of these pieces into a: up to where one was set */
{
    uint32_t i, k, z = 0;
    for (i = 0; i < n; i++) {
        k = pz_of(r, i);
        if (k != PZ_OWN && mask >> k & 1u) {
            a[i] = b[i];
            if (b[i])
                z = i + 1u;
        }
    }
    return z;
}
/* pz.b's pieces into one side (fm1: sy_buf, an FM-1's image, pz.b another's; else the VST's, pz.b, pz.kx, pz.kf the FM-1's as the VST numbers its breaks) */
static int pz_into(int fm1, uint32_t mask)
{
    static sy_kick_t c[2];
    sy_kobjs_t k;
    uint32_t i, v, j, was, now, chp = 0;
    set2_t *s2;
    if (!sy_kobjs(fm1, &k) || !k.S2 || pz.n[sy_at(OBJ_SETTINGS)] < (int32_t)sizeof(settings_t))
        return 0;
    s2 = k.S2, chp = s2->chp;
    if (mask >> PZ_SET & 1u) {           /* (which kick, which pattern plays: each at its place on both sides of the change) */
        const settings_t *q = (const settings_t *)pz.b[sy_at(OBJ_SETTINGS)];
        was = k.S->kslot % KICK_MEMS, now = q->kslot % KICK_MEMS;
        if (was != now) {
            memset(c, 0, sizeof c);
            sy_kick_get(&k, was, &c[0]), sy_kick_get(&k, now, &c[1]);
            k.S->kslot = (uint8_t)now;
            sy_kick_put(&k, was, &c[0]), sy_kick_put(&k, now, &c[1]);
        }
        if (k.S->pgrp != q->pgrp) {
            for (i = 0; i < NPAT_ALL; i++)
                sy_pat_get(fm1, i, &pz.pat[i]), pz.pat[i].has_sc = 0u;   /* (its own BREAK, that side's number: not translated again) */
            k.S->pgrp = q->pgrp;
            for (i = 0; i < NPAT_ALL; i++)
                sy_pat_put(fm1, i, &pz.pat[i]);
        }
    }
    for (i = 0; i < SY_N; i++) {
        const pz_row_t *r = pz_rows(SY_OBJS[i]);
        uint8_t *a = fm1 ? sy_buf[i] : sy_vbuf[i];
        int32_t *an = fm1 ? &sy_len[i] : &sy_vlen[i];
        uint32_t z, n = (uint32_t)(pz.n[i] > 0 ? pz.n[i] : 0);
        if (SY_OBJS[i] == OBJ_KX2 && n < sizeof(kx2_fm1_t) && n > offsetof(kx2_fm1_t, kkb_tag))
            n = offsetof(kx2_fm1_t, kkb_tag);   /* (30 Dec 2026: a save cut before KICK KEYS' banks says nothing of them: this side's stay) */
        if (SY_OBJS[i] == OBJ_DX && n < sizeof(dx_t) && n >= offsetof(dx_t, dp))   /* (30 Dec 2026: drops of 1.0.1 have no EFFECT, no choice by chance: this side's go) */
            memset(pz.b[i] + n, 0, sizeof(dx_t) - n), n = sizeof(dx_t);
        if (!r || !n || *an <= 0 || (!fm1 && (SY_OBJS[i] == OBJ_KX2 || SY_OBJS[i] == OBJ_KFXM)))
            continue;
        if ((uint32_t)*an < n)
            memset(a + *an, 0, n - (uint32_t)*an);
        z = pz_put(r, a, pz.b[i], n, mask);
        if (z > (uint32_t)*an) {         /* (a firmware before it, or nothing of it set there: its object as long as the other's) */
            if (SY_OBJS[i] == OBJ_KX2 && *an < (int32_t)FM1_KX2_PX)
                ((kx2_fm1_t *)a)->px_tag = PX_TAG;
#if LB_KM2
            if (SY_OBJS[i] == OBJ_DX)
                ((dx_t *)a)->tag = K2_TAG;
#endif
            *an = (int32_t)n;
        }
    }
    s2->chp = (uint8_t)((chp & 0xF0u) | (s2->chp & 0x0Fu));
    if (fm1)
        return 1;
    pz_put(PZ_KX2V, (uint8_t *)&kx2, (const uint8_t *)&pz.kx, sizeof kx2, mask);
    pz_put(PZ_KFXMV, (uint8_t *)&kfxm, (const uint8_t *)&pz.kf, sizeof kfxm, mask);
    for (v = 0; v < WK_NB && mask >> PZ_BREAK & 1u; v++)   /* (the breaks the FM-1 has; the others keep here what they have) */
        if (sy_vf(v) >= 0 && sy_vf(v) < (int32_t)FM1_WK_NB) {
            kx2.sp[v] = pz.kx.sp[v];
            for (j = 0; j < BRK_KEYS; j++)
                kx2.wk[v][j] = pz.kx.wk[v][j], kx2.wks[v][j] = pz.kx.wks[v][j];
            kfxm.spg[v] = pz.kf.spg[v], kfxm.spd[v] = pz.kf.spd[v], kfxm.spl[v] = pz.kf.spl[v];
        }
    if (mask >> PZ_KEYS & 1u)
        memcpy(kx2.wk[WK_SPLIT], pz.kx.wk[WK_SPLIT], sizeof kx2.wk[WK_SPLIT]);
    v = (uint32_t)sy_at(OBJ_KFXM);       /* (saved from its object: lb_fm1_take) */
    if (sy_vlen[v] > 0)
        memcpy(sy_vbuf[v], &kfxm, (size_t)sy_vlen[v] < sizeof kfxm ? (size_t)sy_vlen[v] : sizeof kfxm);
    return 1;
}
static void pz_keep(void) { memcpy(pz.b, sy_buf, sizeof pz.b), memcpy(pz.n, sy_len, sizeof pz.n); }
static uint32_t pz_mask(const lb_pick_t *p, int np)
{
    uint32_t m = 0;
    while (np-- > 0)
        if (p[np].kind == LB_PICK_PIECE && p[np].from < LB_PIECES)
            m |= 1u << p[np].from;
    return m;
}
static void pz_said(uint32_t mask)       /* (the breaks these pieces name, the VST's: which play in their place on the FM-1; sy_vbuf the VST's) */
{
    const settings_t *S = (const settings_t *)sy_ob(0, OBJ_SETTINGS, sizeof(settings_t));
    const steps_t *T = (const steps_t *)sy_ob(0, OBJ_STEP, offsetof(steps_t, dtag));
    uint32_t i;
    if (S && mask >> PZ_BREAK & 1u)
        sy_to_fm1(S->brk);
    if (S && mask >> PZ_DROP & 1u && sy_dbrk(S->drop_brk))
        sy_to_fm1(S->drop_brk - 1u);
    for (i = 0; T && i < NDROPS && mask >> PZ_DROP & 1u; i++)
        if (sy_dbrk(T->dm[i][2]))
            sy_to_fm1(T->dm[i][2] - 1u);
    {                                    /* (those that may come in a drop) */
        const dx_t *D = (const dx_t *)(const void *)sy_ob(0, OBJ_DX, sizeof(dx_t));
        uint32_t j;
        for (i = 0; D && i < NDROPS && mask >> PZ_DROP & 1u; i++)
            for (j = 0; j < sizeof kfxm.rtb; j++)
                if (D->rt[i].m[RT_BRK] >> (j + 2u) & 1u && kfxm.rtb[j])
                    sy_to_fm1(kfxm.rtb[j] - 1u);
    }
#if LB_BHIT
    for (i = 0; S && i < 2u * PERC_MEMS && mask >> PZ_DRUM & 1u; i++) {
        const uint8_t *x = (const uint8_t *)S->smem + i * PX_N;
        if (x[PX_RSV] == PX_HIT && x[PX_DTIME])
            sy_to_fm1(x[PX_DTIME] - 1u);
    }
#endif
    sy_say(" ");
    sy_report_export();
}
static void pz_take(uint32_t mask)       /* (sy_buf the FM-1's, sy_vbuf the VST's: these pieces into the VST's; sy_buf not the FM-1's any more) */
{
    uint32_t ss = (uint32_t)sy_at(OBJ_SETTINGS), st = (uint32_t)sy_at(OBJ_STEP), ps = (uint32_t)sy_at(OBJ_PAT), x = (uint32_t)sy_at(OBJ_KX2), f = (uint32_t)sy_at(OBJ_KFXM);
    pz.kx0 = kx2, pz.kf0 = kfxm;
    if (sy_len[ss] > (int32_t)(offsetof(settings_t, keys) + sizeof set.keys))
        sy_keys_now((const settings_t *)sy_buf[ss]);
    sy_settings(sy_buf[ss], (uint32_t)sy_len[ss], 1);
    sy_steps(sy_buf[st], (uint32_t)sy_len[st], sy_buf[ps], (uint32_t)sy_len[ps], 1);
    sy_dx(sy_buf[sy_at(OBJ_DX)], sy_len[sy_at(OBJ_DX)], 1, 1);
    sy_kx2_from_fm1((const kx2_fm1_t *)sy_buf[x], (uint32_t)sy_len[x]);
    if (sy_len[f] >= (int32_t)FM1_KFXM_WV)
        sy_kfxm_from_fm1(sy_buf[f], (uint32_t)sy_len[f]);
    else {                               /* (before the splits: its chains alone) */
        memset(&kfxm, 0, sizeof kfxm);
        memcpy(&kfxm, sy_buf[f], (uint32_t)(sy_len[f] > 0 ? sy_len[f] : 0));
        if (!kfxm.rtd)
            sy_boxes();
    }
    pz.kx = kx2, pz.kf = kfxm;
    kx2 = pz.kx0, kfxm = pz.kf0;
    pz_keep();
    pz_into(0, mask);
}
/* the FM-1's backup `a` with these pieces (a bit each) as `b` has them, both of the same FM-1: its length, 0 failed */
uint32_t lb_fm1_mix(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, uint32_t mask, uint8_t *out, uint32_t cap)
{
    if (sy_parse(b, nb))
        return 0;
    pz_keep();
    if (sy_parse(a, na) || !pz_into(1, mask & PZ_KINDS))
        return 0;
    return sy_build(out, cap);
}

/* ---- RESET (28 Dec 2026): the page's own code (ui/reset.c), without the page: no five detents, the window has asked ---- */
LB_API int lb_reset(int what)
{
    if (what < 0 || what >= (int)NRST || what == (int)RST_WIPE || !rst_has((uint32_t)what))
        return 0;
    if (what == (int)RST_ALL)
        reset_all();
    else
        reset_do((uint32_t)what);
    pg_load();                           /* (as rst_confirm: every page told) */
    return 1;
}
