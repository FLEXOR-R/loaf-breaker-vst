/* LOAF BREAKER VST: the VST <-> FM-1 translation (FLEXOR, 24 Nov 2026: "envoyer ce que j'ai fait sur le VST sur la
 * machine, un système de traduction et de synchronisation"). Included by lbcore.c after the app (it sees its types).
 * The FM-1's backup image (fm1-base backup.c's format, app.h APP_BACKUP_*: magic LBRK, the objects in order) made
 * from the VST's saved objects, and the other way. What differs between the two:
 *   - the breaks: the VST's bank is every break of the library (LB_BIG), the FM-1's its eight; a break is the same
 *     break by its name; one the FM-1 does not have goes to the FM-1's of the nearest tempo (reported), the FM-1's
 *     own breaks (after its bank) to the VST's first. Every field holding a break number is translated: set.brk,
 *     set.drop_brk, each DROP's (steps.dm[d][2]), each track item's (steps.tb, pattern items), each split's B
 *   - kx2 (the per-break white keys and splits, OBJ_KX2): 24 breaks on the FM-1, 192 on the VST (128 until 15 Dec 2026), saved over four objects
 * Everything else is the same bytes on both. */
#define FM1_WK_NB 24u
typedef struct {                         /* app.c's kx2_t as the FM-1 has it (no LB_BIG) */
    uint32_t magic;
    kick_x2_t m[KICK_MEMS];
    uint8_t selk[11];
    uint8_t rsv[53];
    uint8_t sp_tag, split, split_b, split_bars;
    uint8_t sp[FM1_WK_NB];
    uint8_t ch_tag, chaos[4];
    uint8_t ch_sw;
    uint8_t rsv4[14];
    uint8_t selrec;
    uint8_t rsv3;
    uint16_t wk[FM1_WK_NB + 1u][BRK_KEYS];
    uint16_t wks[FM1_WK_NB][BRK_KEYS];
    uint8_t px_tag, px_rsv[3];           /* (0.9.82: each kick's PRE EQ and SUB SPLIT, PX_TAG; an older FM-1's without) */
    kick_px_t px[KICK_MEMS];
    uint8_t kkb_tag, kkb_sel, kkb_rsv[2];   /* (18 Dec 2026: KICK KEYS' four banks, KKB_TAG; an older FM-1's without) */
    kk_bank_t kkb[KKB_N];
} kx2_fm1_t;
#define FM1_KX2_PX ((offsetof(kx2_fm1_t, kkb_tag) + 3u) & ~(size_t)3u)   /* (0.9.82's object: no banks of KICK KEYS) */
#define FM1_KX2_OLD offsetof(kx2_fm1_t, px_tag)   /* (0.9.71-0.9.81's object: an FM-1 still on one refuses a longer) */
_Static_assert(offsetof(kx2_fm1_t, sp) == offsetof(kx2_t, sp), "kx2's head as the FM-1's");
_Static_assert(sizeof(kx2_fm1_t) == 2312u, "kx2 as long as the FM-1's");
_Static_assert(sizeof(kx2_fm1_t) <= PLAT_STORE_MAX, "the FM-1's kx2 is one object");

static uint32_t sy_crc(const uint8_t *p, uint32_t n, uint32_t c)
{
    uint32_t k;
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
static void sy_w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void sy_w32(uint8_t *p, uint32_t v) { sy_w16(p, v); sy_w16(p + 2, v >> 16); }
static uint32_t sy_r16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t sy_r32(const uint8_t *p) { return sy_r16(p) | sy_r16(p + 2) << 16; }

/* an FM-1 backup's objects, in its order */
static const uint16_t SY_OBJS[] = APP_BACKUP_OBJS;
#define SY_N (sizeof SY_OBJS / sizeof SY_OBJS[0])
static uint8_t sy_buf[SY_N][PLAT_STORE_MAX];
static int32_t sy_len[SY_N];
static int sy_at(uint32_t obj)
{
    uint32_t i;
    for (i = 0; i < SY_N; i++)
        if (SY_OBJS[i] == obj)
            return (int)i;
    return -1;
}

/* the two banks: the FM-1's (built in, CH_BANK) and the VST's (the file), and each break's place in the other */
/* (24 Dec 2026, firmware 0.9.138) an FM-1's numbers: its bank's first FM1_FIRST, the player's own breaks, then what the bank has got
 * since, the sixth (app.c BK_FIRST): which is which is read in its save (sy_who) */
#define FM1_FIRST 5u
#define SY_FIRST (sy_black ? 6u : FM1_FIRST)   /* (28 Dec 2026) the FM-1's bank up to the player's own: a CUSTOM's is whole before them */
static uint8_t sy_black;                 /* (LB_BIGX, FLEXOR's own plugin) the FM-1 is on the CUSTOM BLACK, read in its save: its own breaks'
                                          * first number is 6, or 7 before 26 Dec 2026; everybody's is 5 */
static uint32_t sy_nf, sy_nv;
static uint8_t sy_six;                   /* (its bank goes on after the player's own: set2's UN_SIX) */
static uint32_t sy_unb, sy_unn;          /* (4 Dec 2026) the FM-1's own breaks named in its save (set2.un_*): the first's
                                          * number, how many, each one's VST break (0xFF: not in the VST's bank) */
static uint8_t sy_unv[8], sy_named;      /* (sy_named: the save says which they are, or that there are none) */
static char sy_unm[8][13];
static uint8_t sy_v2f[BANK_NSLOTS], sy_f2v[BANK_NSLOTS];
static uint8_t sy_used[BANK_NSLOTS];     /* (the VST's breaks a translation used: their approximations reported) */
static char *sy_rep;
static uint32_t sy_repn;
static void sy_say(const char *t)
{
    uint32_t n = (uint32_t)strlen(sy_rep);
    while (*t && n + 1u < sy_repn)
        sy_rep[n++] = *t++;
    sy_rep[n] = 0;
}
static const bank_slot_t *sy_fslot(uint32_t i)
{
#if LB_BIGX                              /* (the CUSTOM BLACK's six, breaks/CUSTOM.txt: a break is found by its name) */
    static const bank_slot_t BK[6] = {{.name = "BANGPHS 155", .bpm_x100 = 15500u}, {.name = "TOAFIRE 160", .bpm_x100 = 16000u},
                                      {.name = "PANTHER 170", .bpm_x100 = 17000u}, {.name = {'T','O','A','S','L','E','E','P','1','7','5'}, .bpm_x100 = 17500u},
                                      {.name = "TOASPC 175", .bpm_x100 = 17500u}, {.name = "POLYCHR 190", .bpm_x100 = 19000u}};
    if (sy_black)
        return i < 6u ? &BK[i] : 0;
#endif
    return bank_check(CH_BANK, CH_BANK_SIZE, i);
}
static const bank_slot_t *sy_vslot(uint32_t i) { return bank_check(BANK_PTR, BANK_LEN, i); }
static int sy_same(const bank_slot_t *a, const bank_slot_t *b) { return !strncmp(a->name, b->name, sizeof a->name); }
static void sy_maps(void)
{
    uint32_t i, j, best;
    for (sy_nf = 0; sy_nf < (sy_six || sy_black ? BANK_SLOTS : FM1_FIRST) && sy_fslot(sy_nf); sy_nf++)
        ;
    for (sy_nv = 0; sy_nv < BANK_NSLOTS && sy_vslot(sy_nv); sy_nv++)
        ;
    for (i = 0; i < sy_nv; i++) {        /* the VST's break i on the FM-1: the same name, else the nearest tempo */
        const bank_slot_t *v = sy_vslot(i);
        int32_t d, bd = 0x7FFFFFFF;
        best = 0;
        for (j = 0; j < sy_nf; j++) {
            const bank_slot_t *f = sy_fslot(j);
            d = (int32_t)f->bpm_x100 - (int32_t)v->bpm_x100;
            d = (sy_same(f, v) ? -1 : d < 0 ? -d : d);
            if (d < bd) {
                bd = d;
                best = j;
            }
        }
        sy_v2f[i] = (uint8_t)best;
    }
    for (j = 0; j < sy_nf; j++) {        /* the FM-1's break j in the VST: the same name, else the nearest tempo */
        const bank_slot_t *f = sy_fslot(j);
        int32_t d, bd = 0x7FFFFFFF;
        best = 0;
        for (i = 0; i < sy_nv; i++) {
            const bank_slot_t *v = sy_vslot(i);
            d = (int32_t)v->bpm_x100 - (int32_t)f->bpm_x100;
            d = (sy_same(f, v) ? -1 : d < 0 ? -d : d);
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
        sy_f2v[j] = (uint8_t)best;
    }
    memset(sy_used, 0, sizeof sy_used);
}
static uint32_t sy_fno(uint32_t j) { return j < SY_FIRST ? j : j + sy_unn; }   /* (its bank's break j: its number) */
static uint32_t sy_to_fm1(uint32_t v)    /* a break's number, the VST's to the FM-1's */
{
    uint32_t i;
    if (v >= sy_nv)
        return 0;
    for (i = 0; i < sy_unn && !sy_same(sy_vslot(v), sy_fslot(sy_v2f[v])); i++)
        if (sy_unv[i] == v)              /* (not its bank's: one of the player's own, by its name) */
            return sy_unb + i;
    sy_used[v] = 1;
    return sy_fno(sy_v2f[v]);
}
static uint32_t sy_to_vst(uint32_t f)    /* (the FM-1's own breaks: by their name; unknown: the first) */
{
    uint32_t j = f < SY_FIRST ? f : sy_six && f >= sy_unb + sy_unn ? f - sy_unn : sy_nf;   /* (its bank's; sy_nf: not one) */
    if (j < sy_nf)
        return sy_f2v[j];
    if (f >= sy_unb && f - sy_unb < sy_unn && sy_unv[f - sy_unb] != 0xFFu)
        return sy_unv[f - sy_unb];
    return 0u;
}
static int32_t sy_vf(uint32_t v)         /* the VST's break v on the FM-1 (its bank's, or one of its own by name), -1 none */
{
    uint32_t f;
    for (f = 0; f < sy_nf; f++)
        if (v < sy_nv && sy_same(sy_vslot(v), sy_fslot(f)))
            return (int32_t)sy_fno(f);
    for (f = 0; f < sy_unn; f++)
        if (sy_unv[f] == v)
            return (int32_t)(sy_unb + f);
    return -1;
}
static int32_t sy_fv(uint32_t f)         /* (28 Dec 2026) the FM-1's break number f in the VST: the same break, -1 not there or none */
{
    uint32_t j, v;
    if (f >= sy_unb && f < sy_unb + sy_unn)
        return sy_unv[f - sy_unb] == 0xFFu ? -1 : (int32_t)sy_unv[f - sy_unb];
    for (j = 0; j < sy_nf; j++)
        if (sy_fno(j) == f)
            for (v = 0; v < sy_nv && v < WK_NB; v++)
                if (sy_same(sy_vslot(v), sy_fslot(j)))
                    return (int32_t)v;
    return -1;
}
static void sy_who(int image)            /* whose numbers they are: 1 the FM-1's image in sy_buf (its own breaks by their names, an
                                          * older save: none known), 0 an FM-1 on this firmware, none of its own; then the maps */
{
    int k = sy_at(OBJ_KLAB);
    const set2_t *s2 = image && sy_len[k] >= (int32_t)(sizeof(klab_obj_t) + offsetof(set2_t, uname) + sizeof set2.uname) ?
                           (const set2_t *)(sy_buf[k] + sizeof(klab_obj_t)) : 0;
    uint32_t i, v;
    if (s2 && (s2->magic != S2_MAGIC || s2->un_tag != UN_TAG))
        s2 = 0;
    sy_named = s2 != 0;
    sy_six = (uint8_t)(!image || (s2 && sy_len[k] >= (int32_t)(sizeof(klab_obj_t) + sizeof set2) && s2->chp & UN_SIX));
#if LB_BIGX
    sy_black = (uint8_t)(!image || (s2 && s2->un_base >= 6u && s2->un_base <= 7u));   /* (nobody's: FLEXOR's own) */
    if (sy_black)
        sy_six = 0u;
#endif
    sy_unb = SY_FIRST, sy_unn = 0;
    if (s2)
        sy_unb = s2->un_base, sy_unn = s2->un_n > 8u ? 8u : s2->un_n;
    sy_maps();
    if (!s2)
        return;
    for (i = 0; i < sy_unn; i++) {
        memcpy(sy_unm[i], s2->uname[i], 12);
        sy_unm[i][12] = 0;
        sy_unv[i] = 0xFFu;
        for (v = 0; v < sy_nv; v++)
            if (!strncmp(sy_vslot(v)->name, sy_unm[i], 12)) {
                sy_unv[i] = (uint8_t)v;
                break;
            }
    }
}
static void sy_report_export(void)
{
    uint32_t i, n = 0;
    char t[64];
    for (i = 0; i < sy_nv; i++)
        if (sy_used[i] && !sy_same(sy_vslot(i), sy_fslot(sy_v2f[i]))) {
            const bank_slot_t *v = sy_vslot(i), *f = sy_fslot(sy_v2f[i]);
            snprintf(t, sizeof t, "%s%.12s -> %.12s", n++ ? ", " : "BREAKS NOT ON THE FM-1: ", v->name, f->name);
            sy_say(t);
        }
    if (!n)
        sy_say("EVERY BREAK USED IS ON THE FM-1.");
}

/* the break fields of the three objects that hold some, in place: dir 0 the VST's to the FM-1's, 1 back */
static uint32_t sy_map(uint32_t b, int dir) { return dir ? sy_to_vst(b) : sy_to_fm1(b); }
/* (30 Dec 2026) a drop's BREAK that is a break: 0 the same one, 0xFF NEXT, and the firmware's VERSION 43's 0xFE RANDOM aren't (never a number: 16 on an FM-1, 128 and
 * some here): kept as they are both ways, or RANDOM came back as the first break */
static int sy_dbrk(uint32_t d) { return d && d < 0xF0u; }
static void sy_settings(uint8_t *p, uint32_t n, int dir)
{
    if (n > offsetof(settings_t, brk))
        p[offsetof(settings_t, brk)] = (uint8_t)sy_map(p[offsetof(settings_t, brk)], dir);
    if (n > offsetof(settings_t, drop_brk)) {
        uint32_t d = p[offsetof(settings_t, drop_brk)];
        if (sy_dbrk(d))
            p[offsetof(settings_t, drop_brk)] = (uint8_t)(sy_map(d - 1u, dir) + 1u);
    }
#if LB_BHIT                              /* (28 Dec 2026: a SNARE's, a HAT's hit out of a break, app.c un_swap's) */
    {
        uint32_t i;
        for (i = 0; i < 2u * PERC_MEMS && n >= offsetof(settings_t, smem) + (i + 1u) * PX_N; i++) {
            uint8_t *x = p + offsetof(settings_t, smem) + i * PX_N;
            if (x[PX_RSV] == PX_HIT && x[PX_DTIME])
                x[PX_DTIME] = (uint8_t)(sy_map(x[PX_DTIME] - 1u, dir) + 1u);
        }
    }
#endif
}
static void sy_steps(uint8_t *p, uint32_t n, const uint8_t *pt, uint32_t pn, int dir)
{
    steps_t *s = (steps_t *)p;
    const pats_t *pa = (const pats_t *)pt;
    uint32_t t, i, d;
    if (n >= offsetof(steps_t, kx) && pn >= offsetof(pats_t, trk) + sizeof pa->trk)
        for (t = 0; t < NTRACKS; t++)
            for (i = 0; i < TRK_ITEMS; i++) {
                uint32_t it = pa->trk[t].it[i];
                if (it != TI_END && it != TI_DROP && it != TI_GAP && s->tb[t][i])   /* (a pattern item's break) */
                    s->tb[t][i] = (uint8_t)(sy_map(s->tb[t][i] - 1u, dir) + 1u);
            }
    if (n >= offsetof(steps_t, dsel))
        for (d = 0; d < NDROPS; d++)    /* (each DROP's break, dm_put's [2]) */
            if (sy_dbrk(s->dm[d][2]))
                s->dm[d][2] = (uint8_t)(sy_map(s->dm[d][2] - 1u, dir) + 1u);
}
/* (31 Dec 2026, the firmware's VERSION 45) A drop's BREAK by chance: its boxes, a bit each (dx.rt), are the FM-1's breaks by their number, and here those of a table
 * of 29 (kfxm.rtb, the VST's alone), whatever break of the library each holds. An FM-1's save in: the table is its own breaks in their order, the same bits
 * mean the same breaks, those the VST hasn't stay lit unseen */
static void sy_boxes(void)               /* (after sy_who) */
{
    uint32_t f;
    memset(kfxm.rtb, 0, sizeof kfxm.rtb);
    kfxm.rtd = 0u;
    for (f = 0; f < sizeof kfxm.rtb; f++) {
        const int32_t v = sy_fv(f);
        if (v >= 0)
            kfxm.rtb[f] = (uint8_t)(v + 1), kfxm.rtd |= 4u << f;
    }
    if (!kfxm.rtd)
        kfxm.rtd = 4u;                   /* (no bank at all: said, not to be asked again) */
}
static void sy_who(int image);
static void sy_boxes_there(void)         /* (a new project, one of before, RESET ALL: an FM-1's own) */
{
    if (!kfxm.rtd)
        sy_who(0), sy_boxes();
}
static uint8_t sy_last[NDROPS];          /* (the FM-1 it goes to: the break that came last in each) */
static void sy_dx(uint8_t *d, int32_t n, int dir, int known)   /* the same for OBJ_DX: dir 0 the VST's to the FM-1's (known: that very one), 1 back */
{
    dx_t *x = (dx_t *)(void *)d;
    uint32_t i, j;
    if (n < (int32_t)sizeof(dx_t))
        return;
    for (i = 0; i < NDROPS; i++) {
        const uint32_t m = x->rt[i].m[RT_BRK], l = x->rt[i].last[RT_BRK];
        const int32_t t = l < 3u ? -1 : dir ? sy_fv(l - 3u) : l - 3u < sy_nv ? (int32_t)sy_to_fm1(l - 3u) : -1;
        x->rt[i].last[RT_BRK] = (uint8_t)(l < 3u ? l : t < 0 ? 0 : t + 3);
        if (dir)
            continue;
        if (!l && known && sy_last[i] > 2u && sy_fv(sy_last[i] - 3u) < 0)
            x->rt[i].last[RT_BRK] = sy_last[i];   /* (one of its own, which the VST hasn't) */
        x->rt[i].m[RT_BRK] = m & 3u;
        for (j = 0; j < sizeof kfxm.rtb; j++)
            if (m >> (j + 2u) & 1u) {
                const uint32_t f = kfxm.rtb[j] ? sy_to_fm1(kfxm.rtb[j] - 1u) : j;
                if (f < sizeof kfxm.rtb && (kfxm.rtb[j] || (known && sy_fv(j) < 0 && j < sy_nf + sy_unn)))
                    x->rt[i].m[RT_BRK] |= 4u << f;
            }
    }
}
static uint16_t sy_keys_row[BRK_KEYS];   /* (the keys playing, for the breaks with none of their own) */
static void sy_keys_now(const settings_t *st)
{
    uint32_t k;
    for (k = 0; k < BRK_KEYS; k++)
        sy_keys_row[k] = wk_pack(&st->keys[k]);
}
/* (28 Dec 2026) the FM-1 a whole save goes to, as it was read just before: what it has for a break of its own that the VST hasn't */
static uint8_t sy_was[2][PLAT_STORE_MAX];   /* (its OBJ_KX2, its OBJ_KFXM) */
static int32_t sy_wasn[2];
static int32_t sy_itsn[2];               /* (their lengths, its breaks known or not) */
static int sy_its_kkb(void) { return sy_itsn[0] >= (int32_t)sizeof(kx2_fm1_t) && ((const kx2_fm1_t *)(const void *)sy_was[0])->kkb_tag == KKB_TAG; }   /* (it has banks of KICK KEYS) */
static void sy_kx2_to_fm1(kx2_fm1_t *o)
{
    const kx2_fm1_t *w = sy_wasn[0] >= (int32_t)FM1_KX2_OLD ? (const kx2_fm1_t *)(const void *)sy_was[0] : 0;
    uint32_t f;
    int32_t v;
    memset(o, 0, sizeof *o);
    memcpy(o, &kx2, offsetof(kx2_t, sp));
    o->ch_tag = kx2.ch_tag;
    memcpy(o->chaos, kx2.chaos, sizeof o->chaos);
    o->ch_sw = kx2.ch_sw;
    o->selrec = kx2.selrec;
    for (f = 0; f < FM1_WK_NB; f++) {
        v = sy_fv(f);
        if (v >= 0) {                    /* the same break on both: its keys and its split */
            uint32_t s = kx2.sp[v], b = s & SP_BMASK;
            memcpy(o->wk[f], kx2.wk[v], sizeof o->wk[f]);
            memcpy(o->wks[f], kx2.wks[v], sizeof o->wks[f]);
            if (s & SP_ON || b)
                o->sp[f] = (uint8_t)((s & SP_ON ? 0x80u : 0u) | (b ? sy_to_fm1(b - 1u) + 1u : 0u) |
                                     (s >> SP_BARS & 3u) << 5);
        } else if (w) {                  /* (the FM-1's own, not in the VST: as it has it) */
            memcpy(o->wk[f], w->wk[f], sizeof o->wk[f]);
            memcpy(o->wks[f], w->wks[f], sizeof o->wks[f]);
            o->sp[f] = w->sp[f];
        } else {                         /* (a break the VST does not have: the keys playing) */
            memcpy(o->wk[f], sy_keys_row, sizeof o->wk[f]);
            memcpy(o->wks[f], sy_keys_row, sizeof o->wks[f]);
        }
    }
    memcpy(o->wk[FM1_WK_NB], kx2.wk[WK_SPLIT], sizeof o->wk[FM1_WK_NB]);
    o->sp_tag = SP_TAG2;
    o->px_tag = PX_TAG;
    memcpy(o->px_rsv, kx2.px_rsv, sizeof o->px_rsv);
    memcpy(o->px, kx2.px, sizeof o->px);
    o->kkb_tag = kx2.kkb_tag;
    o->kkb_sel = kx2.kkb_sel;
    memcpy(o->kkb_rsv, kx2.kkb_rsv, sizeof o->kkb_rsv);
    memcpy(o->kkb, kx2.kkb, sizeof o->kkb);
    if (sy_its_kkb() && o->kkb_tag != KKB_TAG) {   /* (none made here yet: as BASE, which is what is played) */
        for (f = 0; f < KKB_N; f++)
            kkb_base(&o->kkb[f]);
        o->kkb_tag = KKB_TAG, o->kkb_sel = 0u;
    }
}
static int sy_kkb_any(void)              /* (a bank of KICK KEYS played, or not as BASE: only then the object with them) */
{
    kk_bank_t b;
    uint32_t i;
    if (kx2.kkb_tag != KKB_TAG)
        return 0;
    memset(&b, 0, sizeof b);
    kkb_base(&b);
    for (i = 0; i < KKB_N; i++)
        if (memcmp(&kx2.kkb[i], &b, sizeof b))
            return 1;
    return kx2.kkb_sel != 0u;
}
static int sy_px_any(const kick_px_t *p, uint32_t nk)   /* (some kick has a PRE EQ or a SUB SPLIT: only then the
                                          * longer object) */
{
    uint32_t i;
    const uint8_t *b = (const uint8_t *)p;
    for (i = 0; i < nk * (uint32_t)sizeof(kick_px_t); i++)
        if (b[i])
            return 1;
    return 0;
}
static void sy_kx2_from_fm1(const kx2_fm1_t *o, uint32_t n)
{
    uint32_t f, v;
    kx2_defaults();
    memcpy(&kx2, o, n < offsetof(kx2_t, sp) ? n : offsetof(kx2_t, sp));
    if (n < FM1_KX2_OLD)                 /* (an older FM-1's: as app_init reads one) */
        return;
    if (n >= FM1_KX2_PX && o->px_tag == PX_TAG) {   /* (0.9.82: the kicks' PRE EQ and SUB SPLIT; before: off) */
        memcpy(kx2.px, o->px, sizeof kx2.px);
        memcpy(kx2.px_rsv, o->px_rsv, sizeof kx2.px_rsv);
    }
    if (n >= sizeof *o)
        kx2.kkb_rsv[0] = o->kkb_rsv[0];  /* (KICK KEYS' mode: its own mark, banks made or not) */
    if (n >= sizeof *o && o->kkb_tag == KKB_TAG) {   /* (KICK KEYS' banks; before: made from BASE, kkb_fix) */
        kx2.kkb_tag = o->kkb_tag;
        kx2.kkb_sel = o->kkb_sel;
        memcpy(kx2.kkb_rsv, o->kkb_rsv, sizeof kx2.kkb_rsv);
        memcpy(kx2.kkb, o->kkb, sizeof kx2.kkb);
    }
    kx2.ch_tag = o->ch_tag;
    memcpy(kx2.chaos, o->chaos, sizeof o->chaos);
    kx2.ch_sw = o->ch_sw;
    kx2.selrec = o->selrec;
    kx2.sp_tag = SP_TAG2;
    for (v = 0; v < WK_NB; v++) {
        int32_t ff = sy_vf(v);           /* (4 Dec 2026: the FM-1's own breaks too, by name) */
        f = ff < 0 ? FM1_WK_NB : (uint32_t)ff;
        if (f < FM1_WK_NB) {
            uint32_t s = o->sp[f], b = s & 31u;
            memcpy(kx2.wk[v], o->wk[f], sizeof kx2.wk[v]);
            memcpy(kx2.wks[v], o->wks[f], sizeof kx2.wks[v]);
            kx2.sp[v] = (sp_t)((s & 0x80u ? SP_ON : 0u) | (b ? sy_to_vst(b - 1u) + 1u : 0u) |
                               (s >> 5 & 3u) << SP_BARS);
        } else {
            memcpy(kx2.wk[v], sy_keys_row, sizeof kx2.wk[v]);
            memcpy(kx2.wks[v], sy_keys_row, sizeof kx2.wks[v]);
            kx2.sp[v] = 0;
        }
    }
    memcpy(kx2.wk[WK_SPLIT], o->wk[FM1_WK_NB], sizeof kx2.wk[WK_SPLIT]);
}

/* kfxm (each kick's FX section, then SONG's BRK CHAIN, each break's split GRID / DISPO / B LEVEL, CHANGE, each kick's
 * WAVE): the same as the FM-1's up to the splits, then the FM-1's 24 breaks (FM1_WK_NB) against the VST's WK_NB, the
 * VST's over OBJ_KFXM and OBJ_KFXMB (9 Dec 2026). Translated break by break as kx2's splits */
#define FM1_KFXM_SPC (KFXM_SPL + 6u * FM1_WK_NB)
#define FM1_KFXM_WV (FM1_KFXM_SPC + 1u)
#define FM1_KFXM_LEN (FM1_KFXM_WV + (uint32_t)sizeof kfxm.kwv)
#define FM1_KFXM_WVSIZE ((FM1_KFXM_LEN + 3u) & ~3u)      /* (0.9.129's sizeof kfxm_t on the FM-1) */
#define FM1_KFXM_ME FM1_KFXM_LEN                         /* (19 Dec 2026: each kick's MID EQ and GLUE, bytes, right after) */
#define FM1_KFXM_MESIZE ((FM1_KFXM_ME + (uint32_t)sizeof kfxm.kme + 3u) & ~3u)
#define FM1_KFXM_SC (FM1_KFXM_ME + (uint32_t)sizeof kfxm.kme)   /* (24 Dec 2026: each pattern's own KICK, then its own BREAK,
                                          * 1 + each, 0 SAME; then each chain's AT THE END) */
#define FM1_KFXM_SCN (FM1_KFXM_SC + 2u * NPAT_ALL + (uint32_t)sizeof kfxm.cth)
#define FM1_KFXM_SIZE ((FM1_KFXM_SCN + 3u) & ~3u)
#define FM1_KFXM_MY ((FM1_KFXM_SCN + 1u) & ~1u)          /* (28 Dec 2026: MY KEYS' words; then the CUSTOM BLACK's: the black keys' fourth row, EFFECTS 2's
                                          * K3. The public firmware's object ends after MY KEYS; a longer one is read up to there) */
#define FM1_KFXM_MYSIZE ((FM1_KFXM_MY + (uint32_t)sizeof kfxm.myk + 3u) & ~3u)
#define FM1_KFXM_B4 (FM1_KFXM_MY + (uint32_t)sizeof kfxm.myk)
#define FM1_KFXM_BLK ((FM1_KFXM_B4 + (uint32_t)sizeof kfxm.bk4 + (uint32_t)sizeof kfxm.o2k + 3u) & ~3u)
_Static_assert(FM1_KFXM_BLK <= PLAT_STORE_MAX, "the CUSTOM BLACK's kfxm is one object");
#define FM1_KFXM_OLD ((FM1_KFXM_WV + 3u) & ~3u)          /* (0.9.128's: no WAVE) */
static uint32_t sy_kfxm_to_fm1(uint8_t *o)   /* the VST's kfxm (as saved) as the FM-1's object: its length */
{
    const uint8_t *w = sy_wasn[1] >= (int32_t)FM1_KFXM_WV ? sy_was[1] : 0;
    uint32_t f, v, any = 0, me = 0, sc = 0, my = 0, b4 = 0;
    memset(o, 0, FM1_KFXM_BLK);
    memcpy(o, &kfxm, KFXM_SPL);
    for (f = 0; f < FM1_WK_NB; f++) {
        int32_t q = sy_fv(f);
        v = (uint32_t)q;
        if (q < 0 && w) {
            memcpy(o + KFXM_SPL + 4u * f, w + KFXM_SPL + 4u * f, 4u);
            o[KFXM_SPL + 4u * FM1_WK_NB + f] = w[KFXM_SPL + 4u * FM1_WK_NB + f];
            o[KFXM_SPL + 5u * FM1_WK_NB + f] = w[KFXM_SPL + 5u * FM1_WK_NB + f];
        } else if (q >= 0) {
            sy_w32(o + KFXM_SPL + 4u * f, kfxm.spg[v]);
            o[KFXM_SPL + 4u * FM1_WK_NB + f] = kfxm.spd[v];
            o[KFXM_SPL + 5u * FM1_WK_NB + f] = kfxm.spl[v];
        }
    }
    o[FM1_KFXM_SPC] = kfxm.spc;
    memcpy(o + FM1_KFXM_WV, kfxm.kwv, sizeof kfxm.kwv);
    memcpy(o + FM1_KFXM_ME, kfxm.kme, sizeof kfxm.kme);
    for (v = 0; v < KICK_MEMS; v++)
        any |= KICK_WV_ON(&kfxm.kwv[v]);
    for (v = 0; v < sizeof kfxm.kme; v++)
        me |= ((const uint8_t *)kfxm.kme)[v];
    for (v = 0; v < NPAT_ALL; v++) {
        uint32_t b = kfxm.scb[v];
        o[FM1_KFXM_SC + v] = kfxm.sck[v];
        o[FM1_KFXM_SC + NPAT_ALL + v] = (uint8_t)(b && b <= sy_nv ? sy_to_fm1(b - 1u) + 1u : 0u);
        sc |= b | kfxm.sck[v];
    }
    memcpy(o + FM1_KFXM_SC + 2u * NPAT_ALL, kfxm.cth, sizeof kfxm.cth);
    for (v = 0; v < sizeof kfxm.cth; v++)
        sc |= kfxm.cth[v];
    memcpy(o + FM1_KFXM_MY, kfxm.myk, sizeof kfxm.myk);
    memcpy(o + FM1_KFXM_B4, kfxm.bk4, sizeof kfxm.bk4);
    memcpy(o + FM1_KFXM_B4 + sizeof kfxm.bk4, kfxm.o2k, sizeof kfxm.o2k);
    for (v = 0; v < sizeof kfxm.myk / 2u; v++)
        my |= kfxm.myk[v];
    for (v = 0; v < sizeof kfxm.bk4; v++)
        b4 |= kfxm.bk4[v] | kfxm.o2k[v];
    if (b4)
        return FM1_KFXM_BLK;
    f = my ? FM1_KFXM_MYSIZE : sc ? FM1_KFXM_SIZE : me ? FM1_KFXM_MESIZE :
        any ? FM1_KFXM_WVSIZE : FM1_KFXM_OLD;   /* (no kick on a wavetable: the length an FM-1 on 0.9.128 knows) */
    v = (uint32_t)sy_itsn[1];            /* (29 Dec 2026) as long as the FM-1's own: what it has and the VST hasn't (a pattern's own KICK, MY KEYS) is there, off: */
    v = v > FM1_KFXM_MYSIZE ? FM1_KFXM_MYSIZE : v;   /* left out, it was compared with nothing and said the same, then gone at a SEND ALL without a word */
    return v > f ? v : f;
}
static void sy_kfxm_from_fm1(const uint8_t *b, uint32_t n)   /* the FM-1's object into the VST's store */
{
    uint32_t v;
    if (n < FM1_KFXM_WV) {               /* (before the splits: the same layout, stored as it is) */
        if (n)
            plat_store_save(OBJ_KFXM, b, n);
        return;
    }
    memset(&kfxm, 0, sizeof kfxm);
    sy_boxes();
    memcpy(&kfxm, b, KFXM_SPL);
    for (v = 0; v < WK_NB; v++) {
        int32_t ff = sy_vf(v);
        if (ff >= 0 && ff < (int32_t)FM1_WK_NB) {
            kfxm.spg[v] = sy_r32(b + KFXM_SPL + 4u * (uint32_t)ff);
            kfxm.spd[v] = b[KFXM_SPL + 4u * FM1_WK_NB + (uint32_t)ff];
            kfxm.spl[v] = b[KFXM_SPL + 5u * FM1_WK_NB + (uint32_t)ff];
        }
    }
    kfxm.spc = b[FM1_KFXM_SPC];
    if (n >= FM1_KFXM_LEN)
        memcpy(kfxm.kwv, b + FM1_KFXM_WV, sizeof kfxm.kwv);
    if (n >= FM1_KFXM_ME + sizeof kfxm.kme)
        memcpy(kfxm.kme, b + FM1_KFXM_ME, sizeof kfxm.kme);
    if (n >= FM1_KFXM_SIZE) {
        for (v = 0; v < NPAT_ALL; v++) {
            uint32_t f = b[FM1_KFXM_SC + NPAT_ALL + v];
            kfxm.sck[v] = b[FM1_KFXM_SC + v];
            kfxm.scb[v] = (uint8_t)(f ? sy_to_vst(f - 1u) + 1u : 0u);
        }
        memcpy(kfxm.cth, b + FM1_KFXM_SC + 2u * NPAT_ALL, sizeof kfxm.cth);
    }
    if (n >= FM1_KFXM_B4)
        memcpy(kfxm.myk, b + FM1_KFXM_MY, sizeof kfxm.myk);
    if (n >= FM1_KFXM_B4 + sizeof kfxm.bk4)
        memcpy(kfxm.bk4, b + FM1_KFXM_B4, sizeof kfxm.bk4);
    if (n >= FM1_KFXM_B4 + sizeof kfxm.bk4 + sizeof kfxm.o2k)
        memcpy(kfxm.o2k, b + FM1_KFXM_B4 + sizeof kfxm.bk4, sizeof kfxm.o2k);
    kfxm_save();
}
static void sy_kfxm_vsave(const uint8_t *b, int32_t n)   /* the VST's OBJ_KFXM as edited (sy_vbuf), its rest kept */
{
    if (n <= 0)
        return;
    memcpy(&kfxm, b, (uint32_t)n);
    kfxm_save();
}

/* the VST's state as an FM-1 backup image (out: room for it, 16 + 20 x (8 + 3840) + 4 bytes); its length, 0 failed.
 * report: what was translated, in words */
static int sy_parse(const uint8_t *img, uint32_t n);
static void sy_heard(int fm1, int put);
static void sy_marks(int fm1, int put);
/* (28 Dec 2026) fm1: the backup of the FM-1 it goes to, read just before (0: none known): which firmware it is on, so whose break numbers, and its
 * own breaks, each found by its name; one the VST hasn't keeps its keys and its split there */
static uint32_t sy_dx_end(const uint8_t *d, int32_t its)   /* (30 Dec 2026) how long a dx goes to an FM-1 whose own is `its`: LOAF BREAKER 1.0.1's has no EFFECT nor
                                          * VARY for its drops (VERSION 43), VERSION 44's nothing that may come (VERSION 45): there when that FM-1 has them, or when
                                          * one is set; it reads a longer one up to what it knows */
{
    const dx_t *x = (const dx_t *)(const void *)d;
    uint32_t i, a = 0u, b = 0u;
    for (i = 0; i <= NDROPS; i++) {
        uint32_t k;
        for (k = 0; k < RT_N; k++)
            b |= x->rt[i].m[k];
        b |= x->rt[i].ord;
    }
    for (i = 0; i < sizeof x->dp; i++)
        a |= ((const uint8_t *)x->dp)[i];
    return b || its >= (int32_t)sizeof(dx_t) ? sizeof(dx_t) : a || its >= (int32_t)offsetof(dx_t, rt) ? offsetof(dx_t, rt) : offsetof(dx_t, dp);
}
/* (30 Dec 2026) a firmware newer than this plugin: what it has added at the end of an object, which the plugin knows nothing of, goes back to it as it was (VERSION
 * 43's DROP: EFFECT, BANK, VARY were lost in a whole save) */
static void sy_more(const uint8_t *fm1, uint32_t fn)
{
    uint32_t at = 16u, i, c = fm1 ? sy_r16(fm1 + 6) : 0u;
    for (; c-- && at + 12u <= fn; ) {    /* (sound: read by sy_parse just before) */
        const uint32_t obj = sy_r16(fm1 + at), len = sy_r16(fm1 + at + 2), full = obj == OBJ_DX ? sizeof(dx_t) : obj == OBJ_KX2 ? sizeof(kx2_fm1_t) :
                                       obj == OBJ_KLAB ? sizeof(klab_obj_t) + sizeof set2 : 0u;
        for (i = 0; full && i < SY_N; i++)
            if (SY_OBJS[i] == obj && sy_len[i] == (int32_t)full && len > full && len <= PLAT_STORE_MAX) {
                memcpy(sy_buf[i] + full, fm1 + at + 8u + full, len - full);
                sy_len[i] = (int32_t)len;
            }
        at += 8u + len;
    }
}
uint32_t lb_fm1_export_for(const uint8_t *fm1, uint32_t fn, uint8_t *out, uint32_t cap, char *report, uint32_t rcap)
{
    uint32_t i, at;
    int ps = sy_at(OBJ_PAT), ss = sy_at(OBJ_SETTINGS), st = sy_at(OBJ_STEP), known;
    int32_t its_dx;
    uint8_t six;
    sy_boxes_there();
    sy_rep = report, sy_repn = rcap, report[0] = 0;
    store_all();                         /* (everything as it is now) */
    if (fm1 && sy_parse(fm1, fn)) {
        sy_say("THE FM-1'S BACKUP: DAMAGED OR NOT ONE.");
        return 0;
    }
    known = fm1 != 0;
    if (known) {                         /* (an FM-1 whose save says nothing of its breaks: as none known) */
        i = (uint32_t)sy_at(OBJ_KLAB);
        known = sy_len[i] >= (int32_t)(sizeof(klab_obj_t) + offsetof(set2_t, uname) + sizeof set2.uname) &&   /* (as sy_who: 0.9.137's save is shorter than today's) */
                ((const set2_t *)(sy_buf[i] + sizeof(klab_obj_t)))->magic == S2_MAGIC &&
                ((const set2_t *)(sy_buf[i] + sizeof(klab_obj_t)))->un_tag == UN_TAG;
    }
    sy_who(known);
    for (i = 0; i < 2u; i++) {
        int k = sy_at(i ? OBJ_KFXM : OBJ_KX2);
        sy_wasn[i] = known ? sy_len[k] : 0;
        sy_itsn[i] = fm1 ? sy_len[k] : 0;
        if (sy_itsn[i] > 0)
            memcpy(sy_was[i], sy_buf[k], (uint32_t)sy_itsn[i]);
    }
    its_dx = fm1 ? sy_len[sy_at(OBJ_DX)] : 0;
    for (i = 0; i < NDROPS; i++)
        sy_last[i] = its_dx >= (int32_t)sizeof(dx_t) ? ((const dx_t *)(const void *)sy_buf[sy_at(OBJ_DX)])->rt[i].last[RT_BRK] : 0u;
    sy_heard(fm1 != 0, 0);
    sy_marks(fm1 != 0, 0);
    six = (uint8_t)(known ? sy_six : !sy_black);
    for (i = 0; i < SY_N; i++) {
        int z = plat_store_size(SY_OBJS[i]);
        sy_len[i] = z > 0 && plat_store_load(SY_OBJS[i], sy_buf[i], (uint32_t)z) == z ? z : 0;
    }
    if (ss >= 0)
        sy_keys_now((const settings_t *)sy_buf[ss]);
    if (ss >= 0)
        sy_settings(sy_buf[ss], (uint32_t)sy_len[ss], 0);
    if (st >= 0 && ps >= 0)
        sy_steps(sy_buf[st], (uint32_t)sy_len[st], sy_buf[ps], (uint32_t)sy_len[ps], 0);
    i = (uint32_t)sy_at(OBJ_KX2);
    sy_kx2_to_fm1((kx2_fm1_t *)sy_buf[i]);
    /* (30 Dec 2026: whole for an FM-1 whose own is, and for KICK KEYS' mode chosen when none is known; cut, the banks are no longer said to be there: the FM-1
     * makes them from BASE, where it had taken four empty ones) */
    if (sy_kkb_any() || sy_itsn[0] >= (int32_t)sizeof(kx2_fm1_t) || (!fm1 && kx2.kkb_rsv[0]))
        sy_len[i] = (int32_t)sizeof(kx2_fm1_t);
    else {
        ((kx2_fm1_t *)sy_buf[i])->kkb_tag = ((kx2_fm1_t *)sy_buf[i])->kkb_sel = 0u;
        sy_len[i] = (int32_t)(sy_px_any(kx2.px, KICK_MEMS) || kx2.px_rsv[0] ? FM1_KX2_PX : FM1_KX2_OLD);
    }
    i = (uint32_t)sy_at(OBJ_KFXM);
    if (sy_len[i] > 0)
        sy_len[i] = (int32_t)sy_kfxm_to_fm1(sy_buf[i]);
    i = (uint32_t)sy_at(OBJ_DX);
    if (sy_len[i] == (int32_t)sizeof(dx_t)) {
        sy_dx(sy_buf[i], sy_len[i], 0, known);
        sy_len[i] = (int32_t)sy_dx_end(sy_buf[i], its_dx);
    }
    i = (uint32_t)sy_at(OBJ_KLAB);
    if (sy_len[i] >= (int32_t)(sizeof(klab_obj_t) + sizeof set2)) {   /* (the numbers are an FM-1's with none of its own: the sixth
                                          * right after the first five; one that has some moves it, app.c un_fix) */
        set2_t *s2 = (set2_t *)(sy_buf[i] + sizeof(klab_obj_t));
        s2->un_tag = UN_TAG, s2->un_base = (uint8_t)sy_unb, s2->un_n = (uint8_t)sy_unn;
        s2->chp = (uint8_t)((s2->chp & ~UN_SIX) | (six ? UN_SIX : 0u));
        memset(s2->uname, 0, sizeof s2->uname);
        for (i = 0; i < sy_unn; i++)
            memcpy(s2->uname[i], sy_unm[i], 12);
    }
    sy_heard(fm1 != 0, 1);
    sy_marks(fm1 != 0, 1);
    sy_more(fm1, fn);
    if (cap < 20u)
        return 0;
    memcpy(out, "LBRK", 4);
    sy_w16(out + 4, APP_BACKUP_VERSION);
    sy_w16(out + 6, (uint32_t)SY_N);
    sy_w32(out + 8, 0);
    sy_w32(out + 12, sy_crc(out, 12, 0));
    at = 16;
    for (i = 0; i < SY_N; i++) {
        uint32_t n = (uint32_t)sy_len[i];
        if (at + 8u + n + 4u > cap)
            return 0;
        sy_w16(out + at, SY_OBJS[i]);
        sy_w16(out + at + 2, n);
        sy_w32(out + at + 4, sy_crc(sy_buf[i], n, 0));
        memcpy(out + at + 8, sy_buf[i], n);
        at += 8u + n;
    }
    sy_w32(out + at, sy_crc(out, at, 0));
    sy_report_export();
    return at + 4u;
}
uint32_t lb_fm1_export(uint8_t *out, uint32_t cap, char *report, uint32_t rcap) { return lb_fm1_export_for(0, 0, out, cap, report, rcap); }
/* what an FM-1's backup says of its firmware: 1 everybody's, 2 the CUSTOM BLACK (LB_BIGX alone tells them apart), 0 not a backup */
int lb_fm1_edition(const uint8_t *img, uint32_t n)
{
    if (sy_parse(img, n))
        return 0;
    sy_who(1);
    return sy_black ? 2 : 1;
}
/* this core's: 0 everybody's, 1 FLEXOR's own, with what the CUSTOM BLACK has (build_core.sh LB_BIGX=1) */
int lb_edition(void) { return LB_BIGX; }

/* an FM-1 backup image into the VST's store (then the plugin boots a fresh core with lb_flash_get's image): 0 done,
 * else 1 not an LBRK backup, 2 damaged */
int lb_fm1_import(const uint8_t *img, uint32_t n, char *report, uint32_t rcap)
{
    uint32_t i, at, cnt;
    int ps, ss, st;
    sy_rep = report, sy_repn = rcap, report[0] = 0;
    if (n < 20u || memcmp(img, "LBRK", 4) || sy_r32(img + 12) != sy_crc(img, 12, 0))
        return 1;
    if (sy_r32(img + n - 4u) != sy_crc(img, n - 4u, 0))
        return 2;
    cnt = sy_r16(img + 6);
    memset(sy_len, 0, sizeof sy_len);
    at = 16;
    for (i = 0; i < cnt; i++) {
        uint32_t obj, len;
        int k;
        if (at + 8u > n - 4u)
            return 2;
        obj = sy_r16(img + at), len = sy_r16(img + at + 2);
        if (len > PLAT_STORE_MAX || at + 8u + len > n - 4u || sy_crc(img + at + 8, len, 0) != sy_r32(img + at + 4))
            return 2;
        if ((k = sy_at(obj)) >= 0) {
            memcpy(sy_buf[k], img + at + 8, len);
            sy_len[k] = (int32_t)len;
        }
        at += 8u + len;
    }
    sy_who(1);
    i = (uint32_t)sy_at(OBJ_KLAB);
    if (sy_len[i] >= (int32_t)(sizeof(klab_obj_t) + offsetof(set2_t, uname)))   /* (its numbers are the VST's from here) */
        ((set2_t *)(sy_buf[i] + sizeof(klab_obj_t)))->un_tag = 0u;
    ps = sy_at(OBJ_PAT), ss = sy_at(OBJ_SETTINGS), st = sy_at(OBJ_STEP);
    if (ss >= 0 && sy_len[ss] > (int32_t)offsetof(settings_t, keys) + (int32_t)sizeof set.keys)
        sy_keys_now((const settings_t *)sy_buf[ss]);
    if (ss >= 0)
        sy_settings(sy_buf[ss], (uint32_t)sy_len[ss], 1);
    if (st >= 0 && ps >= 0)
        sy_steps(sy_buf[st], (uint32_t)sy_len[st], sy_buf[ps], (uint32_t)sy_len[ps], 1);
    i = (uint32_t)sy_at(OBJ_DX);
    sy_dx(sy_buf[i], sy_len[i], 1, 1);
    for (i = 0; i < SY_N; i++) {
        if (SY_OBJS[i] == OBJ_KX2) {
            sy_kx2_from_fm1((const kx2_fm1_t *)sy_buf[i], (uint32_t)sy_len[i]);
            kx2_save();
        } else if (SY_OBJS[i] == OBJ_KFXM)
            sy_kfxm_from_fm1(sy_buf[i], (uint32_t)(sy_len[i] > 0 ? sy_len[i] : 0));
        else if (sy_len[i] > 0)
            plat_store_save(SY_OBJS[i], sy_buf[i], (uint32_t)sy_len[i]);
    }
    sy_say("FROM THE FM-1: EVERYTHING IN.");
    {
        uint32_t i, miss = 0;
        char t[80];                       /* (28 Dec 2026: 48 cut the sentence before the first name) */
        for (i = 0; i < sy_unn; i++)
            if (sy_unv[i] == 0xFFu) {
                snprintf(t, sizeof t, "%s%s", miss++ ? ", " : " YOUR BREAKS NOT IN THE VST (ITS FIRST IN THEIR PLACE): ",
                         sy_unm[i]);
                sy_say(t);
            }
        if (sy_unn && !miss)
            sy_say(" YOUR OWN BREAKS FOUND BY NAME.");
        else if (!sy_named)
            sy_say(" ITS OWN BREAKS (IF ANY: A SAVE FROM BEFORE 0.9.121) AS THE VST'S FIRST.");
    }
    return 0;
}

/* ---- the pick (FLEXOR, 24 Nov 2026: "exporter ou importer des choses, patterns ou tracks ou kicks"): some kicks,
 * patterns and tracks between the VST and an FM-1 backup, everything else on the other side left byte for byte as it
 * was (its own breaks, its settings, its other kicks and patterns). Both sides as their saved objects (the VST's after
 * store_all), the same layouts (the firmware's structs; kx2 to its kicks' part, which both share) ---- */
static uint8_t sy_vbuf[SY_N][PLAT_STORE_MAX];   /* the VST's objects (sy_buf: the FM-1's) */
static int32_t sy_vlen[SY_N];
static uint8_t *sy_ob(int fm1, uint32_t id, uint32_t need)
{
    int k = sy_at(id);
    if (k < 0)
        return 0;
    if ((fm1 ? sy_len[k] : sy_vlen[k]) < (int32_t)need)
        return 0;
    return fm1 ? sy_buf[k] : sy_vbuf[k];
}
static void sy_vload(void)               /* the VST's state as its objects */
{
    uint32_t i;
    store_all();
    for (i = 0; i < SY_N; i++) {
        int z = plat_store_size(SY_OBJS[i]);
        sy_vlen[i] = z > 0 && plat_store_load(SY_OBJS[i], sy_vbuf[i], (uint32_t)z) == z ? z : 0;
    }
}
static int sy_parse(const uint8_t *img, uint32_t n)   /* an FM-1 backup into sy_buf / sy_len: 0, 1 not one, 2 damaged */
{
    uint32_t i, at, cnt;
    if (n < 20u || memcmp(img, "LBRK", 4) || sy_r32(img + 12) != sy_crc(img, 12, 0))
        return 1;
    if (sy_r32(img + n - 4u) != sy_crc(img, n - 4u, 0))
        return 2;
    cnt = sy_r16(img + 6);
    memset(sy_len, 0, sizeof sy_len);
    at = 16;
    for (i = 0; i < cnt; i++) {
        uint32_t obj, len;
        int k;
        if (at + 8u > n - 4u)
            return 2;
        obj = sy_r16(img + at), len = sy_r16(img + at + 2);
        if (len > PLAT_STORE_MAX || at + 8u + len > n - 4u || sy_crc(img + at + 8, len, 0) != sy_r32(img + at + 4))
            return 2;
        if ((k = sy_at(obj)) >= 0) {
            memcpy(sy_buf[k], img + at + 8, len);
            sy_len[k] = (int32_t)len;
        }
        at += 8u + len;
    }
    return 0;
}
static uint32_t sy_build(uint8_t *out, uint32_t cap)   /* sy_buf as an FM-1 backup image (every object, in order, an
                                          * empty one as none: the FM-1 checks them all); its length, 0 no room */
{
    uint32_t i, at, cnt = SY_N;
    if (cap < 20u)
        return 0;
    memcpy(out, "LBRK", 4);
    sy_w16(out + 4, APP_BACKUP_VERSION);
    sy_w16(out + 6, cnt);
    sy_w32(out + 8, 0);
    sy_w32(out + 12, sy_crc(out, 12, 0));
    at = 16;
    for (i = 0; i < SY_N; i++) {
        uint32_t n = sy_len[i] > 0 ? (uint32_t)sy_len[i] : 0u;
        if (at + 8u + n + 4u > cap)
            return 0;
        sy_w16(out + at, SY_OBJS[i]);
        sy_w16(out + at + 2, n);
        sy_w32(out + at + 4, sy_crc(sy_buf[i], n, 0));
        memcpy(out + at + 8, sy_buf[i], n);
        at += 8u + n;
    }
    sy_w32(out + at, sy_crc(out, at, 0));
    return at + 4u;
}

/* a kick memory whole: the kick, its SYNTH, its knobs, its LAB, its FX section, its TOK and GATE */
typedef struct {
    kick_t k;
    int8_t ks[KS_N];
    uint8_t kx[KX_N], kxh;
    kick_lab_t lab;
    kfxp_t fx[BRK_KFX_SLOTS];
    uint16_t eq[8];
    kick_x2_t x2;
    kick_px_t px;                        /* (0.9.82: an older blob, SY_KOLD long, without: off) */
    kick_wr_t wr;                        /* (5 Dec 2026, firmware 0.9.112+: set2's, each kick's WRECK, its HARMONICS, MB */
    kick_ps_t ps;                        /* DRIVE, DRIVE ENV, the KICK EQ's shelves' Q, its knob codes' bits 5-7; an older */
    uint8_t skx[4];                      /* blob, SY_KOLD2 long, without: off) */
    kick_wv_t wv;                        /* (9 Dec 2026, firmware 0.9.129: kfxm's, DISTO's wavetable; an older blob,
                                          * SY_KOLD3 long, without: untagged, D+ TYPE as it was) */
    kick_me_t me;                        /* (19 Dec 2026: kfxm's MID EQ and GLUE) */
#if LB_KM2
    kick_src_t src;                      /* (22 Dec 2026, MOTEUR 2: dx's, how its SUB, PUNCH, HIT are made, LAST, AIR ..; an
                                          * older blob, SY_KOLD4 long, without either: off) */
#endif
} sy_kick_t;
#define SY_KOLD ((offsetof(sy_kick_t, px) + 3u) & ~(size_t)3u)
#define SY_KOLD2 ((offsetof(sy_kick_t, wr) + 3u) & ~(size_t)3u)
#define SY_KOLD3 ((offsetof(sy_kick_t, wv) + 3u) & ~(size_t)3u)
#define SY_KOLD4 ((offsetof(sy_kick_t, me) + 3u) & ~(size_t)3u)
typedef struct {
    settings_t *S;
    steps_t *ST;
    km2_t *K2;
    klab_obj_t *KL;
    kfxm_t *KF;
    kick_x2_t *X;
    kick_px_t *P;                        /* (0.9.82; 0: an older FM-1's object, none yet: made longer if one is put) */
    set2_t *S2;                          /* (set2, after the KICK LAB in OBJ_KLAB; 0: an FM-1 before 0.9.112, left as it is) */
    kick_wv_t *W;                        /* (0.9.129: kfxm's WAVE, the VST's in place; 0: an older FM-1's, made longer if put) */
    kick_me_t *ME;                       /* (19 Dec 2026: kfxm's MID EQ and GLUE, as W) */
#if LB_KM2
    kick_src_t *SR;                      /* (22 Dec 2026: dx's MOTEUR 2 settings; 0: an older FM-1's, made longer if put) */
#endif
    int fm1;
} sy_kobjs_t;
#if LB_KM2
static kick_src_t *sy_src(uint8_t *d, int32_t n)   /* (a side's OBJ_DX: its kicks' MOTEUR 2 settings, 0 without) */
{
    dx_t *x = (dx_t *)d;
    return d && n >= (int32_t)(offsetof(dx_t, k) + sizeof x->k) && x->magic == DX_MAGIC && x->tag == K2_TAG ? x->k : 0;
}
#endif
static int sy_kobjs(int fm1, sy_kobjs_t *o)
{
    uint8_t *x = sy_ob(fm1, OBJ_KX2, offsetof(kx2_t, m) + sizeof kx2.m);
    o->S = (settings_t *)sy_ob(fm1, OBJ_SETTINGS, sizeof(settings_t));
    o->ST = (steps_t *)sy_ob(fm1, OBJ_STEP, offsetof(steps_t, kpre));
    o->K2 = (km2_t *)sy_ob(fm1, OBJ_KMEM2, sizeof(km2_t));
    o->KL = (klab_obj_t *)sy_ob(fm1, OBJ_KLAB, sizeof(klab_obj_t));
    o->KF = (kfxm_t *)sy_ob(fm1, OBJ_KFXM, KFXM_OLD);   /* (an FM-1 before the chains and the wavetable: its kicks still) */
    o->W = !fm1 ? kfxm.kwv :             /* (the VST's: sy_vload has stored all, kfxm is what was saved) */
           sy_len[sy_at(OBJ_KFXM)] >= (int32_t)FM1_KFXM_LEN ? (kick_wv_t *)(sy_buf[sy_at(OBJ_KFXM)] + FM1_KFXM_WV) : 0;
    o->ME = !fm1 ? kfxm.kme : sy_len[sy_at(OBJ_KFXM)] >= (int32_t)(FM1_KFXM_ME + sizeof kfxm.kme) ?
            (kick_me_t *)(sy_buf[sy_at(OBJ_KFXM)] + FM1_KFXM_ME) : 0;
#if LB_KM2
    o->SR = fm1 ? sy_src(sy_buf[sy_at(OBJ_DX)], sy_len[sy_at(OBJ_DX)]) : sy_src(sy_vbuf[sy_at(OBJ_DX)], sy_vlen[sy_at(OBJ_DX)]);
#endif
    o->X = x ? (kick_x2_t *)(x + offsetof(kx2_t, m)) : 0;
    o->fm1 = fm1;
    o->S2 = (set2_t *)sy_ob(fm1, OBJ_KLAB, sizeof(klab_obj_t) + offsetof(set2_t, kps) + sizeof set2.kps);
    if (o->S2) {
        o->S2 = (set2_t *)((uint8_t *)o->S2 + sizeof(klab_obj_t));
        if (o->S2->magic != S2_MAGIC)
            o->S2 = 0;
    }
    o->P = 0;
    if (!fm1)
        o->P = kx2.px;                   /* (the VST's: sy_vload has stored all, kx2 is what was saved) */
    else if (x && sy_len[sy_at(OBJ_KX2)] >= (int32_t)FM1_KX2_PX && ((kx2_fm1_t *)x)->px_tag == PX_TAG)
        o->P = ((kx2_fm1_t *)x)->px;
    return o->S && o->ST && o->K2 && o->KL && o->KF && o->X;
}
static float *sy_kf(settings_t *S, uint32_t j, uint32_t i)   /* kfx_f's setting, in that settings' copy */
{
    return (float *)(void *)((uint8_t *)S + ((uint8_t *)kfx_f(j, i) - (uint8_t *)&set));
}
static void sy_kick_get(const sy_kobjs_t *o, uint32_t n, sy_kick_t *c)
{
    settings_t *S = o->S;
    uint32_t j, i, live = n == S->kslot % KICK_MEMS, a = n < KMEM_A;
    memset(c, 0, sizeof *c);             /* (its holes too: a kick read twice is the same block, byte for byte) */
    c->k = live ? S->kick : a ? S->kmem[n] : o->K2->kmem[n - KMEM_A];
    memcpy(c->ks, live ? S->ksyn : a ? S->ksmem[n] : o->K2->ksmem[n - KMEM_A], KS_N);
    if (live) {                          /* (the kick playing: its knobs in the settings, kx_put's order) */
        c->kx[0] = S->selk_asg, c->kx[1] = S->selk_asg2, c->kx[2] = S->csub;
        memcpy(c->kx + 3, S->kbass, 4);
        c->kx[7] = S->kmorph, c->kx[8] = S->kmorph_to;
        c->kxh = S->selk_hi;
        c->lab = o->KL->cur;
        for (j = 0; j < BRK_KFX_SLOTS; j++) {   /* (kfx_put's) */
            c->fx[j].b[0] = S->kfx[j].type, c->fx[j].b[1] = S->kfx[j].on;
            c->fx[j].b[2] = S->kfxx[j].type, c->fx[j].b[3] = S->kmbc[j].solo;
            for (i = 0; i < KFX_NF; i++)
                c->fx[j].v[i] = kfx_q(*sy_kf(S, j, i));
        }
        for (i = 0; i < 8u; i++)
            c->eq[i] = kfx_q(S->keq[i]);
    } else {
        memcpy(c->kx, a ? o->ST->kx[n] : o->K2->kx[n - KMEM_A], KX_N);
        c->kxh = a ? o->ST->kxh[n] : o->K2->kxh[n - KMEM_A];
        c->lab = a ? o->KL->mem[n] : o->K2->lab[n - KMEM_A];
        memcpy(c->fx, o->KF->k[n].s, sizeof c->fx);
        memcpy(c->eq, o->KF->k[n].eq, sizeof c->eq);
    }
    c->x2 = o->X[n];
    if (o->P)
        c->px = o->P[n];
    else
        memset(&c->px, 0, sizeof c->px);
    memset(&c->wr, 0, sizeof c->wr);
    memset(&c->ps, 0, sizeof c->ps);
    memset(c->skx, 0, sizeof c->skx);
    memset(&c->wv, 0, sizeof c->wv);
    if (o->W)
        c->wv = o->W[n];
    memset(&c->me, 0, sizeof c->me);
    if (o->ME)
        c->me = o->ME[n];
#if LB_KM2
    memset(&c->src, 0, sizeof c->src);
    if (o->SR)
        c->src = o->SR[n];
#endif
    if (o->S2) {
        c->wr = o->S2->kwr[n];
        c->ps = o->S2->kps[n];
        memcpy(c->skx, live ? o->S2->skx : o->S2->skxm[n], 4);
    }
}
/* (28 Dec 2026) AUTO GAIN's own notes, how loud each kick was heard (kps old[3], old[5]), written down by whoever plays it: a kick that is the FM-1's to
 * the last setting keeps the FM-1's, so what it is sent back is what it gave, whatever was heard here. put 0: its kicks, from its save, sy_buf;
 * 1: the save made for it, in sy_buf now */
static void sy_heard(int fm1, int put)
{
    static sy_kick_t was[KICK_MEMS];
    static uint8_t had;
    sy_kobjs_t o;
    uint32_t n;
    if (!put)
        had = 0u;
    if (!fm1 || (put && !had) || !sy_kobjs(1, &o) || !o.S2)
        return;
    for (n = 0; n < KICK_MEMS; n++) {
        static sy_kick_t c;
        uint8_t h[2];
        memset(put ? &c : &was[n], 0, sizeof c);
        sy_kick_get(&o, n, put ? &c : &was[n]);
        if (!put)
            continue;
        h[0] = was[n].ps.old[3], h[1] = was[n].ps.old[5];
        c.ps.old[3] = h[0], c.ps.old[5] = h[1];
        if (!memcmp(&c, &was[n], sizeof c))
            o.S2->kps[n].old[3] = h[0], o.S2->kps[n].old[5] = h[1];
    }
    had = (uint8_t)!put;
}
/* (28 Dec 2026) the machine's own, which nobody sets in the VST: what its clock follows (SYNC; the plugin writes the DAW's in its place at each block),
 * where its tutorial is, BEGINNER, WHAT'S NEW seen: an FM-1 sent everything keeps its own. put 0: from its save, sy_buf; 1: into the one made for it */
static void sy_marks(int fm1, int put)
{
    static uint8_t w[4], had;            /* (had: 1 the clock's, 2 the two others, 4 the news') */
    settings_t *S = (settings_t *)sy_ob(1, OBJ_SETTINGS, offsetof(settings_t, clk_in) + 1u);
    uint8_t *b = sy_ob(1, OBJ_KLAB, sizeof(klab_obj_t) + offsetof(set2_t, news) + 1u);
    set2_t *s2 = b && ((set2_t *)(b + sizeof(klab_obj_t)))->magic == S2_MAGIC ? (set2_t *)(b + sizeof(klab_obj_t)) : 0;
    if (!put) {
        had = 0u;
        if (fm1 && S)
            w[0] = S->clk_in, had = 1u;
        if (fm1 && sy_ob(1, OBJ_SETTINGS, offsetof(settings_t, tut) + 1u))
            w[1] = S->tut, w[2] = S->novice, had |= 2u;
        if (fm1 && s2)
            w[3] = s2->news, had |= 4u;
        return;
    }
    if (S && had & 1u)
        S->clk_in = w[0];
    if (S && had & 2u)
        S->tut = w[1], S->novice = w[2];
    if (s2 && had & 4u)
        s2->news = w[3];
}
static int sy_any(const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        if (*b++)
            return 1;
    return 0;
}
static void sy_kick_put(sy_kobjs_t *o, uint32_t n, const sy_kick_t *c)
{
    settings_t *S = o->S;
    uint32_t j, i, a = n < KMEM_A;
    if (a) {
        S->kmem[n] = c->k;
        memcpy(S->ksmem[n], c->ks, KS_N);
        memcpy(o->ST->kx[n], c->kx, KX_N);
        o->ST->kxh[n] = c->kxh;
        o->KL->mem[n] = c->lab;
    } else {
        o->K2->kmem[n - KMEM_A] = c->k;
        memcpy(o->K2->ksmem[n - KMEM_A], c->ks, KS_N);
        memcpy(o->K2->kx[n - KMEM_A], c->kx, KX_N);
        o->K2->kxh[n - KMEM_A] = c->kxh;
        o->K2->lab[n - KMEM_A] = c->lab;
    }
    memcpy(o->KF->k[n].s, c->fx, sizeof c->fx);
    memcpy(o->KF->k[n].eq, c->eq, sizeof c->eq);
    o->X[n] = c->x2;
    if (!o->P && o->fm1 && sy_px_any(&c->px, 1u)) {   /* (an FM-1 image before 0.9.82: its kx2 made longer, the others' off) */
        int k = sy_at(OBJ_KX2);
        kx2_fm1_t *x = (kx2_fm1_t *)sy_buf[k];
        memset((uint8_t *)x + sy_len[k], 0, FM1_KX2_PX - (uint32_t)sy_len[k]);
        x->px_tag = PX_TAG;
        sy_len[k] = (int32_t)FM1_KX2_PX;
        o->P = x->px;
    }
    if (o->P)
        o->P[n] = c->px;
    if (!o->W && o->fm1 && KICK_WV_ON(&c->wv)) {   /* (an FM-1 image before 0.9.129: its kfxm made longer, the rest 0) */
        int k = sy_at(OBJ_KFXM);
        memset(sy_buf[k] + sy_len[k], 0, FM1_KFXM_WVSIZE - (uint32_t)sy_len[k]);
        sy_len[k] = (int32_t)FM1_KFXM_WVSIZE;
        o->W = (kick_wv_t *)(sy_buf[k] + FM1_KFXM_WV);
    }
    if (o->W)
        o->W[n] = c->wv;
    if (!o->ME && o->fm1 && sy_any(&c->me, sizeof c->me)) {   /* (an FM-1 image before 19 Dec 2026's: longer, the rest 0) */
        int k = sy_at(OBJ_KFXM);
        uint32_t was = (uint32_t)sy_len[k] < FM1_KFXM_ME ? (uint32_t)sy_len[k] : FM1_KFXM_ME;
        memset(sy_buf[k] + was, 0, FM1_KFXM_MESIZE - was);
        sy_len[k] = (int32_t)FM1_KFXM_MESIZE;
        o->ME = (kick_me_t *)(sy_buf[k] + FM1_KFXM_ME);
        o->W = (kick_wv_t *)(sy_buf[k] + FM1_KFXM_WV);
    }
    if (o->ME)
        o->ME[n] = c->me;
#if LB_KM2
    if (!o->SR && o->fm1 && sy_any(&c->src, sizeof c->src)) {   /* (an FM-1 before MOTEUR 2: its object longer; that
                                          * firmware reads the drums' bars and lets the rest be) */
        int k = sy_at(OBJ_DX);
        dx_t *x = (dx_t *)sy_buf[k];
        if (sy_len[k] >= (int32_t)DX_OLD && x->magic == DX_MAGIC) {
            memset((uint8_t *)x + DX_OLD, 0, sizeof *x - DX_OLD);
            x->tag = K2_TAG;
            sy_len[k] = (int32_t)sizeof *x;
            o->SR = x->k;
        }
    }
    if (o->SR)
        o->SR[n] = c->src;
#endif
    if (o->S2) {
        o->S2->kwr[n] = c->wr;
        o->S2->kps[n] = c->ps;
        memcpy(o->S2->skxm[n], c->skx, 4);
        if (n == S->kslot % KICK_MEMS)
            memcpy(o->S2->skx, c->skx, 4);
    }
    if (n == S->kslot % KICK_MEMS) {     /* the kick playing there: it becomes this one (its volume kept: kick_mem_go) */
        float vol = S->kick.volume;
        S->kick = c->k;
        S->kick.volume = vol;
        memcpy(S->ksyn, c->ks, KS_N);
        S->selk_asg = c->kx[0], S->selk_asg2 = c->kx[1], S->csub = c->kx[2];
        memcpy(S->kbass, c->kx + 3, 4);
        S->kmorph = c->kx[7], S->kmorph_to = c->kx[8];
        S->selk_hi = c->kxh;
        o->KL->cur = c->lab;
        for (j = 0; j < BRK_KFX_SLOTS; j++) {   /* (kfx_get's) */
            S->kfx[j].type = c->fx[j].b[0] < BRK_NFXT ? c->fx[j].b[0] : FXT_EMPTY;
            S->kfx[j].on = c->fx[j].b[1];
            S->kfxx[j].type = c->fx[j].b[2];
            S->kmbc[j].solo = c->fx[j].b[3];
            for (i = 0; i < KFX_NF; i++)
                *sy_kf(S, j, i) = (float)c->fx[j].v[i] * (1.0f / 65535.0f);
        }
        for (i = 0; i < 8u; i++)
            S->keq[i] = (float)c->eq[i] * (1.0f / 65535.0f);
    }
}
static const char *sy_kick_name(const sy_kick_t *c, uint32_t n)
{
    uint32_t p = c->lab.pre ? (uint32_t)(c->lab.pre - 1u) : n % KICK_PRESETS_MEM;
    return p < KICK_PRESETS ? KICK_PRESET_NAME[p] : "";
}

/* (25 Dec 2026, the new LOAF BREAKER) a kick in words: one that MAKE made, its BASE and its DIRT, each read back from the settings MAKE's lists
 * write (make2.c; one turned by hand since: OWN), else the built-in it came from, as before. st: where each of its stores is, in make2.c's
 * order (MS_KICK ..). A new FM-1's KICK 12-20 are made ones: their save names the built-in under them.
 * (29 Dec 2026, FLEXOR's pictures: TERROR + HEAVY, its END and its DRIVE turned, was TERROR + OWN with HEAVY lit, its HIT too: ROTTERDAM, the
 * built-in under it.) A few settings turned by hand, it keeps its name: off, how many of the half's own may differ */
#define SY_NEAR 3u
static uint32_t sy_half(const uint8_t *const *st, uint32_t h, uint32_t off)   /* h 0 the BASE, 1 the DIRT: 1 + its place in the list, 0 none of them */
{
    uint32_t best = 0, least = off + 1u;
    const uint8_t *t = h ? MK_DIRT : MK_BASE;
    const uint16_t *at = h ? MK_DIRT_AT : MK_BASE_AT;
    uint32_t n, f, lo = h ? MKB_N : 0u, hi = h ? MK_N : MKB_N;
    for (n = 0; n < MK_NB(h); n++) {
        int16_t want[MK_N];
        uint32_t bad = 0;
        for (f = lo; f < hi; f++)
            want[f] = MK[f].st & MK_MID ? 50 : 0;
        for (f = at[n]; f < at[n + 1u]; f += 2u)
            want[t[f]] = (int8_t)t[f + 1u];
        for (f = lo; f < hi && bad < least; f++) {
            const uint8_t *p = st[MK[f].st & 15u] + MK[f].off;
            if ((f == MKB_RBST || f == MKB_RBCV) && !st[MS_BASS][1])
                continue;                /* (REV BASS OFF: its START and its CURVE where they rest) */
            if (MK[f].st & MK_F) {
                float v, w = (float)want[f] * 0.01f;
                memcpy(&v, p, 4);
                bad += v - w > 0.003f || w - v > 0.003f;
            } else
                bad += *p != (uint8_t)want[f];
        }
        if (bad < least)
            best = n + 1u, least = bad;
    }
    return best;
}
static void sy_kick_words(const uint8_t *const *st, const char *built, char *o, uint32_t cap)
{
    uint32_t b = sy_half(st, 0u, 0u), d = sy_half(st, 1u, 0u), nb = b ? b : sy_half(st, 0u, SY_NEAR), nd = d ? d : sy_half(st, 1u, SY_NEAR);
    if (b || d > 1u || (nb && nd > 1u))  /* (made for sure, or near one on both sides) */
        b = nb, d = nd;
    const kick_src_t *q = (const kick_src_t *)(const void *)st[MS_SRC];
    if (b || d > 1u)                     /* (a DIRT at CLEAN by itself: any kick with none) */
        snprintf(o, cap, "%s + %s", b ? MK_BASE_NAME[b - 1u] : "OWN", d ? MK_DIRT_NAME[d - 1u] : "OWN");
    else
        snprintf(o, cap, "%s", q->sub || q->punch || q->hit ? "OWN" : built);
}
static void sy_kick_said(const sy_kick_t *c, uint32_t n, char *o, uint32_t cap)   /* (memory n of a save) */
{
    float eq[8];
    const uint8_t *const st[MS_N] = {(const uint8_t *)&c->k, (const uint8_t *)c->ks, (const uint8_t *)&c->lab, (const uint8_t *)&c->x2,
                                     (const uint8_t *)&c->px, (const uint8_t *)&c->wr, (const uint8_t *)&c->ps, (const uint8_t *)&c->wv,
                                     (const uint8_t *)&c->me, (const uint8_t *)&c->src, (const uint8_t *)eq, c->kx + 2, c->kx + 3, c->kx + 7};
    uint32_t i;
    for (i = 0; i < 8u; i++)
        eq[i] = (float)c->eq[i] * (1.0f / 65535.0f);
    sy_kick_words(st, sy_kick_name(c, n), o, cap);
}

/* a pattern whole: its steps, the kick's notes past its 38th step, the drums' HITS, each drum step's own, the drums'
 * bars 3-4. Where: the group in RAM's in the patterns' and steps' objects (and its own, when saved), another group's
 * in its own three (none saved: its 16 empty), the bars 3-4 in OBJ_DX */
typedef struct {
    pat_t p;
    uint8_t kn[13], hits[NDRUMS_SAVED], b[STEPB_N];
    uint16_t dx[6];
    uint8_t has_dx;
    uint8_t sck, scb, has_sc;            /* (24 Dec 2026's kfxm.sck, scb: its own KICK, a memory's number as pbp's below, and its own
                                          * BREAK, that side's number, translated) */
    uint8_t pbp, has_pbp;                /* (3 Dec 2026's set2.pbp: the pattern's BRK SEQ pattern, 1 + its code, 0 none; as
                                          * SEL + SEQ copies it with the pattern, seq.c clip_pbp. A code as both sides read it:
                                          * BP1-BP16 the side's own, as a track's items name its patterns) */
} sy_pat_t;
static set2_t *sy_s2pbp(int fm1)         /* that side's set2 when it holds pbp (an FM-1 before 3 Dec 2026's: 0) */
{
    uint8_t *b = sy_ob(fm1, OBJ_KLAB, sizeof(klab_obj_t) + offsetof(set2_t, pbp) + sizeof set2.pbp);
    set2_t *s2 = b ? (set2_t *)(b + sizeof(klab_obj_t)) : 0;
    return s2 && s2->magic == S2_MAGIC ? s2 : 0;
}
static uint8_t *sy_sc(int fm1)           /* that side's patterns' own KICK [0..63] and BREAK [64..127] (an FM-1 before 24 Dec
                                          * 2026's: 0; the VST's in place, as its WAVE) */
{
    int k = sy_at(OBJ_KFXM);
    return !fm1 ? kfxm.sck : sy_len[k] >= (int32_t)FM1_KFXM_SIZE ? sy_buf[k] + FM1_KFXM_SC : 0;
}
static void sy_pat_blank(sy_pat_t *c)    /* (grp_blank's) */
{
    uint32_t k;
    memset(c, 0, sizeof *c);
    for (k = 0; k < PAT_STEPS; k++)
        c->p.st[k][0] = 1u;
    c->p.st[6][3] = 27u;
}
static int sy_pat_get(int fm1, uint32_t P, sy_pat_t *c)   /* 1: found (0: never saved there, an empty one) */
{
    const settings_t *S = (const settings_t *)sy_ob(fm1, OBJ_SETTINGS, sizeof(settings_t));
    uint32_t g = P / NPAT % NGRP, i = P % NPAT;
    uint8_t *pa = sy_ob(fm1, OBJ_PAT, sizeof(pats_t)), *st = sy_ob(fm1, OBJ_STEP, offsetof(steps_t, tb));
    uint8_t *pg = sy_ob(fm1, OBJ_PG0 + g, sizeof pats.p), *kg = sy_ob(fm1, OBJ_KG0 + g, KH_SIZE);
    uint8_t *sg = sy_ob(fm1, OBJ_SG0 + g, sizeof steps.b), *dxo = sy_ob(fm1, OBJ_DX, DX_OLD);
    int found = 0;
    sy_pat_blank(c);
    if (S && S->pgrp % NGRP == g && pa && st) {   /* (the group in RAM: the patterns' and steps' objects) */
        const pats_t *A = (const pats_t *)pa;
        c->p = A->p[i];
        memcpy(c->kn, A->kn[i], 13);
        memcpy(c->hits, A->hits[i], NDRUMS_SAVED);
        memcpy(c->b, ((const steps_t *)st)->b[i], STEPB_N);
        found = 1;
    } else if (pg && kg && sg) {
        c->p = ((const pat_t *)pg)[i];
        memcpy(c->kn, kg + i * 13u, 13);
        memcpy(c->hits, kg + sizeof pats.kn + i * NDRUMS_SAVED, NDRUMS_SAVED);
        memcpy(c->b, sg + i * STEPB_N, STEPB_N);
        found = 1;
    }
    if (dxo && ((const dx_t *)dxo)->magic == DX_MAGIC) {
        memcpy(c->dx, ((const dx_t *)dxo)->b[g][i], sizeof c->dx);
        c->has_dx = 1;
    }
    {
        const set2_t *s2 = sy_s2pbp(fm1);
        const uint8_t *q = sy_sc(fm1);
        if (s2)
            c->pbp = s2->pbp[P % 64u], c->has_pbp = 1;
        if (q)
            c->sck = q[P % NPAT_ALL], c->scb = q[NPAT_ALL + P % NPAT_ALL], c->has_sc = 1;
    }
    return found;
}
static int sy_grow(int fm1, uint32_t id, uint32_t n)   /* an object the other side never saved: made, blank (1 done) */
{
    int k = sy_at(id);
    if (k < 0)
        return 0;
    if (fm1) {
        if (!sy_len[k]) memset(sy_buf[k], 0, n), sy_len[k] = (int32_t)n;
        return sy_len[k] >= (int32_t)n;
    }
    if (!sy_vlen[k]) memset(sy_vbuf[k], 0, n), sy_vlen[k] = (int32_t)n;
    return sy_vlen[k] >= (int32_t)n;
}
static void sy_pat_put(int fm1, uint32_t P, const sy_pat_t *c)
{
    const settings_t *S = (const settings_t *)sy_ob(fm1, OBJ_SETTINGS, sizeof(settings_t));
    uint32_t g = P / NPAT % NGRP, i = P % NPAT, j;
    uint8_t *pa = sy_ob(fm1, OBJ_PAT, sizeof(pats_t)), *st = sy_ob(fm1, OBJ_STEP, offsetof(steps_t, tb)), *pg, *kg, *sg, *dxo;
    if (S && S->pgrp % NGRP == g && pa && st) {
        pats_t *A = (pats_t *)pa;
        A->p[i] = c->p;
        memcpy(A->kn[i], c->kn, 13);
        memcpy(A->hits[i], c->hits, NDRUMS_SAVED);
        memcpy(((steps_t *)st)->b[i], c->b, STEPB_N);
    }
    if (!(S && S->pgrp % NGRP == g) && !sy_ob(fm1, OBJ_PG0 + g, sizeof pats.p)) {   /* (a group never saved there:
                                          * its 16 empty, then this one) */
        sy_pat_t e;
        sy_pat_blank(&e);
        sy_grow(fm1, OBJ_PG0 + g, sizeof pats.p);
        sy_grow(fm1, OBJ_KG0 + g, KH_SIZE);
        sy_grow(fm1, OBJ_SG0 + g, sizeof steps.b);
        pg = sy_ob(fm1, OBJ_PG0 + g, sizeof pats.p);
        for (j = 0; pg && j < NPAT; j++)
            ((pat_t *)pg)[j] = e.p;
    }
    pg = sy_ob(fm1, OBJ_PG0 + g, sizeof pats.p);
    kg = sy_ob(fm1, OBJ_KG0 + g, KH_SIZE);
    sg = sy_ob(fm1, OBJ_SG0 + g, sizeof steps.b);
    if (pg && kg && sg) {                /* (its own, the group's) */
        ((pat_t *)pg)[i] = c->p;
        memcpy(kg + i * 13u, c->kn, 13);
        memcpy(kg + sizeof pats.kn + i * NDRUMS_SAVED, c->hits, NDRUMS_SAVED);
        memcpy(sg + i * STEPB_N, c->b, STEPB_N);
    }
    dxo = sy_ob(fm1, OBJ_DX, DX_OLD);
    if (dxo && ((dx_t *)dxo)->magic == DX_MAGIC && c->has_dx)
        memcpy(((dx_t *)dxo)->b[g][i], c->dx, sizeof c->dx);
    {
        set2_t *s2 = sy_s2pbp(fm1);
        uint8_t *q = sy_sc(fm1);
        if (s2 && c->has_pbp)
            s2->pbp[P % 64u] = c->pbp;
        if (q && c->has_sc) {
            q[P % NPAT_ALL] = c->sck;
            q[NPAT_ALL + P % NPAT_ALL] = (uint8_t)(c->scb ? sy_map(c->scb - 1u, fm1 ? 0 : 1) + 1u : 0u);
        }
    }
}
static int sy_pat_used(const sy_pat_t *c)   /* (notes on it: the drums' bars 1-2, the break's steps not LOOP) */
{
    uint32_t k;
    for (k = 0; k < 3u; k++)
        if (c->p.lane[k])
            return 1;
    for (k = 0; k < PAT_STEPS; k++)
        if (c->p.st[k][0] != 1u || c->p.st[k][1])
            return 1;
    return 0;
}

/* a track: its items, their loops, its end; each item's break (translated), its kick */
typedef struct {
    track_t t;
    uint8_t tb[TRK_ITEMS], tk[TRK_ITEMS];
} sy_trk_t;
static int sy_trk_get(int fm1, uint32_t t, sy_trk_t *c)
{
    uint8_t *pa = sy_ob(fm1, OBJ_PAT, offsetof(pats_t, mem)), *st = sy_ob(fm1, OBJ_STEP, offsetof(steps_t, kxh));
    if (!pa || !st)
        return 0;
    c->t = ((const pats_t *)pa)->trk[t % NTRACKS];
    memcpy(c->tb, ((const steps_t *)st)->tb[t % NTRACKS], TRK_ITEMS);
    memcpy(c->tk, ((const steps_t *)st)->tk[t % NTRACKS], TRK_ITEMS);
    return 1;
}
static void sy_trk_put(int fm1, uint32_t t, sy_trk_t *c)
{
    uint8_t *pa = sy_ob(fm1, OBJ_PAT, offsetof(pats_t, mem)), *st = sy_ob(fm1, OBJ_STEP, offsetof(steps_t, kxh));
    uint32_t i;
    if (!pa || !st)
        return;
    for (i = 0; i < TRK_ITEMS; i++) {    /* (a pattern item's break: the other side's number) */
        uint32_t it = c->t.it[i];
        if (it != TI_END && it != TI_DROP && it != TI_GAP && c->tb[i])
            c->tb[i] = (uint8_t)(sy_map(c->tb[i] - 1u, fm1 ? 0 : 1) + 1u);
    }
    ((pats_t *)pa)->trk[t % NTRACKS] = c->t;
    memcpy(((steps_t *)st)->tb[t % NTRACKS], c->tb, TRK_ITEMS);
    memcpy(((steps_t *)st)->tk[t % NTRACKS], c->tk, TRK_ITEMS);
}
static int sy_trk_len(const sy_trk_t *c)
{
    int i = 0;
    while (i < (int)TRK_ITEMS && c->t.it[i] != TI_END)
        i++;
    return i;
}

/* one pick: from one side to the other (fm1: 1 into the FM-1's, 0 into the VST's) */
/* (28 Dec 2026: the rest of a save by its pieces, lbfm1.c) */
static uint32_t pz_mask(const lb_pick_t *p, int np);
static void pz_keep(void);
static int pz_into(int fm1, uint32_t mask);
static void pz_take(uint32_t mask);
static void pz_said(uint32_t mask);
static int sy_pick(const lb_pick_t *p, int fm1)
{
    if (p->kind == LB_PICK_KICK) {
        sy_kobjs_t a, b;
        sy_kick_t c;
        if (p->from >= KICK_MEMS || p->to >= KICK_MEMS || !sy_kobjs(!fm1, &a) || !sy_kobjs(fm1, &b))
            return 0;
        sy_kick_get(&a, p->from, &c);
        sy_kick_put(&b, p->to, &c);
        return 1;
    }
    if (p->kind == LB_PICK_PATTERN) {
        sy_pat_t c;
        if (p->from >= NPAT_ALL || p->to >= NPAT_ALL)
            return 0;
        sy_pat_get(!fm1, p->from, &c);
        sy_pat_put(fm1, p->to, &c);
        return 1;
    }
    if (p->kind == LB_PICK_TRACK) {
        sy_trk_t c;
        if (p->from >= NTRACKS || p->to >= NTRACKS || !sy_trk_get(!fm1, p->from, &c))
            return 0;
        sy_trk_put(fm1, p->to, &c);
        return 1;
    }
    return p->kind == LB_PICK_PIECE && p->from < LB_PIECES;   /* (done before the others, or after: pz_into) */
}

/* what a side holds, for choosing: img an FM-1 backup, or 0 the VST's own */
int lb_fm1_list(const uint8_t *img, uint32_t n, lb_list_t *o)
{
    sy_kobjs_t k;
    uint32_t i;
    int side = img != 0;
    memset(o, 0, sizeof *o);
    if (img) {
        int r = sy_parse(img, n);
        if (r)
            return r;
    } else
        sy_vload();
    if (sy_kobjs(side, &k))
        for (i = 0; i < KICK_MEMS; i++) {
            sy_kick_t c;
            sy_kick_get(&k, i, &c);
            sy_kick_said(&c, i, o->kick[i], sizeof o->kick[i]);
            o->kick_live = (int)(k.S->kslot % KICK_MEMS);
        }
    for (i = 0; i < NPAT_ALL; i++) {
        sy_pat_t c;
        o->pat[i] = (uint8_t)(sy_pat_get(side, i, &c) ? 1u + (uint32_t)sy_pat_used(&c) : 0u);
    }
    for (i = 0; i < NTRACKS; i++) {
        sy_trk_t c;
        o->trk[i] = (uint8_t)(sy_trk_get(side, i, &c) ? sy_trk_len(&c) : 0);
    }
    return 0;
}

int lb_fm1_owns(const uint8_t *img, uint32_t n)
{
    return sy_parse(img, n) ? 0 : (sy_sc(1) != 0) | (sy_s2pbp(1) != 0) << 1;
}

/* VST -> FM-1: the picks written into an FM-1 backup (fetched just before), the rest of it as it was: the new image
 * (to send back with a restore); its length, 0 failed (report: why) */
uint32_t lb_fm1_put(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, uint8_t *out, uint32_t cap, char *report,
                    uint32_t rcap)
{
    int i, done = 0;
    char t[48];
    const uint32_t mask = pz_mask(p, np);
    if (mask) {                          /* (its pieces: out of the whole save made for that FM-1) */
        if (!lb_fm1_export_for(fm1, n, out, cap, report, rcap))
            return 0;
        pz_keep();
    }
    sy_rep = report, sy_repn = rcap, report[0] = 0;
    if (sy_parse(fm1, n)) {
        sy_say("THE FM-1'S BACKUP: DAMAGED OR NOT ONE.");
        return 0;
    }
    sy_vload();
    sy_who(1);
    for (i = 0; i < np; i++)
        done += sy_pick(&p[i], 1);
    if (mask && !pz_into(1, mask)) {
        sy_say("THE FM-1'S FIRMWARE IS TOO OLD FOR THESE PIECES: SEND EVERYTHING, OR UPDATE IT.");
        return 0;
    }
    snprintf(t, sizeof t, "%d SENT, THE REST OF THE FM-1 AS IT WAS.", done);
    sy_say(t);
    if (mask)
        pz_said(mask);
    return sy_build(out, cap);
}

/* FM-1 -> VST: the picks from an FM-1 backup into the VST's store (then the plugin boots a fresh core from
 * lb_flash_get's image, as after lb_fm1_import): the picks taken, -1 not a backup */
int lb_fm1_take(const uint8_t *fm1, uint32_t n, const lb_pick_t *p, int np, char *report, uint32_t rcap)
{
    int i, done = 0;
    uint32_t k;
    char t[48];
    sy_rep = report, sy_repn = rcap, report[0] = 0;
    if (sy_parse(fm1, n))
        return -1;
    sy_vload();
    sy_who(1);
    if (pz_mask(p, np)) {                /* (its pieces first: they need its save as the VST numbers its breaks) */
        pz_take(pz_mask(p, np));
        if (sy_parse(fm1, n))
            return -1;
        sy_who(1);
    }
    for (i = 0; i < np; i++)
        done += sy_pick(&p[i], 0);
    for (k = 0; k < SY_N; k++) {
        if (SY_OBJS[k] == OBJ_KX2) {     /* (the kicks' part of kx2, the VST's own layout past it: in place, saved) */
            if (sy_vlen[k] >= (int32_t)(offsetof(kx2_t, m) + sizeof kx2.m))
                memcpy(kx2.m, sy_vbuf[k] + offsetof(kx2_t, m), sizeof kx2.m);
            kx2_save();
        } else if (SY_OBJS[k] == OBJ_KFXM)
            sy_kfxm_vsave(sy_vbuf[k], sy_vlen[k]);
        else if (sy_vlen[k] > 0)
            plat_store_save(SY_OBJS[k], sy_vbuf[k], (uint32_t)sy_vlen[k]);
    }
    snprintf(t, sizeof t, "%d TAKEN FROM THE FM-1.", done);
    sy_say(t);
    return done;
}

/* ---- one kick as a blob (FLEXOR: "écouter sur le PC les kicks de la machine ... importer des kicks de la machine, les
 * nommer et les ranger"): the plugin keeps them in its library, each a file; "LBK1", its size, the kick whole ---- */
#define SY_KBLOB_MAGIC 0x314B424Cu       /* "LBK1" */
uint32_t lb_kick_size(void) { return 8u + (uint32_t)sizeof(sy_kick_t); }
static int sy_kblob_ok(const uint8_t *b)
{
    return sy_r32(b) == SY_KBLOB_MAGIC &&
           (sy_r32(b + 4) == sizeof(sy_kick_t) || sy_r32(b + 4) == SY_KOLD4 || sy_r32(b + 4) == SY_KOLD3 || sy_r32(b + 4) == SY_KOLD2 ||
            sy_r32(b + 4) == SY_KOLD);
}
static void sy_kblob_get(const uint8_t *b, sy_kick_t *c)   /* (an older blob: its PRE EQ and SUB SPLIT off before
                                          * 0.9.82's, its WRECK, HARMONICS, MB DRIVE, DRIVE ENV before 5 Dec 2026's) */
{
    uint32_t n = sy_r32(b + 4);
    memset(c, 0, sizeof *c);
    memcpy(c, b + 8, n == sizeof *c ? n : n == SY_KOLD4 ? offsetof(sy_kick_t, me) : n == SY_KOLD3 ? offsetof(sy_kick_t, wv) :
                     n == SY_KOLD2 ? offsetof(sy_kick_t, wr) : offsetof(sy_kick_t, px));
}
/* kick memory k (0..19) of an FM-1 backup (img) or the VST (img 0) as a blob: 1 done */
int lb_kick_read(const uint8_t *img, uint32_t n, int k, uint8_t *blob)
{
    sy_kobjs_t o;
    sy_kick_t c;
    int side = img != 0;
    if (k < 0 || k >= (int)KICK_MEMS)
        return 0;
    if (img ? sy_parse(img, n) != 0 : (sy_vload(), 0))
        return 0;
    if (!sy_kobjs(side, &o))
        return 0;
    memset(&c, 0, sizeof c);             /* (28 Dec 2026: the bytes past its last field, never set: two equal kicks, two equal blobs) */
    sy_kick_get(&o, (uint32_t)k, &c);
    sy_w32(blob, SY_KBLOB_MAGIC);
    sy_w32(blob + 4, sizeof c);
    memcpy(blob + 8, &c, sizeof c);
    return 1;
}
/* blobs into an FM-1 backup's kick memories (to[i] 0..19): the new image's length, 0 failed */
uint32_t lb_fm1_put_kicks(const uint8_t *fm1, uint32_t n, const uint8_t *blobs, const uint8_t *to, int nk, uint8_t *out,
                          uint32_t cap)
{
    sy_kobjs_t o;
    int i;
    if (sy_parse(fm1, n) || !sy_kobjs(1, &o))
        return 0;
    for (i = 0; i < nk; i++) {
        const uint8_t *b = blobs + (uint32_t)i * lb_kick_size();
        sy_kick_t c;
        if (!sy_kblob_ok(b) || to[i] >= KICK_MEMS)
            continue;
        sy_kblob_get(b, &c);
        sy_kick_put(&o, to[i], &c);
    }
    return sy_build(out, cap);
}
/* blobs into the VST's kick memories, its store (then a fresh core, as after lb_fm1_take): how many */
int lb_vst_put_kicks(const uint8_t *blobs, const uint8_t *to, int nk)
{
    sy_kobjs_t o;
    int i, done = 0;
    uint32_t k;
    sy_vload();
    if (!sy_kobjs(0, &o))
        return 0;
    for (i = 0; i < nk; i++) {
        const uint8_t *b = blobs + (uint32_t)i * lb_kick_size();
        sy_kick_t c;
        if (!sy_kblob_ok(b) || to[i] >= KICK_MEMS)
            continue;
        sy_kblob_get(b, &c);
        sy_kick_put(&o, to[i], &c);
        done++;
    }
    for (k = 0; k < SY_N; k++) {
        if (SY_OBJS[k] == OBJ_KX2) {
            memcpy(kx2.m, sy_vbuf[k] + offsetof(kx2_t, m), sizeof kx2.m);
            kx2_save();
        } else if (SY_OBJS[k] == OBJ_KFXM)
            sy_kfxm_vsave(sy_vbuf[k], sy_vlen[k]);
        else if (sy_vlen[k] > 0)
            plat_store_save(SY_OBJS[k], sy_vbuf[k], (uint32_t)sy_vlen[k]);
    }
    return done;
}
