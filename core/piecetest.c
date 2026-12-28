/* LOAF BREAKER VST (28 Dec 2026): the one window's sounds, patterns, chains, rhythms and breaks (lbpiece.c): piecetest LIBRARY BANK [seed] [a backup].
 * Everything asked here (lbcore.h, ABI 37) against what the core itself says or plays; whatever only reads leaves it as it was. Four copies of the core: one
 * plays, one is silent and handed its state, two are handed it and play on, the call made in one of them alone: a hole is heard as a difference. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_abi) X(lb_key) X(lb_button) X(lb_turn) X(lb_step) X(lb_set) X(lb_tempo) X(lb_x_step) \
    X(lb_x_parts) X(lb_x_read) X(lb_break_go) X(lb_breaks) X(lb_break_name) X(lb_bseq_edit) X(lb_seq) X(lb_model) X(lb_pic) X(lb_wave) X(lb_save) X(lb_edition) \
    X(lb_fm1_export) X(lb_fm1_put) X(lb_fm1_diff) X(lb_fm1_list) X(lb_patterns) X(lb_view_edit) \
    X(lb_twin_size) X(lb_twin_serial) X(lb_twin_take) X(lb_twin_put) X(lb_state_size) X(lb_state_get) X(lb_state_diff) X(lb_state_step) X(lb_state_put) \
    X(lb_kick_size) X(lb_kick_read) X(lb_kick_render) X(lb_kick_pic_of) X(lb_kick_name) X(lb_kick_put) X(lb_kick_mix) X(lb_piece_crc) X(lb_bank_swap) \
    X(lb_pat_size) X(lb_pat_read) X(lb_pat_info) X(lb_pat_put) X(lb_fm1_put_pats) X(lb_pat_render) X(lb_pat_owns) X(lb_pat_own)
#include "testcore.h"
#define IMG (1u << 20)
#define SEC 44100
static core_t L, S, A, Q;                 /* the one that plays, the silent one, the two compared: always run alike, so that what no hand-over carries (the
                                          * DELAY's line, lbtwin.c) is the same in both */
static lb_xpart_t xp[128];
static int xn;
static uint8_t *tw, *tw2, *tw3, *snd, *raw[3], *pln[3], *out;
static uint8_t img[3][IMG];
static char what[96], rep[1024];

static void hand(core_t *c)               /* one thing a hand does (never PLAY: the test's own) */
{
    int a = R(12), b = R(4), d = R(21) - 10, k;
    switch (R(12)) {
    case 0: case 1: case 2: c->lb_step_(1, b, R(64), 0, 0); break;
    case 3: c->lb_step_(2, b, R(64), R(4), d); break;
    case 4: c->lb_step_(3, b, R(4), R(4), d); break;
    case 5: case 6: c->lb_step_(4, 0, R(32), R(4), d); break;
    case 7: c->lb_set_(R(6), b, d); break;
    case 8: k = R(xn), c->lb_x_step_(xp[k].ad, b, d, 0); break;
    case 9: c->lb_break_go_(R(6)); break;
    case 10: c->lb_bseq_edit_(R(6), b, R(16)); break;
    default: c->lb_step_(5, a * 5 + b, 0, 0, 0); break;
    }
}
static void give(core_t *a, core_t *b)    /* b made the same as a, its break with it */
{
    a->lb_twin_take_(LB_TWIN_STATE, tw);
    a->lb_twin_take_(LB_TWIN_SOUND, snd);
    b->lb_twin_put_(LB_TWIN_SOUND, snd);
    ok(b->lb_twin_put_(LB_TWIN_STATE, tw), "the hand-over", what);
    b->ms = a->ms, b->fr = a->fr;
}
static void play(core_t *c, int on)
{
    static lb_seq_t q;
    c->lb_seq_(&q);
    if (q.playing != on)
        c->lb_button_(LB_PLAY, 1), run(c, 900), c->lb_button_(LB_PLAY, 0), run(c, 900);
}
static float loud;
static int part(core_t *c)                /* the audio up to its next millisecond, that done before it: how much */
{
    int m;
    for (; c->fr >= (uint64_t)(c->ms + 1u) * 441u / 10u; c->ms++)
        c->lb_ms_(c->ms % 15u == 0u);
    m = (int)((uint64_t)(c->ms + 1u) * 441u / 10u - c->fr);
    c->lb_audio_ex_(lr, st, (uint32_t)m);
    c->fr += (uint64_t)m;
    return m;
}
static int same_sound(int frames)         /* A and Q on together: the same to the bit; what differs, from where (0: nowhere) */
{
    static float was[2 * 64];
    int at = 0, i, m, r = 0;
    while (at < frames && !r) {
        m = part(&A);
        memcpy(was, lr, (size_t)m * 8u);
        r = part(&Q) != m || memcmp(was, lr, (size_t)m * 8u) ? at + 1 : 0;
        for (i = 0; i < 2 * m; i++)
            loud = fabsf(lr[i]) > loud ? fabsf(lr[i]) : loud;
        at += m;
    }
    return r;
}
static void state(int i) { S.lb_state_get_(raw[i], pln[i]); }
#define P_BITS (1u << LB_ST_PATTERN | 1u << LB_ST_BRKSEQ | 1u << LB_ST_KICKSEL | 1u << LB_ST_BRKSEL)

/* what only reads: done twice (its scratch the same both times), the whole of the core's memory between */
#define READS(name, calls) do { \
    int j_; \
    for (j_ = 0; j_ < 2; j_++) { calls; S.lb_twin_take_(LB_TWIN_STATE, j_ ? tw3 : tw2); } \
    ok(!memcmp(tw2, tw3, S.lb_twin_size_(LB_TWIN_STATE)), name " only reads", what); } while (0)
static void reads_state(const char *n)    /* and nothing a SAVE keeps moved (raw[0] before) */
{
    state(1);
    ok(!memcmp(raw[0], raw[1], S.lb_state_size_()), n, what);
}

static uint8_t all[2][64][512], pic[64][40];
static float wa[2][SEC * 4];
static void read_all(int i)
{
    int p;
    for (p = 0; p < 64; p++)
        ok(S.lb_pat_read_(0, 0, p, all[i][p]), "a pattern read", what);
}
static void patterns(int round)
{
    const uint32_t n = L.lb_pat_size_();
    static lb_seq_t q;
    static lb_patinfo_t in;
    static uint8_t own[2][64][3], b[4][512];
    uint32_t len[3], r1, r2;
    lb_diff_t df;
    int p, k, i, from, to, cur;
    give(&L, &S);
    S.lb_seq_(&q);
    cur = q.pat;
    state(0);
    give(&L, &S);
    READS("lb_pat_read", read_all(0));
    READS("lb_pat_info", ok(S.lb_pat_info_(all[0][cur], &in), "its picture", what));
    reads_state("the patterns read: nothing moved");
    give(&L, &S);
    S.lb_patterns_(pic[0]);
    S.lb_pat_owns_(own[0][0]);
    for (p = 0; p < 64; p++) {
        int d, m = 1, h[4];
        ok(S.lb_pat_info_(all[0][p], &in) && (!pic[p][0] || !memcmp(in.pic, pic[p], 40)), "a pattern's picture as the core's own", what);
        memcpy(pic[p], in.pic, 40);      /* (a group never saved: all 0 there) */
        ok(in.kick == own[0][p][0] && in.brk == own[0][p][1] && in.bseq == own[0][p][2], "its own kick, break, BRK SEQ", what);
        for (d = 0; d < 4; d++) {
            const uint8_t *g = pic[p] + 4 + 8 * d;
            for (h[d] = 0, i = 0; i < pic[p][d] * 16; i++)
                h[d] += g[i >> 3] >> (i & 7) & 1;
            m = pic[p][d] > m ? pic[p][d] : m;
        }
        ok(in.bars == m && in.hits[0] == h[0] && in.hits[1] == h[1] && in.hits[2] == h[2] && in.hits[3] == h[3], "its bars, its notes", what);
    }
    /* one put in another's place, then everything as before */
    for (k = 0; k < 4; k++) {
        from = k ? R(64) : cur, to = k == 1 ? cur : k == 2 ? (cur & 48) + R(16) : R(64);
        give(&L, &S);
        state(0);
        give(&L, &S);
        len[0] = S.lb_fm1_export_(img[0], IMG, rep, sizeof rep);
        ok(L.lb_pat_put_(to, all[0][from]), "a pattern put", what);
        give(&L, &S);
        read_all(1);
        for (p = 0; p < 64; p++)
            ok(!memcmp(all[1][p], all[0][p == to ? from : p], n), p == to ? "it is the one put" : "the others not touched", what);
        ok(S.lb_piece_crc_(all[1][to]) == S.lb_piece_crc_(all[0][from]) && S.lb_piece_crc_(all[1][to]), "lb_piece_crc the same", what);
        len[1] = S.lb_fm1_export_(img[1], IMG, rep, sizeof rep);
        ok(!S.lb_fm1_diff_(img[0], len[0], img[1], len[1], &df) && !(df.pat[to >> 5 ^ 1]) && !(df.pat[to >> 5] & ~(1u << (to & 31))),
           "on the FM-1: that pattern alone", what);
        give(&L, &S);
        state(1);
        ok(!(S.lb_state_diff_(pln[0], pln[1]) & ~P_BITS), "nothing but the pattern", what);
        give(&L, &S);
        S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw[0], pln[0]);
        ok(L.lb_state_put_(out, 1) == 1, "UNDO", what);
        give(&L, &S);
        read_all(1);
        ok(!memcmp(all[1], all[0], sizeof all[0]), "UNDO: every pattern back", what);
        if (R(2))
            run(&L, 1 + R(SEC));
        give(&L, &S);
        read_all(0);
        S.lb_seq_(&q);
        cur = q.pat;
        S.lb_pat_owns_(own[0][0]);
    }
    /* emptied; its own kick, break, BRK SEQ */
    to = R(2) ? cur : R(64), from = R(64);
    ok(L.lb_pat_put_(to, 0), "a pattern emptied", what);
    {
        const int v[3] = {R(21), R(L.lb_breaks_() + 1), R(5) ? R(57) : 255};
        for (i = 0; i < 3; i++)
            ok(L.lb_pat_own_(from, i, v[i]), "a pattern's own", what);
        ok(!L.lb_pat_own_(from, 0, 21) && !L.lb_pat_own_(from, 1, L.lb_breaks_() + 1) && !L.lb_pat_own_(64, 0, 0) && !L.lb_pat_own_(from, 2, 57) &&
           !L.lb_pat_own_(from, 3, 0) && !L.lb_pat_own_(from, 0, -1), "what isn't one refused", what);
        give(&L, &S);
        S.lb_pat_owns_(own[1][0]);
        for (p = 0; p < 64; p++)
            for (i = 0; i < 3; i++)
                ok(own[1][p][i] == (p == from ? v[i] : p == to ? 0 : own[0][p][i]), "whose own", what);
        ok(S.lb_pat_read_(0, 0, to, b[0]) && S.lb_pat_info_(b[0], &in) && (to == from || !(in.hits[0] | in.hits[1] | in.hits[2] | in.hits[3] | in.hits[4])), "empty", what);
    }
    /* the exchange: as lb_fm1_put, byte for byte */
    give(&L, &S);
    read_all(1);
    {
        static uint8_t bl[8 * 512], tt[8];
        static lb_pick_t pk[8];
        const int np = 1 + R(8);
        const uint8_t *fm1 = img[0];
        uint32_t fn = len[0];
        for (i = 0; i < np; i++) {
            pk[i].kind = LB_PICK_PATTERN, pk[i].from = (uint8_t)R(64), pk[i].to = tt[i] = (uint8_t)R(64);
            memcpy(bl + (uint32_t)i * n, all[1][pk[i].from], n);
        }
        r1 = S.lb_fm1_put_(fm1, fn, pk, np, img[1], IMG, rep, sizeof rep);
        give(&L, &S);
        READS("lb_fm1_put_pats", r2 = S.lb_fm1_put_pats_(fm1, fn, bl, tt, np, img[2], IMG));
        ok(r1 && r1 == r2 && !memcmp(img[1], img[2], r1), "lb_fm1_put_pats as lb_fm1_put", what);
        for (i = 0; i < np; i++)
            if (tt[i] != tt[np - 1])
                ok(S.lb_pat_read_(img[2], r2, tt[i], b[0]), "read back from the FM-1's", what);
        {                                /* (its own break not among the FM-1's: another of its tempo, as the exchange does) */
            static lb_patinfo_t a2;
            const uint8_t *was = all[1][pk[np - 1].from];
            ok(S.lb_pat_read_(img[2], r2, tt[np - 1], b[0]) && S.lb_pat_info_(b[0], &in) && S.lb_pat_info_(was, &a2) &&
               (strcmp(in.brkname, a2.brkname) ? in.brkname[0] && a2.brkname[0] && !memcmp(in.pic, a2.pic, 40) : !memcmp(b[0], was, n)),
               "read back from the FM-1's: the same block", what);
        }
        bl[R((int)n * np)] ^= 1u + (uint32_t)R(255);
        ok(!S.lb_fm1_put_pats_(fm1, fn, bl, tt, np, img[2], IMG), "a damaged one: nothing sent", what);
    }
    /* bad blocks */
    for (i = 0; i < 40; i++) {
        memcpy(b[1], all[1][R(64)], n);
        if (i < 20)
            b[1][R((int)n)] ^= 1u << R(8);
        else
            for (k = R((int)n); k < (int)n; k++)
                b[1][k] = i < 30 ? 0u : (uint8_t)R(256);
        if (!memcmp(b[1], all[1][0], n))
            continue;
        for (k = 0; k < 64 && memcmp(b[1], all[1][k], n); k++) {}
        ok(k < 64 || (!L.lb_pat_put_(R(64), b[1]) && !S.lb_pat_info_(b[1], &in) && !S.lb_piece_crc_(b[1]) && !S.lb_pat_render_(b[1], wa[0], 100)),
           "a damaged block refused", what);
    }
    ok(!L.lb_pat_put_(64, all[1][0]) && !L.lb_pat_put_(-1, all[1][0]) && !S.lb_pat_read_(0, 0, 64, b[1]) && !S.lb_pat_read_(img[0], 1000, 0, b[1]), "no such pattern", what);
    give(&L, &S);
    read_all(0);
    ok(!memcmp(all[0], all[1], sizeof all[0]), "the bad ones changed nothing", what);
    if (round % 3 == 0) {                /* heard alone, as often as asked the same, nothing left of it */
        S.lb_seq_(&q);
        p = R(2) ? q.pat : R(64);
        (void)S.lb_pat_render_(all[0][p], wa[0], 1);   /* (its scratch, once) */
        S.lb_twin_take_(LB_TWIN_STATE, tw2);
        r1 = S.lb_pat_render_(all[0][p], wa[0], SEC * 2);
        S.lb_twin_take_(LB_TWIN_STATE, tw3);
        ok(!memcmp(tw2, tw3, S.lb_twin_size_(LB_TWIN_STATE)), "lb_pat_render only reads", what);
        r2 = S.lb_pat_render_(all[0][p], wa[1], SEC * 2);
        ok(r1 > SEC / 2 && r1 == r2 && !memcmp(wa[0], wa[1], r1 * 8u), "a pattern heard alone, twice the same", what);
    }
}
static void no_hole(void)                 /* the same block put where it was: the music not touched; one put in another pattern: neither */
{
    static uint8_t b[2][512];
    static lb_seq_t q;
    int p, r;
    give(&L, &S);
    S.lb_seq_(&q);
    p = q.pat;
    S.lb_pat_read_(0, 0, p, b[0]);
    S.lb_pat_read_(0, 0, R(64), b[1]);
    give(&L, &Q), give(&L, &A);
    ok(A.lb_pat_put_(p, b[0]), "put again", what);
    r = same_sound(SEC / 2);
    ok(!r, "the pattern playing put again: no hole", what);
    ok(A.lb_pat_put_(p ^ (1 + R(63)), b[1]), "put elsewhere", what);
    r = same_sound(SEC / 2);
    ok(!r, "another pattern put: not heard", what);
}

static uint8_t kb[21][1024], ka[1024], kc[1024];
static const int KN[7] = {1, 2, 4, 8, 16, 32, 64};
static void kicks(int round)
{
    const uint32_t n = L.lb_kick_size_();
    static lb_list_t ls;
    static lb_model_t m;
    static float p1[5 * 500], p2[5 * 500];
    char nm[24];
    int k, i, j, live, to, r;
    give(&L, &S);
    state(0);
    give(&L, &S);
    S.lb_model_(&m);
    live = m.kslot - 1;
    for (k = 0; k < 20; k++)
        S.lb_kick_read_(0, 0, k, kb[k]);
    S.lb_fm1_list_(0, 0, &ls);
    k = R(20);
    READS("lb_kick_pic_of", ok(S.lb_kick_pic_of_(kb[k], 500, 400, p1), "a kick's picture", what));
    READS("lb_kick_name", S.lb_kick_name_(kb[k], nm, sizeof nm));
    READS("lb_kick_mix", S.lb_kick_mix_(kb[k], kb[live], 5, ka));
    reads_state("the kicks read: nothing moved");
    give(&L, &S);
    for (k = 0; k < 20; k++) {
        ok(S.lb_kick_name_(kb[k], nm, sizeof nm) == (int)strlen(ls.kick[k]) && !strcmp(nm, ls.kick[k]), "a kick's name as the exchange's", what);
        if (round)
            continue;
        ok(S.lb_kick_pic_of_(kb[k], 500, 400, p1), "each kick's picture", what);
        for (r = 0, i = 0; i < 2500; i++)
            r |= p1[i] != 0.0f;
        ok(r, "a picture with something in it", what);
    }
    ok(S.lb_kick_pic_of_(kb[live], 500, 400, p1) == S.lb_pic_(0, 500, 400, p2) && !memcmp(p1, p2, sizeof p1), "the kick in hand: lb_pic's picture", what);
    /* two kicks mixed */
    k = R(20), i = R(20);
    ok(S.lb_kick_mix_(kb[k], kb[i], 127, ka) && !memcmp(ka, kb[i], n), "all of it kept", what);
    ok(S.lb_kick_mix_(kb[k], kb[i], 0, ka) && !memcmp(ka, kb[k], n), "nothing kept", what);
    r = R(128);
    S.lb_kick_mix_(kb[k], kb[i], (uint32_t)r, ka), S.lb_kick_mix_(kb[i], kb[k], (uint32_t)(127 ^ r), kc);
    ok(!memcmp(ka, kc, n), "two halves are one whole", what);
    /* put: in memory `to`, then in hand */
    k = R(20), to = R(2) ? live : R(20);
    ok(L.lb_kick_put_(to, kb[k]), "a kick put", what);
    give(&L, &S);
    for (i = 0; i < 20; i++) {
        S.lb_kick_read_(0, 0, i, ka);
        ok(i == to ? S.lb_piece_crc_(ka) == S.lb_piece_crc_(kb[k]) : !memcmp(ka, kb[i], n), i == to ? "it is the one put" : "the other kicks not touched", what);
    }
    give(&L, &S);
    state(1);
    ok(!(S.lb_state_diff_(pln[0], pln[1]) & ~(1u << LB_ST_KICK)), "nothing but the kick", what);
    give(&L, &S);
    S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw[0], pln[0]);
    ok(L.lb_state_put_(out, 1) == 1, "UNDO", what);
    give(&L, &S);
    for (i = 0; i < 20; i++) {
        S.lb_kick_read_(0, 0, i, ka);
        ok(!memcmp(ka, kb[i], n), "UNDO: every kick back", what);
    }
    give(&L, &Q), give(&L, &A);
    ok(A.lb_kick_put_(-1, kb[live]), "the kick in hand put again", what);
    r = same_sound(SEC / 2);
    ok(!r, "the kick in hand put again: no hole", what);
    ok(L.lb_kick_put_(-1, kb[R(20)]), "another in hand", what);
    run(&L, SEC / 4);
    for (i = 0; i < 30; i++) {
        memcpy(ka, kb[R(20)], n);
        if (i < 10)
            ka[R(4)] ^= 1u + (uint32_t)R(255);
        else if (i < 20)
            for (j = 8; j < 144; j++)
                ka[j] = 0xFF;
        else
            for (j = 0; j < (int)n; j++)
                ka[j] = (uint8_t)R(256);
        ok(!L.lb_kick_put_(R(20), ka) && !S.lb_kick_pic_of_(ka, 100, 400, p1) && !S.lb_kick_name_(ka, nm, sizeof nm) && !S.lb_kick_mix_(ka, kb[0], 1, kc) &&
           !S.lb_kick_mix_(kb[0], ka, 1, kc), "a damaged kick refused", what);
    }
    ok(!L.lb_kick_put_(20, kb[0]) && !L.lb_kick_put_(-2, kb[0]), "no such kick", what);
}
static int group(const lb_xpart_t *p, int k)   /* which part of the kick a knob is of, by the menu's own tabs; 0: it is of two, or no sound's */
{
    const int a = p->ad.a;
    if (a == 68 || a == 70 || a == 79 || a == 103 || (a == 64 && k == 3)) return LB_KP_HIT;
    if (a == 69 || a == 104 || a == 108 || (a == 72 && k < 2) || (a == 106 && k == 1) || (a == 64 && k == 2)) return LB_KP_PUNCH;
    if (a == 80 && k == 2) return 0;      /* (SUB DRIVE: the SUB's own effect, or DISTO's KEEP SUB) */
    if (a == 71 || a == 72 || a == 73 || a == 75 || a == 101 || a == 102 || a == 112 || (a == 109 && k == 1) || (a == 106 && k == 2) || (a == 64 && k == 1)) return LB_KP_SUB;
    if (a == 74 || a == 76 || a == 77 || a == 78 || a == 105 || a == 107) return a == 76 && k == 3 ? LB_KP_SUB : LB_KP_TAIL;   /* (76's K4: the SUB's DECAY) */
    if ((a >= 80 && a <= 88) || a == 110 || a == 111 || a == 13 || a == 14) return LB_KP_DIRT;
    if (a >= 89 && a <= 92) return LB_KP_EQ;
    if (a == 66 || a == 109) return LB_KP_LEVEL;
    return 0;
}
static void parts(void)                   /* every knob of a kick turned: what it moves is its part's, and no other's */
{
    const uint32_t n = L.lb_kick_size_();
    static lb_model_t m;
    int i, k, j, d, live, moved = 0;
    give(&L, &S);
    S.lb_model_(&m);
    live = m.kslot - 1;
    for (i = 0; i < xn; i++)
        for (k = 0; k < 4; k++) {
            const int g = group(&xp[i], k);
            for (d = -9; g && d <= 9; d += 6) {
                S.lb_kick_read_(0, 0, live, ka);
                S.lb_x_step_(xp[i].ad, k, d, 0);
                S.lb_kick_read_(0, 0, live, kc);
                moved += memcmp(ka, kc, n) != 0;
                snprintf(what, sizeof what, "%.11s, %.15s, K%d %+d", xp[i].sect, xp[i].part, k + 1, d);
                ok(S.lb_kick_mix_(ka, kc, (uint32_t)g, kb[20]) && !memcmp(kb[20], kc, n), "a knob moves its own part", what);
                for (j = 0; j < 7; j++)
                    ok(KN[j] == g || (S.lb_kick_mix_(ka, kc, (uint32_t)KN[j], kb[20]) && !memcmp(kb[20], ka, n)), "and no other", what);
            }
        }
    ok(moved > 200, "the knobs turned", "the parts");
}

static uint8_t *bank2(const uint8_t *b, uint32_t n)   /* the bank and one more at its end: a break of its own name, another tempo, on the third's sound */
{
    uint8_t *o = malloc(n + 168u), *s;
    uint32_t i, off, bpm = 14000u;
    uint16_t c;
    memcpy(&c, b + 6, 2);
    s = o + 16u + 168u * c;              /* (its slot) */
    memcpy(o, b, 16u + 168u * c);
    memcpy(o + 16u + 168u * c, b + 16u + 168u * 2u, 168);
    memcpy(o + 16u + 168u * (c + 1u), b + 16u + 168u * c, n - 16u - 168u * c);
    c++;
    memcpy(o + 6, &c, 2);
    memcpy(&off, o + 8, 4);
    off += 168u;
    memcpy(o + 8, &off, 4);
    for (i = 0; i < c; i++) {
        memcpy(&off, o + 16u + 168u * i + 24u, 4);
        off += 168u;
        memcpy(o + 16u + 168u * i + 24u, &off, 4);
    }
    memset(s, 0, 12), memcpy(s, "MINE 1", 6);
    memcpy(s + 12, &bpm, 4);
    return o;
}
static void banks(uint8_t *was, uint32_t n)   /* a longer one under the music, the old one gone at once (written over) */
{
    uint8_t *nb = bank2(was, n), *old = malloc(n + 168u), *bad_ = malloc(n + 168u);
    const int c = L.lb_breaks_();
    static float w1[4 * 256], w2[4 * 256], s1[64], s2[64];
    static lb_seq_t q;
    char a[20], b[20];
    int i, r, k, t;
    for (i = 0; i < 24; i++) {            /* bad ones first */
        uint32_t o = i < 4 ? (uint32_t)i * 4u : 16u + 168u * (uint32_t)R(c) + (uint32_t)(i < 12 ? 27 : i < 20 ? 31 : 0);
        o += i == 2 ? 3u : 0u;
        memcpy(bad_, nb, n + 168u);
        if (o == 12u)
            continue;                     /* (the sum of 34 MB isn't worked out under the music) */
        bad_[o] ^= 0x80u;
        ok(!L.lb_bank_swap_(bad_, n + 168u), "a bad bank refused", what);
    }
    ok(!L.lb_bank_swap_(nb, n / 2u) && !L.lb_bank_swap_(nb, 100u) && !L.lb_bank_swap_(0, 0u) && L.lb_breaks_() == c, "a bank cut short refused", what);
    play(&L, 1);
    L.lb_break_go_(3);
    run(&L, SEC);
    for (t = 0; t < 2; t++) {             /* playing one break; one coming in */
        const uint32_t on = t ? n + 168u : n;
        memcpy(old, t ? nb : was, on);
        L.lb_bank_(old, on), Q.lb_bank_(t ? nb : was, on);
        if (t) {
            L.lb_break_go_(5);
            run(&L, SEC / 2 + R(SEC / 4));
        }
        give(&L, &Q), give(&L, &A);
        A.lb_bank_(old, on);
        for (i = 0; i < 2 * SEC - 64; i += k)   /* (Q first: what it was handed points into the old one too) */
            k = part(&Q), memcpy(wa[0] + 2 * i, lr, (size_t)k * 8u);
        ok(L.lb_bank_swap_(nb, n + 168u) && A.lb_bank_swap_(nb, n + 168u), "a longer bank swapped in", what);
        memset(old, 0x55, on);
        for (i = 0, r = 0; i < 2 * SEC - 64; i += k)
            k = part(&A), r |= memcmp(wa[0] + 2 * i, lr, (size_t)k * 8u);
        ok(!r, "the music goes on through it", t ? "a break coming in" : "a break playing");
    }
    ok(L.lb_breaks_() == c + 1, "one break more", what);
    ok(!L.lb_bank_swap_(was, n), "never a shorter one", what);
    ok(S.lb_bank_swap_(nb, n + 168u), "the silent one given it too", what);
    L.lb_break_go_(c);
    run(&L, 6 * SEC);
    L.lb_seq_(&q);
    ok(!strncmp(q.brkname, "MINE 1", 6), "the new break plays", what);
    give(&L, &S);
    for (i = 0; i <= c; i++)
        ok(L.lb_break_name_(i, a, sizeof a) && S.lb_break_name_(i, b, sizeof b) && !strcmp(a, b) && (i == c || !strncmp(a, (char *)was + 16 + 168 * i, 12)), "the names in both", what);
    L.lb_wave_(w1, 256, s1, &k), S.lb_wave_(w2, 256, s2, &r);
    ok(k == r && !memcmp(w1, w2, sizeof w1), "the same wave in both", what);
    ok(S.lb_pat_read_(0, 0, 0, kb[0]) && L.lb_pat_own_(3, 1, c + 1), "a pattern's own: the new one", what);
    give(&L, &S);
    {
        static lb_patinfo_t in;
        S.lb_pat_read_(0, 0, 3, kb[0]);
        ok(S.lb_pat_info_(kb[0], &in) && in.brk == c + 1 && !strcmp(in.brkname, "MINE 1"), "by its name in the block", what);
        Q.lb_bank_(was, n);
        ok(Q.lb_pat_put_(2, kb[0]) && Q.lb_pat_info_(kb[0], &in) && !in.brk && !strcmp(in.brkname, "MINE 1"), "where it isn't: its name still said", what);
    }
}

int main(int argc, char **argv)
{
    static uint8_t *bank;
    long n = 0;
    int i, k, rounds = 9;
    setvbuf(stdout, 0, _IONBF, 0);
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : 0;
    if (!f || !load(&L, argv[1]) || !load(&S, argv[1]) || !load(&A, argv[1]) || !load(&Q, argv[1]))
        return puts("piecetest LIBRARY BANK [seed] [backup]"), 2;
    fseek(f, 0, SEEK_END), n = ftell(f), rewind(f);
    bank = malloc((size_t)n);
    n = (long)fread(bank, 1, (size_t)n, f);
    fclose(f);
    rs = argc > 3 ? (uint32_t)atoi(argv[3]) | 1u : 1u;
    L.lb_bank_(bank, (uint32_t)n), S.lb_bank_(bank, (uint32_t)n), A.lb_bank_(bank, (uint32_t)n), Q.lb_bank_(bank, (uint32_t)n);
    L.lb_init_(5000), S.lb_init_(100), A.lb_init_(100), Q.lb_init_(100);
    ok(L.lb_abi_() == LB_ABI, "the version", "the start");
    tw = malloc(L.lb_twin_size_(LB_TWIN_STATE)), tw2 = malloc(L.lb_twin_size_(LB_TWIN_STATE)), tw3 = malloc(L.lb_twin_size_(LB_TWIN_STATE));
    snd = malloc(L.lb_twin_size_(LB_TWIN_SOUND)), out = malloc(L.lb_state_size_());
    for (i = 0; i < 3; i++)
        raw[i] = malloc(L.lb_state_size_()), pln[i] = malloc(L.lb_state_size_());
    ok(L.lb_pat_size_() <= 512u && L.lb_kick_size_() <= 1024u, "a block's size", "the start");
    xn = L.lb_x_parts_(0, xp, 128);
    run(&L, 900);
    for (i = 0; i < rounds; i++) {
        snprintf(what, sizeof what, "round %d", i);
        for (k = 20 + R(30); k > 0; k--) {
            hand(&L);
            run(&L, 50 + R(2000));
        }
        play(&L, i % 3 != 1);
        run(&L, 5 * SEC);                 /* (what was picked for the loop's end is in: a SAVE counts it from the pick on) */
        patterns(i);
        loud = 0.0f;
        no_hole();
        ok(i % 3 == 1 || loud > 0.01f, "something to hear", what);
        kicks(i);
    }
    parts();
    snprintf(what, sizeof what, "the bank");
    banks(bank, (uint32_t)n);
    printf("piecetest: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
