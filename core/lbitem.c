/* LOAF BREAKER VST (28 Dec 2026): two of an FM-1's saves side by side, piece by piece: which kicks, which patterns, whether anything else is not the
 * same. Asked of what was sent and what is read back after it (has it all?), of the FM-1 at the last exchange and now (what has moved there), of what
 * was sent and what would be now (what has moved here).
 *
 * Left out, for they move by themselves or are the machine's alone: how loud AUTO GAIN heard a kick (its notes), the breaks' PITCH (0 at each
 * start), the names of the player's own breaks (written at each SAVE, a restore never touches the breaks), the marks a SAVE writes, WHAT'S NEW seen, the
 * step its tutorial is at; and
 * what only one of the two has (a firmware's longer table: tried on the firmware itself, 40 saves put back and read again, both editions).
 * Included by lbcore.c after fm1sync.c; its scratch isn't handed over (lbtwin.c's holes). */
typedef struct {
    sy_kick_t k[KICK_MEMS];
    sy_pat_t p[NPAT_ALL];
} it_side_t;
static it_side_t it_pair[2];
static struct {                          /* (lbfm1.c's: a side's pieces on their way into the other's) */
    uint8_t b[SY_N][PLAT_STORE_MAX];
    int32_t n[SY_N];
    kx2_t kx, kx0;
    kfxm_t kf, kf0;
    sy_pat_t pat[NPAT_ALL];
} pz_[1];
#define pz pz_[0]
static uint32_t pz_apart(uint32_t obj, const uint8_t *a, const uint8_t *b, uint32_t n);   /* (lbfm1.c) */

static int it_load(const uint8_t *img, uint32_t n, it_side_t *o)   /* its kicks and patterns taken out into o, the rest left in sy_buf */
{
    static sy_kick_t none;
    sy_pat_t e;
    sy_kobjs_t k;
    uint32_t i;
    int r = sy_parse(img, n);
    if (r)
        return r;
    memset(o, 0, sizeof *o);
    if (sy_kobjs(1, &k)) {
        for (i = 0; i < KICK_MEMS; i++) {
            sy_kick_get(&k, i, &o->k[i]);
            o->k[i].k.volume = 0.0f;     /* (not the kick's: the mix's, the kick playing's stays with the rest) */
            o->k[i].ps.old[3] = o->k[i].ps.old[5] = 0u;
        }
        for (i = 0; i < KICK_MEMS; i++)
            sy_kick_put(&k, i, &none);
        for (i = 0; i < KICK_MEMS; i++)  /* (none's volume is the playing one's only where it plays) */
            if (i < KMEM_A)
                k.S->kmem[i].volume = 0.0f;
            else
                k.K2->kmem[i - KMEM_A].volume = 0.0f;
    }
    for (i = 0; i < NPAT_ALL; i++)
        sy_pat_get(1, i, &o->p[i]);
    sy_pat_blank(&e);
    e.has_dx = e.has_sc = e.has_pbp = 1u;
    for (i = 0; i < NPAT_ALL; i++)
        sy_pat_put(1, i, &e);
    if (k.S || (k.S = (settings_t *)sy_ob(1, OBJ_SETTINGS, sizeof(settings_t))) != 0)
        k.S->pitch = 0, k.S->bta_on = 0, k.S->mel_vol = 0, k.S->tut = 0,
        k.S->kslot = 0, k.S->pattern = 0, k.S->pgrp = 0;   /* (29 Dec 2026: the kick and the pattern in hand: looked at, not changed. A click on P2 said
                                          * TEMPO AND SETTINGS weren't the same; they still go across with the settings) */
    {                                    /* (30 Dec 2026) KICK KEYS' four banks: a save that hasn't them is one that has them as BASE, which the FM-1 makes
                                          * of it as it starts (kkb_fix) */
        kx2_fm1_t *x = (kx2_fm1_t *)sy_ob(1, OBJ_KX2, FM1_KX2_PX);
        if (x && x->kkb_tag != KKB_TAG) {
            x->kkb_tag = KKB_TAG, x->kkb_sel = 0u;
            for (i = 0; sy_len[sy_at(OBJ_KX2)] >= (int32_t)sizeof *x && i < KKB_N; i++) {
                memset(&x->kkb[i], 0, sizeof x->kkb[i]);
                kkb_base(&x->kkb[i]);    /* (its key 16, that save's own) */
                x->kkb[i].k16[0] = (uint8_t)(x->rsv[K16_RSV] == K16_TAG ? x->rsv[K16_RSV + 1u] & 15u : 0u);
                x->kkb[i].k16[1] = (uint8_t)(x->rsv[K16_RSV] == K16_TAG && x->rsv[K16_RSV + 2u] <= 24u ? x->rsv[K16_RSV + 2u] : 12u);
            }
        }
    }
    {                                    /* (30 Dec 2026) a save of 1.0.1: its drops have no EFFECT, no choice by chance, which isn't nothing said of them */
        const int d = sy_at(OBJ_DX);
        dx_t *x = (dx_t *)(void *)sy_buf[d];
        steps_t *s = (steps_t *)(void *)sy_ob(1, OBJ_STEP, sizeof(steps_t));
        settings_t *S = (settings_t *)(void *)sy_ob(1, OBJ_SETTINGS, sizeof(settings_t));
        if (sy_len[d] >= (int32_t)offsetof(dx_t, dp) && sy_len[d] < (int32_t)sizeof(dx_t))
            memset(sy_buf[d] + sy_len[d], 0, sizeof(dx_t) - (uint32_t)sy_len[d]), sy_len[d] = (int32_t)sizeof(dx_t);
        for (i = 0; sy_len[d] >= (int32_t)sizeof(dx_t) && i <= NDROPS; i++)   /* (what came last, what was drawn: they move as it plays) */
            memset(x->rt[i].last, 0, sizeof x->rt[i].last), memset(x->rt[i].dv, 0, sizeof x->rt[i].dv);
        if (s && S && s->dtag == DM_TAG) {   /* (the DROP in hand: looked at, or come by chance, not changed) */
            static uint8_t was[1][sizeof(settings_t)];
            memcpy(was[0], &set, sizeof set);
            memcpy(&set, S, sizeof set);
            dm_put(s->dm[s->dsel % NDROPS]);
            s->dsel = 0u;
            dm_get(s->dm[0]);
            memcpy(S, &set, sizeof set);
            memcpy(&set, was[0], sizeof set);
        }
    }
    {
        uint8_t *b = sy_ob(1, OBJ_KLAB, sizeof(klab_obj_t) + offsetof(set2_t, ltok) + 1u);   /* (29 Dec 2026: shorter on 0.9.137 and before; asked whole,
                                          * its marks and its breaks' names stayed in: "its settings" were never the same. What is after its end isn't compared) */
        set2_t *s2 = b ? (set2_t *)(b + sizeof(klab_obj_t)) : 0;
        if (s2 && s2->magic == S2_MAGIC) {
            s2->un_tag = s2->un_base = s2->un_n = 0u;
            memset(s2->uname, 0, sizeof s2->uname);
            memset(s2->ltok, 0, sizeof s2->ltok);
            s2->lgrp = s2->news = 0u;
            s2->chp = 0u;                /* (its marks, and the chain in hand on the wheel) */
            if (!(s2->pl_off & 4u))      /* (LINK PATTERN: the BRK SEQ in hand is the pattern's in hand, told with it; FREE: a choice) */
                s2->pl_cur = 0u, s2->pl_off &= (uint8_t)~2u;
        }
    }
    return 0;
}
/* what differs between the backups a and b (o): 0 done, 1 one of them isn't a backup, 2 damaged */
int lb_fm1_diff(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, lb_diff_t *o)
{
    uint32_t i;
    int r;
    memset(o, 0, sizeof *o);
    if ((r = it_load(a, na, &it_pair[0])) != 0)
        return r;
    memcpy(sy_vbuf, sy_buf, sizeof sy_vbuf);
    memcpy(sy_vlen, sy_len, sizeof sy_vlen);
    if ((r = it_load(b, nb, &it_pair[1])) != 0)
        return r;
    for (i = 0; i < KICK_MEMS; i++)
        if (memcmp(&it_pair[0].k[i], &it_pair[1].k[i], sizeof it_pair[0].k[i]))
            o->kick |= 1u << i;
    for (i = 0; i < NPAT_ALL; i++) {
        sy_pat_t *p = &it_pair[0].p[i], *q = &it_pair[1].p[i];
        if (!p->has_dx || !q->has_dx)    /* (what one of the two firmwares doesn't keep) */
            memset(p->dx, 0, sizeof p->dx), memset(q->dx, 0, sizeof q->dx);
        if (!p->has_sc || !q->has_sc)
            p->sck = q->sck = p->scb = q->scb = 0u;
        if (!p->has_pbp || !q->has_pbp)
            p->pbp = q->pbp = 0u;
        p->has_dx = q->has_dx = p->has_sc = q->has_sc = p->has_pbp = q->has_pbp = 0u;
        if (memcmp(p, q, sizeof *p))
            o->pat[i >> 5] |= 1u << (i & 31u);
    }
    for (i = 0; i < SY_N; i++) {
        int32_t n = sy_len[i] < sy_vlen[i] ? sy_len[i] : sy_vlen[i];
        if (n > 0 && memcmp(sy_buf[i], sy_vbuf[i], (size_t)n))
            o->rest |= pz_apart(SY_OBJS[i], sy_buf[i], sy_vbuf[i], (uint32_t)n);
    }
    return 0;
}
