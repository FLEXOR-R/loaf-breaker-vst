/* The one window's settings (28 Dec 2026): see lbcore.h, ABI 37. Compiled with the firmware (lbcore.c includes it last): its functions called, none of its files
 * changed. A setting is visited as lb_x_read's is: lb_x_enter puts its page in hand unseen, lb_x_leave gives the player's back. */

/* ---- a look ahead: the state kept (what one core hands to another, lbtwin.c: all but the break's sound, the DELAY's line and the flash image, which no
 * knob writes), walked in, then put back to the last byte. In lb_snapbuf, there since lb_init: the audio thread asks for no memory ---- */
static int wn_keep(void)
{
    uint8_t *b;
    int i;
    if (!lb_snap_ready())
        return 0;
    if (!tw_ready()) {                   /* (not linked as it must be: all of it) */
        snap_take(lb_snapbuf);
        return 1;
    }
    b = lb_snapbuf;
    SNAP_BAR();
    for (i = 0; i < tw_n; i++) {
        memcpy(b, tw_part[i].at, tw_part[i].n);
        b += tw_part[i].n;
    }
    return 1;
}
static void wn_back(void)
{
    const uint8_t *b = lb_snapbuf;
    int i;
    if (!tw_ready()) {
        snap_put(lb_snapbuf);
        return;
    }
    SNAP_BAR();
    for (i = 0; i < tw_n; i++) {         /* (the table and the buffer's own address are in it: the same bytes) */
        memcpy(tw_part[i].at, b, tw_part[i].n);
        b += tw_part[i].n;
    }
    SNAP_BAR();
}
#define X_THERE 2e-4f                    /* (two gauges the same: one worked out going up, the other going down) */
#define X_NONE(f) ((f) < -0.5f)          /* (a gauge there is none of: -1. COLOUR in the tempo reads a hair under 0) */
static float x_gauge(float f) { return X_NONE(f) ? -1.0f : f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f; }

/* ---- what the FM-1 says ---- */
#define K_(p, k) (uint8_t)((p) * 4u + (k) - 1u)   /* (ui/kickpage.c's, which ui/ovl.c takes for its own and gives up) */
/* its words where they name one of its buttons or knobs: no such thing in a window; and those longer than they need */
static const char *x_plain(const char *w)
{
    static const char *const T[][2] = {{FX_OFF, "THIS EFFECT IS OFF"}, {SP_MUTED, "THE EFFECTS ARE MUTED"}, {SP_FADER, "THE FX FADER IS AT 0"},
        {FX_NONE, "PICK AN EFFECT FOR THIS SLOT"}, {NH_BARS, "BUILD HAS NO BARS"}, {NH_GAP, "BUILD HAS NO GAP"}, {NH_CHAOS, "CHAOS IS OFF"},
        {NH_FILL, "FILL IS OFF"}, {KY_FIRST, "PICK THE LAYOUT YOURS FIRST"}, {KQ_BASE, "BASE STAYS AS IT IS: PICK A BANK"},
        {DP_LINE, "A BUILD, THEN THE DROP"}, {KN_LINE, "WHAT THE FOUR KNOBS TURN WITH SEL OR REC"}, {CH_NEVER, "IT NEVER COMES"}, {"THE VOICE ALWAYS PLAYS: K4", "THE VOICE ALWAYS PLAYS"},
        /* (29 Dec 2026) "TYPE IS OFF": whose? On the FM-1 its page says it. In a window, the name over that column */
        {"LEVEL IS OFF", "TOK IS OFF"}, {"TYPE IS OFF", "WRECK IS OFF"}, {"MODE IS OFF", "ENV IS OFF"}, {"ATTACK IS OFF", "ATTACK FROM IS OFF"}, {"X FREQ IS OFF", "XSUB IS OFF"},
        {"DB IS AT 0", "THIS BAND IS AT 0 DB"}, {NH_AMOUNT, "CROSS IS OFF"}, {NH_WHEN, "BRK MIX IS OFF: WHEN SWITCHES IT ON"}, {NH_FLT, "NO FILTER IS ON, BREAK NOR DRUMS"},
        {CN_PLAYS, "A CHAIN PLAYS ONCE IT HAS 4 PATTERNS, OR 8"}, {"TURN BREAK FIRST", "PICK A BREAK FIRST"}, {"NO LAB IN THIS SOUND YET", "NOTHING IS MADE YET: PRESS MAKE"},
        {NH_DFX, "THIS DROP HAS NO EFFECT"}, {NH_ROOM, "THE GAP TAKES THE WHOLE BUILD"}, {NH_NOK, "NO KICK ROLLS IN THIS BUILD"}, {NH_ONE, "NOTHING COMES BY CHANCE"},
        {DP_EMPTY, "NOBODY WROTE ANYTHING THERE"}, {DP_LAST, "ONE STAYS IN"},
        {"THE VERY END. CLIP'S PUSH: IN MORE", "THE VERY END"}};
    size_t i;
    for (i = 0; w && i < sizeof T / sizeof T[0]; i++)
        if (!strcmp(w, T[i][0]))
            return T[i][1];
    return w ? w : "";
}
/* an old part of the KICK's by its number (0..51): the page that has that setting today, which says it. p: its page; the knob there, -1 none */
static int x_today(uint32_t a, uint32_t *p)
{
    uint32_t q, k;
    for (q = 0; q < KD_N; q++)
        for (k = 0; k < 4u; k++)
            if (q != KD_MORE && kp_addr(q, k) == a)
                return (*p = q, (int)k);
    for (q = 0; q < MR_N; q++)
        for (k = 0; k < 3u; k++)
            if (MR_K[q][k] == a)
                return (mr_at = (uint8_t)q, *p = KD_MORE, (int)k + 1);
    return -1;
}
static const char *x_more(void) { return MR_K[mr_at][3] ? KP_SAY[MR_K[mr_at][3]] : MR_SAY[mr_at - MR_SFX]; }   /* (as ui/kickpage.c mr_walk says it) */
/* the page's sentence, inside a visit (its door's own: ui/page.c pg_sent, less what it says of the FM-1's buttons in its place) */
static const char *x_sentence(lb_xaddr_t a, int whole)
{
    uint32_t p, r;
    if (x_kind_now == 4u)
        return "";
    if (x_kind_now == 1u && !x_door) {
        const int fx = x_fx();
        if (fx)
            return whole && fx_ty(fx_foc()) ? FX_SAY[fx_ty(fx_foc())] : KP_SAY[fx_foc() == BRK_FX_SLOTS ? KD_FX1 : KD_FX2];
        return x_today((uint32_t)a.a * 4u, &p) < 0 ? "" : p == KD_MORE ? x_more() : KP_SAY[p];
    }
    r = pg_at(&p);
    if (r == R_KP && p == KD_MORE && a.a >= ED_MR)
        return x_more();
    if (whole && r == R_KFX && p >= KD_FX1 && fx_ty(BRK_FX_SLOTS + p - KD_FX1))
        return FX_SAY[fx_ty(BRK_FX_SLOTS + p - KD_FX1)];
    if (DOOR[ROW[r].door]->say)
        return DOOR[ROW[r].door]->say[p];
    return ROW[r].door == D_FX ? FX_SAY[fx_ty(p)] : "";
}
/* (29 Dec 2026) a knob of the KICK's, p's: the FM-1's own reason, but where its sound says otherwise (dsp/kick.c): SCREAM's three of before play with HIT on
 * and its AMOUNT at 0, KEEP SUB with FADE or TAME too (scr_new); the HIT's effect is on the CLICK alone, the PUNCH's on the 909 alone; the SAW, the DEEP and
 * the REESE have a COLOUR in the place of the SUB's TONE (src_make) */
static const char *x_kick_why(uint32_t p, uint32_t k)
{
    const uint32_t a = kp_addr(p, k);
    const char *w = kp_wait(p, k);
#if LB_KM2
    if (w && nh_is(w) && a - K_O < 3u && !strncmp(w, "SCREAM IS", 9) && (k2_cur()->sc[0] || (a == K_O && (k2_cur()->sc[1] || k2_cur()->sc[2]))))
        return 0;
    if (!w && a - K_(8, 1) < 4u && k2_mode(2u))
        return nh("ONLY THE CLICK GOES THROUGH IT");
    if (!w && a - K_(4, 1) < 4u && k2_mode(1u))
        return nh("ONLY THE 909 GOES THROUGH IT");
    if (!w && a == K_O + 3u && k2_mode(0u) && k2_mode(0u) < KSM_GROWL)
        return nh("THIS SUB HAS A COLOUR INSTEAD");
#endif
    return w;
}
/* (29 Dec 2026) a drum's LAB: a part's own settings while that part is off. The firmware says nothing of them: fifteen knobs of a new SNARE turned with no
 * sound changed and no word why (dsp/perc_lab.inc: where each is read). v: the drum, 0 the snare */
static const char *x_lab_off(uint32_t v, int32_t j)
{
    const uint8_t *const l = lab_cur(v);
    if (v == PV_SNARE)
        return j == SNL_CTONE || j == SNL_CTIME ? (l[SNL_CRACK] ? 0 : "CRACK IS OFF") : j == SNL_RHZ ? (l[SNL_RING] ? 0 : "RING IS OFF") :
               j >= SNL_CTUNE && j <= SNL_GLUE ? (l[SNL_CLAP] ? 0 : "THE SNARE'S CLAP IS OFF") : j == SNL_GFADE && !l[SNL_GATE] ? "GATE IS OFF" : 0;
    if (j == HHL_CTONE || j == HHL_CTIME)   /* (CRACK and GATE: the hat's and the clap's in the same places) */
        return l[HHL_CRACK] ? 0 : "CRACK IS OFF";
    if (j == HHL_GFADE)
        return l[HHL_GATE] ? 0 : "GATE IS OFF";
    if (v == PV_HAT)
        return j == HHL_RESO ? (l[HHL_BAND] ? 0 : "BAND IS OFF") : j == HHL_RATE ? (l[HHL_SHIM] ? 0 : "SHIMMER IS OFF") : j == HHL_SWTIME && !l[HHL_SWEEP] ? "SWEEP IS OFF" : 0;
    return j == CPL_B2MIX ? (l[CPL_BAND2] ? 0 : "BAND 2 IS OFF") : j == CPL_BAND2 ? (!l[j] || l[CPL_B2MIX] ? 0 : "B2 MIX IS OFF") :
           (j == CPL_THTUNE || j == CPL_THDEC) && !l[CPL_THUMP] ? "THUMP IS OFF" : 0;
}
/* why knob k isn't heard or can't turn, inside a visit: 0 it is heard; nh_is() tells the one from the other */
static const char *x_reason(lb_xaddr_t a, int k)
{
    uint32_t p;
    if (x_kind_now == 4u)                /* (no page's: the engine's own conditions) */
        return a.a ? 0 : k < 3 ? (!set.comp ? nh("COMP IS OFF") : 0) : !set.duck ? nh(NH_DUCK) : 0;
    if (x_fix >> k & 1)
        return "THIS IS THE ONE SHOWN";
    if (x_mty())
        return page_why(x_band - 1u);
    if (x_kind_now == 1u && !x_door) {
        k = x_fx() ? (p = fx_foc() == BRK_FX_SLOTS ? KD_FX1 : KD_FX2, k) : x_today((uint32_t)a.a * 4u + (uint32_t)k, &p);
        return k < 0 ? 0 : x_kick_why(p, (uint32_t)k);
    }
    if (x_kind_now == 2u) {
        const uint32_t r = pg_at(&p), v = p / DR_PN, q = DR_ISLAB(p) ? DR_Q(p) - 3u : 9u;
        const char *w = page_why((uint32_t)k);
        if (!w && r >= R_SN && r <= R_CP && q < (v == PV_SNARE ? SNL_PAGES - 1u : XL_MAKE) && lab_name(v, q, (uint32_t)k) &&
            (w = x_lab_off(v, v == PV_SNARE ? SNL_AT[q][k] : (int32_t)q * 4 + k)) != 0)
            return nh(w);
        return w;
    }
    if (x_kind_now == 1u && pg_at(&p) == R_KP)
        return x_kick_why(p, (uint32_t)k);
    return page_why((uint32_t)k);
}
LB_API int lb_x_say(const lb_xaddr_t *ad, int n, lb_xsay_t *out)
{
    int i, k, got = 0;
    if (n <= 0)
        return 0;
    memset(out, 0, sizeof *out * (size_t)n);
    if (!wn_keep())
        return 0;
    for (i = 0; i < n; i++) {
        lb_xaddr_t a = ad[i];
        const int whole = a.kind >> 7;
        lb_xsay_t *o = &out[i];
        lb_xknob_t kn;
        a.kind &= 0x7Fu;
        memset(o->st, 3, sizeof o->st);
        if (lb_x_enter(a)) {
            const int fx = x_kind_now != 4u && ui.page == PG_FX;
            got++;
            lb_copy(o->part, x_plain(x_sentence(a, whole)), sizeof o->part);
            for (k = 0; k < 4; k++) {
                const char *w;
                if (whole) {             /* (the effect itself, its ON) */
                    const int none = fx && (x_fx() ? !fx_ty(fx_foc()) : !spc_room() && !spc.was[SP_E] && !spc.was[SP_V]);
                    if (!fx || k > 1)
                        break;
                    o->st[k] = k && none ? 2u : 0u;
                    lb_copy(o->why[k], k && none ? SP_NOFX : "", sizeof o->why[k]);
                    continue;
                }
                lb_x_knob(k, &kn);
                if (!kn.name[0])
                    continue;
                w = x_reason(a, k);
                o->st[k] = !w ? 0u : nh_is(w) ? 1u : 2u;
                lb_copy(o->why[k], x_plain(w), sizeof o->why[k]);
            }
        }
        lb_x_leave();
    }
    wn_back();
    return got;
}
/* the value in place, in a few words, inside a visit; 0 none */
static const char *x_value_say(lb_xaddr_t a, int k)
{
    /* (the FM-1 shows these five in a picture, no words: its manual's) */
    static const char *const TAIL[KTM_N] = {"FADES, AND ITS DIRT CHANGES COLOUR", "ONE STEADY NOTE TO THE END", "A DIRTY BODY, THEN A CLEAN SUB",
        "A TIGHT HIT, THEN MORE AND MORE DIRT", "FALLS AWAY FAST, SHORT AND TIGHT"};
    uint32_t p = 0u, q;
    if (x_kind_now == 3u)
        return ui.page != PG_FX || k != 4 ? 0 : x_fx() ? FX_SAY[fx_ty(fx_foc())] : spc_room() ? SP_TAKE[spc_at(SP_T)] : SP_SAY[0];
    if (x_kind_now != 1u)
        return 0;
    if (k == 4)
        return x_fx() || pg_part() >= KD_FX1 ? x_sentence(a, 1) : 0;
#if LB_KEQ_TY
    if (x_door && pg_part() == KD_MTY)
        return x_mty() && k ? 0 : MT_KIND[1][kick_me_ty(kme_at(set.kslot), x_mty() ? x_band - 1u : (uint32_t)k)];
#endif
    if (x_fx())
        return 0;
    if (x_door)
        p = pg_part(), q = kp_addr(p, (uint32_t)k);
    else
        q = (uint32_t)a.a * 4u + (uint32_t)k;
    if (q == K_SET)
        return x_more();
#if LB_KM2
    if (q - K_(32, 2) < 3u)              /* (SOUND's SUB, PUNCH, HIT) */
        return K2_SAY[q - K_(32, 2)][k2_mode(q - K_(32, 2))];
#endif
#if LB_KM3
    if (q == K_LCH)
        return K2_LIST[k2_line(K2_LCH)].say;
#if LB_K4_MOVE
    if (q == K_MOVE)
        return k2_late(*k2_lb(K2_MOVE)) ? "THE KICK ENDS TOO SOON" : K2_LIST[k2_line(K2_MOVE)].say;
#endif
    if (q == K_EVO)
        return !k2_evo() ? "LAST ALL ALONG" : k2_evo() > 0 ? "LAST ON THE TAIL ONLY" : "LAST ON THE HIT ONLY";
    if (q == K_(1, 4) && k2_tmp())
        return k2_mode(0u) == KSM_GRAVEL ? "BROKEN UP IN TIME" : "IT TURNS IN TIME";
#endif
#if LB_AG
    if (q == K_(48, 2))
        return ag_mode() ? "THE KICKS BROUGHT NEARER, ALL QUIETER" : "KICKS AS THEY WERE";
#endif
    return q == K_(28, 1) ? TAIL[klab.cur.mode % KTM_N] : 0;
}
LB_API int lb_x_vsay(lb_xaddr_t ad, int knob, char *out, int cap)
{
    if (cap <= 0)
        return 0;
    out[0] = 0;
    ad.kind &= 0x7Fu;
    if (knob < 0 || knob > 4 || !wn_keep())
        return 0;
    if (lb_x_enter(ad))
        lb_copy(out, x_plain(x_value_say(ad, knob)), (uint32_t)cap);
    lb_x_leave();
    wn_back();
    return (int)strlen(out);
}

/* ---- the values a knob takes ---- */
static int x_eq(const lb_xknob_t *a, const lb_xknob_t *b) { return a->norm == b->norm && !strcmp(a->val, b->val); }
#define X_FAR 1200                       /* (detents a walk goes at the most: DICE's thousand) */
/* to that end; how many detents it took to the last that moved (those after it are taken too: nothing moved). *wrap: it came back to where it was */
static int x_end(int knob, int d, lb_xknob_t *k, int most, int *wrap)
{
    const lb_xknob_t from = *k;
    int i, at = 0;
    *wrap = 0;
    for (i = 1; i <= most && i - at <= X_STILL; i++)
        if (x_det(knob, d, k)) {
            at = i;
            if (x_eq(k, &from)) {
                *wrap = 1;
                break;
            }
        }
    return at;
}
static void x_put_in(lb_xlist_t *l, int i, const lb_xknob_t *k)
{
    lb_copy(l->o.v[i], k->val, LB_OPT_LEN);
    l->at[i] = x_gauge(k->norm);
}
LB_API int lb_x_list(lb_xaddr_t ad, int knob, lb_xlist_t *l)
{
    lb_opts_t *const o = &l->o;
    lb_xknob_t k0, k;
    int i, n = 0, wrap = 0, still = 0, cur = -1;
    memset(l, 0, sizeof *l);
    for (i = 0; i < LB_OPT_MAX; i++)
        l->at[i] = -1.0f;
    ad.kind &= 0x7Fu;
    if (knob < 0 || knob > 3 || !wn_keep())
        return 0;
    if (!lb_x_enter(ad) || (lb_x_knob(knob, &k0), !k0.name[0])) {
        lb_x_leave();
        wn_back();
        return 0;
    }
    k = k0;                              /* (its top first: a few knobs' detents fall elsewhere until an end puts them in their row) */
    if (x_end(knob, 1, &k, X_FAR, &wrap), wrap)
        k = k0;
    if (x_end(knob, -1, &k, X_FAR, &wrap) > LB_OPT_MAX && !wrap)
        o->more = 1;                     /* (more than there is room for: those around the one in place) */
    if (wrap) {                          /* round and round: from the one the gauge has lowest, wherever the knob stands */
        lb_xknob_t low = k;
        for (i = 0; i < X_FAR; i++) {
            x_det(knob, 1, &k);
            if (x_eq(&k, &k0))
                break;
            if (k.norm < low.norm || (k.norm == low.norm && strcmp(k.val, low.val) < 0))
                low = k;
        }
        for (i = 0; i < X_FAR && !x_eq(&k, &low); i++)
            x_det(knob, 1, &k);
        o->wrap = 1;
    }
    {
        const lb_xknob_t first = k;
        x_put_in(l, n++, &k);
        while (still < X_STILL) {
            if (!x_det(knob, 1, &k)) {
                still++;
                continue;
            }
            still = 0;
            if (wrap && x_eq(&k, &first))
                break;
            if (!strcmp(k.val, o->v[n - 1]))   /* (the same text a while: its first place) */
                continue;
            if (n == LB_OPT_MAX) {
                int c = -1;
                o->more = 1;
                for (i = 0; i < n; i++)
                    if (!strcmp(o->v[i], k0.val))
                        c = i;
                if (c >= 0 && c <= LB_OPT_MAX / 2)
                    break;
                memmove(o->v[0], o->v[1], sizeof o->v[0] * (LB_OPT_MAX - 1));
                memmove(&l->at[0], &l->at[1], sizeof l->at[0] * (LB_OPT_MAX - 1));
                n--;
            }
            x_put_in(l, n++, &k);
        }
    }
    lb_x_leave();
    wn_back();
    {                                    /* the one in place: its text, the nearest gauge if there are two; none (a value between two detents): put in there */
        const float g = x_gauge(k0.norm);
        for (i = 0; i < n; i++)
            if (!strcmp(o->v[i], k0.val) && (cur < 0 || fabsf(l->at[i] - g) < fabsf(l->at[cur] - g)))
                cur = i;
        if (cur < 0) {
            n -= n == LB_OPT_MAX;
            cur = n;
            if (!X_NONE(g))
                for (cur = 0; cur < n && l->at[cur] <= g; cur++)
                    ;
            memmove(o->v[cur + 1], o->v[cur], sizeof o->v[0] * (size_t)(n - cur));
            memmove(&l->at[cur + 1], &l->at[cur], sizeof l->at[0] * (size_t)(n - cur));
            x_put_in(l, cur, &k0);
            n++;
        }
    }
    for (i = n; i < LB_OPT_MAX; i++)     /* (nothing after the last) */
        o->v[i][0] = 0, l->at[i] = -1.0f;
    o->cur = cur;
    return o->n = n;
}

/* ---- by a hand ---- */
/* where the last lb_x_put stopped for good: asked the same again with the gauge still there, it is there */
static struct { lb_xaddr_t ad; float to, at; uint8_t knob, still, turned, flip, over; int8_t d; } wp;
LB_API int lb_x_put(lb_xaddr_t ad, int knob, float to, int most, lb_xknob_t *after)
{
    lb_xknob_t k;
    int r = 0, i;
    if (after)
        memset(after, 0, sizeof *after);
    ad.kind &= 0x7Fu;
    to = to < 0.0f ? 0.0f : to > 1.0f ? 1.0f : to;
    if (knob < 0 || knob > 3 || !lb_x_enter(ad)) {
        lb_x_leave();
        return -1;
    }
    lb_x_knob(knob, &k);
    if (!k.name[0] || X_NONE(k.norm))
        r = -1;
    else {
        if (memcmp(&wp.ad, &ad, sizeof ad) || wp.knob != knob || wp.to != to || !wp.turned || wp.at != k.norm) {
            memset(&wp, 0, sizeof wp);
            wp.ad = ad, wp.knob = (uint8_t)knob, wp.to = to;
        } else if (wp.turned == 2u)
            r = 1;                       /* (as near as it goes, already) */
        for (i = 0; !r && i < most; i++) {
            const float was = x_gauge(k.norm) - to;
            float now;
            if (fabsf(was) < X_THERE) {
                r = 1;
                break;
            }
            if (!wp.d)
                wp.d = was < 0.0f ? 1 : -1;
            if (!x_det(knob, wp.d, &k)) {   /* (nothing moved: its end, once it has not for a while; its gauge still to go: END, AIR on one side of
                                          * OFF and the times on the other, both from 0 up: by the other way) */
                if (++wp.still >= X_STILL && !(r = wp.flip))
                    wp.flip = 1u, wp.still = 0u, wp.d = (int8_t)-wp.d;
                continue;
            }
            wp.still = 0u;
            now = x_gauge(k.norm) - to;
            if ((was < 0.0f) != (now < 0.0f) || (fabsf(now) > fabsf(was) && wp.flip)) {   /* gone past */
                if (fabsf(now) <= X_THERE)
                    r = 1;
                else if (fabsf(now) <= fabsf(was)) {   /* (nearer than before: back over it once all the same, a filter's knob goes back
                                          * by smaller steps than it came) */
                    r = wp.over;
                    wp.over = 1u, wp.d = (int8_t)-wp.d;
                } else {                 /* (the one before) */
                    wp.d = (int8_t)-wp.d;
                    if (++i >= most)     /* (no detent left: the next ask comes back to it) */
                        wp.over = 1u;
                    else
                        r = 1, x_det(knob, wp.d, &k);
                }
            } else if (fabsf(now) > fabsf(was))   /* (a gauge that goes down as the knob goes up: the other way) */
                wp.flip = 1u, wp.d = (int8_t)-wp.d;
        }
        if (!r && fabsf(x_gauge(k.norm) - to) < X_THERE)
            r = 1;
        wp.at = k.norm;
        wp.turned = r == 1 ? 2u : 1u;
    }
    if (after)
        *after = k;
    lb_x_leave();
    return r;
}
/* how many detents d's way to that text: n[0] of them, then n[1] back the other way from the end (a value between two detents: its row has another
 * grid until an end is touched); 0 there is none */
static int x_seek(int knob, int d, const char *val, int n[2])
{
    lb_xknob_t k, from;
    int i, still, leg;
    lb_x_knob(knob, &k);
    from = k;
    n[0] = n[1] = 0;
    for (leg = 0; leg < 2; leg++, d = -d)
        for (i = 1, still = 0; i <= X_FAR && still < X_STILL; i++) {
            if (!x_det(knob, d, &k)) {
                still++;
                continue;
            }
            still = 0;
            n[leg] = i;
            if (!strcmp(k.val, val))
                return 1;
            if (!leg && x_eq(&k, &from))
                return 0;                /* (all the way round) */
        }
    return 0;
}
LB_API int lb_x_pick(lb_xaddr_t ad, int knob, const char *val, lb_xknob_t *after)
{
    lb_xknob_t k;
    int n[2][2], ok[2] = {0, 0}, w, i, r = 0;
    if (after)
        memset(after, 0, sizeof *after);
    ad.kind &= 0x7Fu;
    if (knob < 0 || knob > 3 || !val || !lb_x_enter(ad)) {
        lb_x_leave();
        return 0;
    }
    lb_x_knob(knob, &k);
    r = !strcmp(k.val, val);
    if (!r && k.name[0]) {               /* (both ways looked at, the shorter one taken: by the very detents it was found with) */
        lb_x_leave();
        if (!wn_keep()) {
            if (after)
                *after = k;
            return 0;
        }
        for (w = 0; w < 2; w++) {
            if (lb_x_enter(ad))
                ok[w] = x_seek(knob, w ? -1 : 1, val, n[w]);
            lb_x_leave();
            wn_back();
        }
        w = ok[0] && ok[1] ? n[1][0] + n[1][1] < n[0][0] + n[0][1] : ok[1];
        (void)lb_x_enter(ad);
        lb_x_knob(knob, &k);
        if (ok[w]) {
            for (i = 0; i < n[w][0]; i++)
                x_det(knob, w ? -1 : 1, &k);
            for (i = 0; i < n[w][1]; i++)
                x_det(knob, w ? 1 : -1, &k);
            r = !strcmp(k.val, val);
        }
    }
    if (after)
        *after = k;
    lb_x_leave();
    return r;
}
static void x_fx_word(char *t) { lb_copy(t, !x_fx() ? SP_NAME[spc_room()] : fx_ty(fx_foc()) ? fx_name(fx_foc()) : "EMPTY", 16u); }
LB_API int lb_x_fx_list(lb_xaddr_t ad, char (*names)[16], int max, int *cur)
{
    char was[16], t[16];
    int n = 0, i, still;
    *cur = -1;
    ad.kind &= 0x7Fu;
    if (max < 1 || ad.kind == 4u || !wn_keep())   /* (CHAOS has no slot, whatever page is in hand) */
        return 0;
    if (lb_x_enter(ad) && ui.page == PG_FX) {
        x_fx_word(was);
        for (i = 0; i < 40; i++)         /* (two ends: ui/fx.c fx_type_turn) */
            lb_x_turn1(4, -1);
        x_fx_word(names[n++]);
        for (still = 0; n < max && still < 3; ) {
            lb_x_turn1(4, 1);
            x_fx_word(t);
            if (!strcmp(t, names[n - 1])) {
                still++;
                continue;
            }
            still = 0;
            lb_copy(names[n++], t, 16u);
        }
        for (i = 0; i < n; i++)
            if (!strcmp(names[i], was))
                *cur = i;
    }
    lb_x_leave();
    wn_back();
    return n;
}

/* ---- an EQ's curve. The engine's formulas (dsp/kick.c kick_eq_q, kick_eq_db: a bell, a low shelf; the high shelf the same turned round), asked where its
 * digital bands really are: a band made for `hz` answers at f as its analog one at tan(pi f / 44100) / tan(pi hz / 44100), which is what narrows a bell
 * near the top; the FM-1's own picture leaves that out. A CLIP or a PHASE of the MID EQ is as loud as its bell, what it does past that is no curve ---- */
static float cv_db(float f, float hz, float gd, float q, int kind)   /* (kind 0 a bell, 1 a low shelf, 2 a high one) */
{
    const float w = tanf(3.14159265f * f / (float)BRK_SR) / brk_tan_pi_c(hz / (float)BRK_SR);
    return kind == 2 ? gd + kick_eq_db(-gd, q, 1, w) : kick_eq_db(gd, q, kind, w);
}
LB_API int lb_x_curve(int what, float *db, int n)
{
    static const int8_t FLO[3] = {-24, -59, -87}, FHI[3] = {86, 51, 24};   /* (dsp/kick.c KB_FLO, KB_FHI: how far each band of the PRE EQ goes) */
    const kick_px_t *x = kpx_now();
    const kick_me_t *m = kme_now();
    float hz[4], gd[4], q[4], lev = 0.0f;
    int kind[4], nb = 0, on = 0, i, j;
    if (what == 0 && !(x->xoff & 2u) && !co_off(KICK_CO_PREEQ))
        for (j = 0; j < 3; j++) {
            const int qs = j == 1 ? x->eq_q : x->eq_qe[j >> 1];
            if (!x->eq_g[j])
                continue;
            gd[nb] = (float)clamp(x->eq_g[j], -KICK_PX_DB, KICK_PX_DB), q[nb] = kick_eq_q(j == 1 ? 1.0f : 0.8f, clamp(qs, KICK_EQ_QLO, 12));
            hz[nb] = KPX_F0[j] * brk_exp2f_c((float)clamp(x->eq_f[j], FLO[j], FHI[j]) * (1.0f / 12.0f)), kind[nb++] = qs <= KICK_EQ_SH;
        }
    if (what == 1 && !ko2_off(KO2_MEQ, BKF_MEQ))
        for (j = 0; j < 4; j++) {
            const int qs = m->q[j];
            on |= kick_me_ty(m, (uint32_t)j) != 0u;
            if (!m->g[j])
                continue;
            gd[nb] = (float)clamp(m->g[j], -KICK_ME_DB, KICK_ME_DB), q[nb] = kick_eq_q(0.8f, clamp(qs, KICK_EQ_QLO, 16));
            hz[nb] = me_hz(m, (uint32_t)j), kind[nb++] = qs <= KICK_EQ_SH;
        }
    if (what == 2) {
        float p[4];
        for (j = 0; j < 4; j++) {        /* (dsp/brk_fx.c brk_fx_kick_eq_on: all within a hundredth of the middle, it isn't there) */
            p[j] = brk_c01(set.keq[j == 3 ? 7u : KEQ_G[j]]);
            on |= p[j] < 0.49f || p[j] > 0.51f;
        }
        for (j = 0; on && j < 3; j++)
            gd[nb] = (p[j] - 0.5f) * 24.0f, hz[nb] = keq_hz((uint32_t)j), q[nb] = keq_qv((uint32_t)j), kind[nb++] = j == 0 ? 1 : j == 2 ? 2 : 0;
        lev = on ? (p[3] - 0.5f) * 24.0f : 0.0f;
    }
    for (i = 0; i < n; i++) {
        const float f = 20.0f * brk_exp2f_c(9.96578428f * (float)i / (float)(n > 1 ? n - 1 : 1));   /* (20 Hz to 20 kHz: a thousand times) */
        db[i] = lev;
        for (j = 0; j < nb; j++)
            db[i] += cv_db(f, hz[j], gd[j], q[j], kind[j]);
    }
    return on || nb;
}
LB_API int lb_wt_shapes(float *y, int n)
{
    const kick_t *k = &set.kick;
    const uint32_t tb = dt_table();
    const float t = (float)(KICK_TERROR(k) > 100u ? 100u : KICK_TERROR(k)) * 0.01f;
    const float g = brk_clampf((2.0f + 60.0f * t * t) * brk_exp2f_c((float)(int8_t)KICK_T_DRIVE(k) * 0.04f), 1.0f, 40.0f);
    int j, i;
    for (j = 0; j < (int)KICK_WT_CURVES; j++)
        for (i = 0; i < n; i++)
            *y++ = brk_clampf(kick_wt_at(tb, (float)j, ((float)i * 2.0f / (float)(n > 1 ? n - 1 : 1) - 1.0f) * g), -1.0f, 1.0f);
    return (int)KICK_WT_CURVES;
}
/* ---- the break as it will be heard ----
 * the FM-1's own look ahead (dsp/brk.c brk_look, a held key's picture, asked as ui/pads.c bb_set asks it), four times: whole, then with the FILL, the
 * CHAOS and BRK SEQ out one after the other: a step that isn't the same any more was that one's. The settings put back as the page's own code puts
 * them (app.c chaos_push) */
typedef struct { brk_step_t q[32], own[32]; uint8_t who[32], b[32], mv[32]; int n, head; } lk_t;   /* (own: the pattern's and SPLIT's alone; mv: a slice
                                          * of the pattern's break SPLIT has put elsewhere) */
static int lk_same(const brk_step_t *x, const brk_step_t *y)
{
    const uint32_t rx = x->ratchet > 1u ? x->ratchet : 1u, ry = y->ratchet > 1u ? y->ratchet : 1u;
    return x->on == y->on && (!x->on || (x->slice == y->slice && x->pitch == y->pitch && !((x->flags ^ y->flags) & 3u) && rx == ry && x->rsv[0] == y->rsv[0]));
}
/* A FILL is one bar's: brk_look says it again on the same 16ths of the bars beside it (a picture of one bar needs no better). dt: a step's 16th from now;
 * 1: it is in a bar where the FILL that plays, or EVERY's, has nothing to do */
static int lk_past(uint32_t tp, int32_t dt)
{
    const uint32_t ev = set2.bc[2], wh = set2.bc[3] >> 4 & 3u;
    const int32_t b = ((int32_t)tp + dt) >> 4;
    if (b == (int32_t)(tp >> 4) || wh > 1u || !((ev >= 1u && ev <= 5u) || brk_bcore_moving()))
        return 0;                        /* (NEXT BEAT may cross the line; one asked by the key and still to come: brk_look knows) */
    return b < 0 || !(ev >= 1u && ev <= 5u) || ((uint32_t)b + (wh ? 0u : 1u)) % (1u << (ev - 1u)) != 0u;
}
static int lk_take(lk_t *o)
{
    const brk_break_t *b = brk_get_break();
    const uint32_t bt = bt_mode();
    brk_status_t st;
    brk_step_t q[3][32];
    uint32_t bits[5], at, tp, pp, i;
    memset(o, 0, sizeof *o);
    o->head = -1;
    if (!b || !b->nslices)
        return 0;
    brk_status(&st);
    at = st.playing && st.step >= 0 ? (uint32_t)st.step & 31u : 0u, tp = st.playing ? st.pat_pos : 0u;
    pp = bt == 3u ? 2u * tp + (at & 1u) : bt_bpos(tp);   /* (DOUBLE: which of the two by the step itself: phase16 is still under its half as the second begins) */
    o->n = (int)(pat_len() < 32u ? pat_len() : 32u);
    if (st.playing && st.step >= 0)
        o->head = (int)((uint32_t)st.step % (uint32_t)o->n);
    for (i = 1; i < 5u; i++)
        bits[i] = brk_look(i, at, pp, tp, o->q);
    brk_bcore(0u);
    (void)brk_look(0u, at, pp, tp, q[0]);
    brk_chaos(0u), brk_chaos2(0u);
    (void)brk_look(0u, at, pp, tp, q[1]);
    brk_poly_mix(0u);
    (void)brk_look(0u, at, pp, tp, o->own);
    chaos_push();
    memcpy(q[2], o->own, sizeof q[2]);
    for (i = 0; i < 32u; i++) {
        brk_step_t s;
        int32_t v;
        int mv;
        uint8_t w = 0u;
        brk_step_get(i % (uint32_t)o->n, &s);
        v = s.slice >= 0 ? s.slice : brk_slice_at(i);
        if (!s.on || s.slice >= 0 || s.pitch || s.flags || s.ratchet > 1u || s.rsv[0])
            w = 1u;
        if (bits[1] >> i & 1u || !lk_same(&q[1][i], &q[2][i]))
            w = 2u;
        mv = q[2][i].on && q[2][i].slice != v;
        if (bits[3] >> i & 1u || mv)
            w = 3u;
        if (bits[2] >> i & 1u || !lk_same(&q[0][i], &q[1][i]))
            w = 4u;
        v = (int32_t)(i - at);
        if (lk_past(tp, bt == 1u || bt == 2u ? v * 2 - (int32_t)(tp & 1u) : bt == 3u ? (v + (int32_t)(at & 1u)) >> 1 : v))
            o->q[i] = q[0][i];
        if (!lk_same(&o->q[i], &q[0][i]))
            w = 5u;
        o->who[i] = w, o->b[i] = bits[3] >> i & 1u, o->mv[i] = mv && !o->b[i];
    }
    return 1;
}
LB_API int lb_look(lb_look_t *o)
{
    lk_t l;
    int i;
    const int r = lk_take(&l);
    memset(o, 0, sizeof *o);
    o->n = l.n, o->head = l.head;
    for (i = 0; i < l.n; i++) {
        const brk_step_t *q = &l.q[i];
        o->s[i].slice = (int8_t)(q->on & 1u ? q->slice : -2);
        o->s[i].pitch = q->on & 1u ? q->pitch : 0;
        o->s[i].rev = q->on & 1u && q->flags & STEP_REVERSE;
        o->s[i].reps = (uint8_t)(q->on & 1u && q->ratchet > 1u ? q->ratchet : 1u);
        o->s[i].roll = q->on & 1u && q->slice >= 0 ? q->rsv[0] : 0u;
        o->s[i].cut = q->on & 1u && q->flags & STEP_CUT;
        o->s[i].stop = q->on >> 1 & 1u;
        o->s[i].who = l.who[i];
        o->s[i].b = l.b[i];
    }
    return r;
}
/* (through STEP's own way of writing, ui/seq.c step_write, then the step's PITCH, REVERSE, REPEAT, ROLL as its knobs write them: one UNDO for all. A step
 * the pattern plays by itself already is left as it is, LOOP a LOOP: another break under it goes on as it would) */
LB_API int lb_look_keep(void)
{
    lk_t l, m;
    const uint8_t at = rec_step, hs = step_hs;
    const int8_t hk = step_hk;
    int i, cant = 0, wrote = 0;
    char t[8] = "P";
    int any = 0;
    const int two = brk_get_break() && brk_get_break()->split;   /* (SPLIT in: a LOOP step says another slice once it is out, the two breaks not cut alike) */
    if (!lk_take(&l))
        return -1;
    for (i = 0; i < l.n; i++)
        any |= !lk_same(&l.q[i], &l.own[i]) || l.mv[i];
    if (!any)
        return -1;
    for (i = 0; i < l.n; i++) {
        const brk_step_t *q = &l.q[i];
        uint8_t *b = pat_now()->st[i];
        if (lk_same(q, &l.own[i]) && !l.mv[i] && !(two && !l.b[i] && b[0] == 1u && (q->slice >= 0 || !(q->on & 1u))))
            continue;
        if (!wrote++)
            undo_what = 0xFFu;           /* (a change of its own, never one with a step written just before) */
        rec_step = (uint8_t)i;
        step_write(q->on & 1u && q->slice >= 0 ? (uint32_t)q->slice + 2u : 0u, -1);
        if (b[0]) {
            b[1] = (uint8_t)q->pitch;
            b[2] = (uint8_t)(b[2] | (q->flags & STEP_REVERSE ? 1u : 0u) | (q->ratchet > 1u ? (uint32_t)(q->ratchet - 1u) << 1 & 6u : 0u));
            sroll_set(set.pattern, (uint32_t)i, q->rsv[0]);
            pat_step_out((uint32_t)i);
        }
    }
    rec_step = at, step_hs = hs, step_hk = hk;
    if (!wrote)
        return -1;
    (void)lk_take(&m);                   /* (what it says by itself now: a silence, a slice cut short, a tape stop aren't in it, nor a slice CHAOS took from
                                          * the half A / B keeps for the other break; a roll that climbs or falls is a plain one) */
    for (i = 0; i < l.n; i++)
        cant += !lk_same(&l.q[i], &m.own[i]) || (l.q[i].on & 1u && l.q[i].rsv[0] && l.q[i].rsv[1] >= 10u && l.q[i].rsv[1] <= 12u);
    int_text((int32_t)pat_cur() + 1, t + 1);
    app_say("WRITTEN IN", t);
    return cant;
}
LB_API int lb_drop_list(int l, lb_dlist_t *o);
LB_API void lb_drop(lb_drop_t *o)
{
    brk_status_t st;
    uint8_t full[sizeof pfull];
    const int8_t dc = ch_dc;
    const int8_t dr = ch_drow;
    uint32_t to, l;
    sy_boxes_there();
    brk_status(&st);
    memcpy(full, pfull, sizeof full);
    memset(o, 0, sizeof *o);
    o->sel = (int)drop_sel();
    o->state = build_p >= 0.0f ? 2 : build_wait ? 1 : 0;
    o->prog = o->state == 2 ? brk_c01(build_p) : 0.0f;
    o->bars = o->state ? build_bars : DROP_BARS[set.drop_bars % 5u];
    to = o->state && ui.drop_pat < NPAT_ALL ? ui.drop_pat : drop_lands();
    o->chance = !o->state && rt_state(L_PAT) == 1u;
    if (!o->state && st.playing) {       /* (a chain playing: one of its own places, drop_start_k's) */
        uint16_t cat = 0u;
        int r;
        ch_drow = ch_dc = -1;
        r = chain_land(o->bars ? 16u * (uint32_t)o->bars : 1u, &cat);
        if (r >= 0 && r < 8)
            to = (uint32_t)set2.chn[ch_dc >= 0 ? ch_dc : ch_run][r] - 1u, o->chance = 0;
        ch_drow = dr, ch_dc = dc;
    }
    o->to = (int)(to % NPAT_ALL);
    o->empty = !o->chance && !pat_wrote((uint32_t)o->to);
    for (l = 0; l < RT_N; l++) {         /* (what may come, what is said to come) */
        const uint32_t v = rt_now(l);
        o->know[l] = (uint8_t)rt_state(l);
        o->on[l] = (uint8_t)bits_of(rt_set(l));
        o->order[l] = (uint8_t)(rt_ord(l) - 1u);
        if (o->know[l] != 1u) {
            char t[24];
            o->place[l] = (uint8_t)v;
            t[0] = 0;
            dp_text(RT_Q[l], v, t);
            lb_copy(o->word[l], t, sizeof o->word[l]);
        }
    }
    o->turns = rt_on(L_DROP) ? rt_set(L_DROP) : 0u;
    o->list = (int)(rt_l % RT_N);
    lb_drop_list(o->list, &o->of);
    memcpy(pfull, full, sizeof full);
}
LB_API int lb_drop_list(int l, lb_dlist_t *o)
{
    uint8_t full[sizeof pfull];
    uint32_t q, i, n, s, may;
    memset(o, 0, sizeof *o);
    if (l < 0 || l >= (int)RT_N)
        return 0;
    sy_boxes_there();
    memcpy(full, pfull, sizeof full);
    q = RT_Q[l], n = rt_n(q), s = rt_set((uint32_t)l), may = rt_all(q);
    lb_copy(o->name, q == Q_DROP ? "DROPS" : DP_NAME[q], sizeof o->name);
    o->none = !(RT_ONE >> l & 1u);
    o->chance = rt_on((uint32_t)l);
    o->order = (int)rt_ord((uint32_t)l) - 1;
    if (q == Q_BRK && !o->chance && !s && dp_get(q) < 256u)   /* (the break it is on isn't in the table: told alone) */
        o->only = (int)dp_get(q);
    for (i = 0; i < n && i < 32u; i++) {
        char t[24];
        const uint32_t v = rt_place(q, i);
        if (q == Q_BRK && !(may >> i & 1u))
            continue;                    /* (a hole in the table) */
        t[0] = 0;
        dp_text(q, v, t);
        lb_copy(o->box[o->n], t, sizeof o->box[0]);
        o->place[o->n] = (uint8_t)v;
        o->lit |= (s >> i & 1u) << o->n;
        o->there |= (may >> i & 1u) << o->n;
        o->n++;
    }
    memcpy(pfull, full, sizeof full);
    return 1;
}
/* (31 Dec 2026) the box of the break b (its place on the card, 2 + its number) in the table: there, or put in it, over one no drop has lit; 0: 29 breaks are lit */
static uint32_t rt_room(uint32_t v, uint32_t keep)
{
    uint32_t i, d, use = kfxm.rtd | keep, m = rt_bit(Q_BRK, v);
    if (m || v < 2u || v - 2u >= n_breaks)
        return m;
    for (d = 0; d < NDROPS; d++)         /* (a drop on one break keeps its old choice: only while there is room) */
        if ((d == drop_sel() ? set.drop_brk : steps.dm[d][2]) == DBRK_RND)
            use |= dx.rt[d].m[L_BRK];
    for (i = 0; i < sizeof kfxm.rtb && kfxm.rtb[i]; i++)
        ;
    if (i == sizeof kfxm.rtb)
        for (i = 0; i < sizeof kfxm.rtb && use >> (i + 2u) & 1u; i++)
            ;
    if (i == sizeof kfxm.rtb)
        return 0u;
    for (d = 0; d < NDROPS; d++)         /* (a bit left there by a break gone) */
        dx.rt[d].m[L_BRK] &= ~(4u << i);
    kfxm.rtd &= ~(4u << i);
    kfxm.rtb[i] = (uint8_t)(v - 1u);
    return 4u << i;
}
LB_API int lb_drop_do(int l, int op, int v)
{
    uint8_t full[sizeof pfull];
    const uint8_t rl = rt_l;
    uint32_t q, s, b, none, last = 0u;
    int r = 1;
    if (l < 0 || l >= (int)RT_N)
        return 0;
    sy_boxes_there();
    memcpy(full, pfull, sizeof full);
    q = RT_Q[l], none = ~(RT_ONE >> l) & 1u;
    if (op == LB_DR_TAKE) {
        if ((r = l == LB_DR_DROPS && v >= 0 && v < (int)NDROPS) != 0)
            drop_go((uint32_t)v);
    } else if (op == LB_DR_ORDER) {
        rt_l = (uint8_t)l;
        if ((r = v >= 0 && v < 3) != 0)
            dp_put(Q_ORDER, (uint32_t)v);
        rt_l = rl;
    } else if (op == LB_DR_ANY) {        /* (as its RANDOM is on a new one: every kind heard, the patterns written, the twenty kicks, the FM-1's breaks) */
        rt_at((uint32_t)l)->m[l] = l == L_KICK ? rt_all(q) & ~1u : 0u;
        rt_left[rt_row((uint32_t)l)][l] = 0u;
        dp_put(q, dp_n(q));
    } else {
        if (q == Q_BRK && v > 1) {       /* (the one it is on, first: it stays in) */
            if (!rt_on((uint32_t)l) && dp_get(q) > 1u)
                last = rt_room(dp_get(q), 0u);
            b = rt_room((uint32_t)v, last);   /* (its box isn't another's room) */
        } else
            b = v < 0 ? 0u : rt_bit(q, (uint32_t)v);
        if (b && op == LB_DR_IN && !(b & rt_all(q)))
            b = 0u;                      /* (a pattern nobody wrote) */
        s = rt_set((uint32_t)l);
        if (op == LB_DR_IN && !(s &= rt_all(q)))   /* (it was on a pattern nobody wrote: the first one put in takes its place) */
            s = none;
        if (!b)
            r = 0;
        else if (op == LB_DR_IN)
            rt_put((uint32_t)l, s == none ? b : s | b);
        else if (op == LB_DR_OUT)
            rt_put((uint32_t)l, s & ~b ? s & ~b : none ? none : s), r = (rt_set((uint32_t)l) & b) == 0u || b == none;
        else
            rt_put((uint32_t)l, b);
    }
    memcpy(pfull, full, sizeof full);
    changed();
    ui.redraw |= RG_ALL;
    return r;
}

/* ---- a black key's function by itself. The firmware asks its keys "who does f, is it down" (ui/common.c bkf_mask), and counts two more than the FM-1 has:
 * SEL + OCT- and SEL + OCT+, keys 27 and 28. A function is put on one of them from its press to the pass its release is seen in, and pressed there: main.c's
 * input() does the rest, latches, focus, message. What the player has given those two (set2.oct) is theirs again the moment a pass ends: no save, no UNDO,
 * no copy to the other core sees ours. ARP and NTE are the key's own (its effect, its note): that key's ---- */
static uint8_t fn_at[2];                 /* the function on key 27, on 28: 1 + BKF_*, 0 none */
static uint8_t fn_dn, fn_tap;            /* (which are down, a bit each; pressed since the last pass: down for one, as a key's tap) */
static uint8_t fn_had[2], fn_got[2];     /* (what the player has there, what this pass put) */
static uint32_t fn_btn, fn_wr;           /* (the buttons of the pass before; the SAVEs) */
static int8_t fn_arp = -1, fn_nte = -1;  /* the ARP key down by lb_fn, the NTE key; as the app has heard of them */
static int8_t fn_arp_h = -1, fn_nte_h = -1, fn_arp_t = -1, fn_nte_t = -1;
static void fn_own(int8_t k, int8_t *h, int8_t *t, void (*key)(uint32_t, int))
{
    k = *t >= 0 ? *t : k, *t = -1;
    if (k == *h)
        return;
    if (*h >= 0)
        key((uint32_t)*h, 0);
    if (k >= 0)
        key((uint32_t)k, 1);
    *h = k, ui.redraw |= RG_FOOT;
}
static void lb_fn_in(void)               /* (lb_ms: before the app's pass) */
{
    const uint32_t b = held_btn;
    int i;
    for (i = 0; i < 2 && (fn_at[0] | fn_at[1]); i++)
        if (fn_at[i]) {
            const uint32_t oct = 1u << (i ? B_OCTUP : B_OCTDN);
            fn_had[i] = set2.oct[i], set2.oct[i] = fn_got[i] = fn_at[i];
            bk_sel_dn |= (uint16_t)(1u << (11 + i));
            if (b & ~fn_btn & oct) {     /* (that OCT pressed: main.c lay_key looks for its own layer there and takes ours away. The keys' functions as they are
                                          * for this pass, read before it: bkf_mask's own memory, its numbers those it will ask for) */
                bkm_at = bkm_seq + 1u;
                (void)bkf_mask(BKF_N);
                bk_sel_dn &= (uint16_t)~(1u << (11 + i));
                bkm_sel = bk_sel_dn, bkm_at = bkm_seq + 1u;
            }
            if ((fn_dn | fn_tap) >> i & 1u)
                held_keys |= 1u << (OCT_KBIT + (uint32_t)i);
        }
    fn_own(fn_arp, &fn_arp_h, &fn_arp_t, ovl_pad_key), fn_own(fn_nte, &fn_nte_h, &fn_nte_t, ntk_key);
    fn_tap = 0u, fn_btn = b, fn_wr = store_writes;
}
static void lb_fn_out(void)              /* (.. and after it) */
{
    int i, was = 0;
    for (i = 0; i < 2; i++)
        if (fn_at[i]) {
            was = 1;
            if (set2.oct[i] == fn_got[i])   /* (else the player has just chosen another there) */
                set2.oct[i] = fn_had[i];
            if (!((fn_dn | fn_tap) >> i & 1u) && !(ui.keys >> (OCT_KBIT + (uint32_t)i) & 1u))
                fn_at[i] = 0u;           /* (its release is seen) */
        }
    if (was && fn_wr != store_writes)    /* (a SAVE in that very pass: with what the player has there) */
        (void)klab_save();
}
static int fn_there(uint32_t f)          /* (f exists here, and does something without a key of its own) */
{
    if (!BK_THERE(f) || f == BKF_MBD || (f >= BKF_KCK && f <= BKF_CLP && f - BKF_KCK >= NDR_UI) || (LB_CUT_DRUMS && f >= BKF_KDR && f <= BKF_KCP) || (LB_CUT_MOTION && f == BKF_MOT))
        return 0;
    switch (f) {                         /* (switches the FM-1 hears only where a key can undo them: app.c bk_has) */
    case BKF_DST: case BKF_DRV: case BKF_SUB: case BKF_HRM: case BKF_SCR: case BKF_SCK: case BKF_DPL: case BKF_WRK: case BKF_DEN: case BKF_PNC: case BKF_GRT:
    case BKF_CLK: case BKF_MEQ: case BKF_ARP: case BKF_NTE:
#if LB_KM2
    case BKF_MOD: case BKF_RSB:
#endif
        return bk_has(f);
    case BKF_KDR: case BKF_KSN: case BKF_KHH: case BKF_KCP:
        return KDR_LAT_OFF(f - BKF_KDR) || bk_has(f);
    default:
        return 1;
    }
}
static int fn_key(uint32_t f, uint32_t foc)   /* (the key of f: the one touched last, else the first that has it) */
{
    uint32_t j;
    if (bk_does(foc % 11u, f))
        return (int)(foc % 11u);
    for (j = 0; j < 11u; j++)
        if (bk_does(j, f))
            return (int)j;
    return -1;
}
LB_API int lb_fn(int f, int down)
{
    int i;
    if (f < 0 || f >= (int)BKF_N)
        return 0;
    if (f == BKF_ARP || f == BKF_NTE) {
        int8_t *k = f == BKF_ARP ? &fn_arp : &fn_nte;
        if (!down == (*k < 0))
            return *k >= 0;              /* (down already; up already) */
        i = down ? fn_key((uint32_t)f, f == BKF_ARP ? arp_foc : nte_foc) : *k;
        if (i < 0)
            return 0;
        *k = (int8_t)(down ? i : -1);
        if (down)
            *(f == BKF_ARP ? &fn_arp_t : &fn_nte_t) = *k;
        return 1;
    }
    for (i = 0; i < 2; i++)
        if (fn_at[i] == f + 1 && (fn_dn >> i & 1u) != (uint32_t)(down != 0)) {
            if (down)                    /* (pressed again before its release was seen: the same key can't, the other may) */
                continue;
            fn_dn &= (uint8_t)~(1u << i);
            return 1;
        } else if (fn_at[i] == f + 1 && down)
            return 1;                    /* (down already) */
    if (!down || !fn_there((uint32_t)f))
        return 0;
    for (i = 0; i < 2; i++)
        if (!fn_at[i] && !(ui.keys >> (OCT_KBIT + (uint32_t)i) & 1u)) {
            fn_at[i] = (uint8_t)(f + 1);
            fn_dn |= (uint8_t)(1u << i), fn_tap |= (uint8_t)(1u << i);
            return 1;
        }
    return 0;                            /* (two down at once, no more) */
}
LB_API int lb_fn_on(uint8_t *on, int max)
{
    brk_status_t st;
    uint32_t f, j, n = max < 0 ? 0u : max < (int)BKF_N ? (uint32_t)max : BKF_N;
    memset(on, 0, max > 0 ? (size_t)max : 0u);
    if (!n || !wn_keep())
        return 0;
    brk_status(&st);
    for (f = 0; f < n; f++) {
        if (!BK_THERE(f))
            continue;
        if (f == BKF_ARP)
            for (j = 0; j < 11u; j++)
                on[f] |= (uint8_t)(arpk_on(j) != 0);
        else if (f >= BKF_KCK && f <= BKF_CLP)
            on[f] = (ui.keys & bkf_mask(f)) != 0u || (fn_at[0] == f + 1u && fn_dn & 1u) || (fn_at[1] == f + 1u && fn_dn & 2u);
        else
            on[f] = bkf_lit(f, &st) != 0;
    }
    wn_back();
    return (int)n;
}
