/* LOAF BREAKER VST (28 Dec 2026): the one window's sounds, patterns, chains, rhythms and breaks (lbpiece.c): piecetest LIBRARY BANK [seed] [a backup].
 * Everything asked here (lbcore.h, ABI 37) against what the core itself says or plays; whatever only reads leaves it as it was. Four copies of the core: one
 * plays, one is silent and handed its state, two are handed it and play on, the call made in one of them alone: a hole is heard as a difference. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_abi) X(lb_key) X(lb_button) X(lb_turn) X(lb_step) X(lb_set) X(lb_tempo) X(lb_x_step) \
    X(lb_x_parts) X(lb_x_read) X(lb_break_go) X(lb_breaks) X(lb_break_name) X(lb_bseq_edit) X(lb_seq) X(lb_model) X(lb_pic) X(lb_wave) X(lb_save) X(lb_edition) \
    X(lb_fm1_export) X(lb_fm1_put) X(lb_fm1_diff) X(lb_fm1_list) X(lb_patterns) X(lb_view_edit) \
    X(lb_twin_size) X(lb_twin_serial) X(lb_twin_take) X(lb_twin_put) X(lb_state_size) X(lb_state_get) X(lb_state_diff) X(lb_state_step) X(lb_state_put) \
    X(lb_kick_size) X(lb_kick_read) X(lb_kick_render) X(lb_kick_pic_of) X(lb_kick_name) X(lb_kick_put) X(lb_kick_mix) X(lb_piece_crc) X(lb_bank_swap) \
    X(lb_pat_size) X(lb_pat_read) X(lb_pat_info) X(lb_pat_put) X(lb_fm1_put_pats) X(lb_pat_render) X(lb_pat_owns) X(lb_pat_own) \
    X(lb_key_index) X(lb_chains) X(lb_chain_do) X(lb_kkeys) X(lb_kkeys_do) X(lb_drum_size) X(lb_drum_read) X(lb_drum_put) X(lb_drum_name) X(lb_drum_render)
#include "testcore.h"
#define IMG (1u << 20)
#define SEC 44100
static core_t L, S, A, Q;                 /* the one that plays, the silent one, the two compared: always run alike, so that what no hand-over carries (the
                                          * DELAY's line, lbtwin.c) is the same in both */
static lb_xpart_t xp[128];
static int xn;
static uint8_t *tw, *tw2, *tw3, *snd, *raw[3], *pln[3], *out;
static uint8_t img[3][IMG], *bak;         /* (an FM-1's backup, if one is given: every other round's exchange is with it) */
static uint32_t bakn;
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
static void twice(core_t *a, core_t *b) { give(&L, a), give(&L, b); }   /* the two compared, both as the one that plays */
static void play(core_t *c, int on)
{
    static lb_seq_t q;
    c->lb_seq_(&q);
    if (q.playing != on)
        c->lb_button_(LB_PLAY, 1), run(c, 900), c->lb_button_(LB_PLAY, 0), run(c, 900);
}
static float loud;
static int dr_hits, dr_loud;                       /* (the drums heard alone that were: some rounds' levels are down) */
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
        const uint8_t *fm1 = bak && round & 1 ? bak : img[0];
        uint32_t fn = bak && round & 1 ? bakn : len[0];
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
    twice(&Q, &A);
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
    twice(&Q, &A);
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

/* the chains, against a list of the test's own; then one played */
static uint8_t cw[8][8], ct[8];
static int c_out(uint8_t *t, int b) { memmove(t + b, t + b + 1, (size_t)(7 - b)); t[7] = 0; return 1; }
static int c_in(uint8_t *t, int b, int v)  /* put in before place b: the order of what is there kept, the empty places squeezed as little as they have to be */
{
    int h;
    for (h = b; h < 8 && t[h]; h++) {}
    if (h < 8)
        memmove(t + b + 1, t + b, (size_t)(h - b)), t[b] = (uint8_t)v;
    else {
        for (h = b - 1; h >= 0 && t[h]; h--) {}
        if (h < 0)
            return 0;
        memmove(t + h, t + h + 1, (size_t)(b - 1 - h)), t[b - 1] = (uint8_t)v;
    }
    return 1;
}
static int pat_now(core_t *c) { static lb_seq_t q; c->lb_seq_(&q); return q.pat; }
static int until_other(core_t *c, int p)   /* on until another pattern than p plays (12 s at the most): it */
{
    int i;
    for (i = 0; i < 1200 && pat_now(c) == p; i++)
        run(c, SEC / 100);
    return pat_now(c);
}
static void chains(int round)
{
    static lb_chains_t o;
    int i, a, b, c, op, r, want, p0;
    give(&L, &S);
    state(0);
    give(&L, &S);
    S.lb_chains_(&o);
    memcpy(cw, o.it, 64), memcpy(ct, o.then, 8);
    ok(o.nthen == 10 && !strcmp(o.thenname[0], "LOOP") && !strcmp(o.thenname[9], "STOP"), "THEN's names", what);
    for (i = 0; i < 40; i++) {
        op = R(8), op = op == 3 || op == 4 ? 1 : op == 5 && R(4) ? 0 : op > 5 ? op - 6 : op;
        a = R(8), b = R(10) - 1, c = op == 2 ? R(12) - 1 : R(66) - (op ? 1 : 1 + R(2) * R(66));
        c = !op && c < -1 ? -1 : c;
        want = 1;
        if (op == 0)
            want = b >= 0 && b < 8 && c < 64 && (c < 0 ? c_out(cw[a], b) : (cw[a][b] = (uint8_t)(c + 1), 1));
        else if (op == 1)
            want = b >= 0 && b < 9 && c >= 0 && c < 64 && c_in(cw[a], b, c + 1);
        else if (op == 2)
            want = c >= 0 && c < 10 && (ct[a] = (uint8_t)c, 1);
        else
            memset(cw[a], 0, 8), ct[a] = 0;
        ok(L.lb_chain_do_(op, a, b, c) == want, "a chain written, or refused", what);
        give(&L, &S);
        S.lb_chains_(&o);
        ok(!memcmp(o.it, cw, 64) && !memcmp(o.then, ct, 8), "the chains as written, no other touched", what);
    }
    ok(!L.lb_chain_do_(0, 8, 0, 0) && !L.lb_chain_do_(0, -1, 0, 0) && !L.lb_chain_do_(6, 0, 0, 0) && !L.lb_chain_do_(-1, 0, 0, 0), "no such chain", what);
    give(&L, &S);
    READS("lb_chains", S.lb_chains_(&o));
    state(1);
    ok(!(S.lb_state_diff_(pln[0], pln[1]) & ~(1u << LB_ST_PATTERN)), "nothing but the chains", what);
    give(&L, &S);
    S.lb_chains_(&o);
    memcpy(cw, o.it, 64);
    S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw[0], pln[0]);
    ok(L.lb_state_put_(out, 1) == 1, "UNDO", what);
    give(&L, &S);
    state(2);
    ok(!(S.lb_state_diff_(pln[0], pln[2])), "UNDO: the chains back", what);
    /* played: four patterns of the group in hand; two or three of them no chain */
    a = R(8), L.lb_chain_do_(5, a, 0, 0);
    give(&L, &S);
    c = pat_now(&L) & 48;
    for (i = 0; i < 4; i++) {
        ok(i == 0 || !L.lb_chain_do_(3, a, 0, 0), "4 or 8 patterns: else not played", what);
        ok(L.lb_chain_do_(1, a, i, c + (i * 5 + round) % 16), "a pattern put in", what);
    }
    p0 = pat_now(&L);
    ok(L.lb_chain_do_(3, a, 0, 0), "a chain played", what);
    L.lb_chains_(&o);
    if (round % 3 == 1) {                 /* (stopped) */
        ok(o.run == a && o.pos == 0 && pat_now(&L) == c + round % 16, "stopped: on its first pattern", what);
        L.lb_chain_do_(4, 0, 0, 0);
        L.lb_chains_(&o);
        ok(o.run < 0 && o.ask < 0, "no chain any more", what);
        return;
    }
    ok(p0 == c + round % 16 ? o.run == a : o.ask == a && pat_now(&L) == p0, "it waits for the loop's end", what);
    if (p0 != c + round % 16)
        ok(until_other(&L, p0) == c + round % 16, "its first comes in", what);
    run(&L, SEC / 50);
    L.lb_chains_(&o);
    ok(o.run == a && o.pos == 0 && o.ask < 0, "it plays, from its first place", what);
    r = pat_now(&L);
    /* the place playing followed as others come and go */
    ok(L.lb_chain_do_(1, a, 0, c + 15) && (L.lb_chains_(&o), o.pos == 1) && L.lb_chain_do_(0, a, 0, -1) && (L.lb_chains_(&o), o.pos == 0), "the place playing followed", what);
    ok(until_other(&L, r) == c + (5 + round) % 16, "then its second", what);
    run(&L, SEC / 50);
    L.lb_chains_(&o);
    ok(o.run == a && o.pos == 1, "its second place", what);
    twice(&Q, &A);
    ok(A.lb_chain_do_(4, 0, 0, 0), "no chain", what);
    r = same_sound(SEC / 8);
    ok(!r, "the chain left: no hole", what);
    ok(L.lb_chain_do_(4, 0, 0, 0), "no chain", what);
    r = pat_now(&L);
    run(&L, 9 * SEC);
    L.lb_chains_(&o);
    ok(pat_now(&L) == r && o.run < 0 && o.ask < 0, "the pattern playing goes on alone", what);
}
/* HOME › KICKS */
static void rhythms(int round)
{
    static lb_kkeys_t o, w, own;
    int i, k, op, a, b, want;
    give(&L, &S);
    state(0);
    give(&L, &S);
    S.lb_kkeys_(&w);
    ok(w.nmode >= 5 && !strcmp(w.modename[0], "OFF") && !strcmp(w.modename[1], "REPLACE") && !strcmp(w.name[15], "THE KICK, ONCE") && w.name[0][0], "KICKS' words", what);
    ok(L.lb_kkeys_do_(3, 0, 0), "the FM-1's own", what);
    give(&L, &S);
    S.lb_kkeys_(&w);
    ok(w.bank == 0 && !strcmp(w.name[0], "4/4") && w.m[0] == 0x1111 && !strcmp(w.name[3], "1/8T") && w.tri == 8, "its own rhythms", what);
    own = w;
    for (op = 0; op < 6; op++)
        ok(op == 3 || op == 4 || !L.lb_kkeys_do_(op, R(15), 1), "the FM-1's own can't be written", what);
    for (k = 1; k < 5; k++) {
        ok(L.lb_kkeys_do_(3, k, 0), "a bank", what);
        for (a = 0; !round && a < 15; a++)
            ok(L.lb_kkeys_do_(5, a, 0), "as the FM-1's own", what);
        give(&L, &S);
        if (!round) {
            S.lb_kkeys_(&o);
            ok(!memcmp(o.m, own.m, sizeof o.m) && o.tri == own.tri && !memcmp(o.name, own.name, sizeof o.name) && o.bank == k, "all fifteen as the FM-1's own", what);
        }
        S.lb_kkeys_(&w);
        for (i = 0; i < 12; i++) {
            op = R(5), op = op == 3 ? 5 : op == 4 ? 7 : op;
            a = op == 7 ? R(3) : R(17) - 1, b = op == 1 ? R(65536) : op == 2 ? R(2) : op == 7 ? 1 - 2 * R(2) : R(18) - 1;
            want = op == 7 || (a >= 0 && a < 15 && (op || (b >= 0 && b < 16 && !(w.tri >> a & 1))));
            ok(L.lb_kkeys_do_(op, a, b) == want, "a rhythm written, or refused", what);
            if (want && op == 0) w.m[a] ^= (uint16_t)(1u << b);
            if (want && op == 1) w.m[a] = (uint16_t)b, w.tri &= (uint16_t)~(1u << a);
            if (want && op == 2) w.tri = (uint16_t)((w.tri & ~(1u << a)) | (unsigned)b << a);
            give(&L, &S);
            S.lb_kkeys_(&o);
            if (want && op == 5) w.m[a] = own.m[a], w.tri = (uint16_t)((w.tri & ~(1u << a)) | (own.tri & 1u << a));
            ok(!memcmp(o.m, w.m, sizeof o.m) && o.tri == w.tri, "the rhythms as written, no other touched", what);
        }
    }
    for (i = 0; i < w.nmode; i++) {
        ok(L.lb_kkeys_do_(4, i, 0), "a mode", what);
        L.lb_kkeys_(&o);
        ok(o.mode == i, "the mode it is", what);
    }
    ok(!L.lb_kkeys_do_(4, w.nmode, 0) && !L.lb_kkeys_do_(3, 5, 0) && !L.lb_kkeys_do_(8, 0, 0) && !L.lb_kkeys_do_(7, 3, 1) && !L.lb_kkeys_do_(7, 0, 0), "what isn't one refused", what);
    ok(L.lb_kkeys_do_(6, 1, 0) && (L.lb_kkeys_(&o), o.lat == 1) && L.lb_kkeys_do_(6, 0, 0) && (L.lb_kkeys_(&o), o.lat == 0), "LATCH", what);
    ok(L.lb_kkeys_do_(4, 1, 0), "REPLACE", what);
    give(&L, &S);
    READS("lb_kkeys", S.lb_kkeys_(&o));
    state(1);
    ok(!(S.lb_state_diff_(pln[0], pln[1]) & ~(1u << LB_ST_KEYS | 1u << LB_ST_SETUP)), "nothing but KICKS", what);   /* (its mode is said SETUP's by lbstate.c) */
    give(&L, &S);
    S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw[0], pln[0]);
    ok(L.lb_state_put_(out, 1) == 1, "UNDO", what);
    give(&L, &S);
    state(2);
    ok(!(S.lb_state_diff_(pln[0], pln[2])), "UNDO: KICKS as it was", what);
}
static void kicks_keys(void)              /* HOME › KICKS under the fingers, playing: held, latched, in a chain; a rhythm written while it is held is heard */
{
    static lb_model_t m;
    static lb_kkeys_t o;
    int i, j, a = R(15), k = L.lb_key_index_(0, a), k2 = L.lb_key_index_(0, (a + 1) % 15);
    play(&L, 1);
    L.lb_kkeys_do_(3, 1 + R(4), 0), L.lb_kkeys_do_(4, 1, 0), L.lb_kkeys_do_(6, 0, 0), L.lb_kkeys_do_(1, a, 0x1111);
    for (i = 0; i < 3 && !(L.lb_model_(&m), m.ntabs > 1 && !strcmp(m.tabs[m.ntabs - 1], "KICKS")); i++)
        L.lb_button_(LB_HOME, 1), run(&L, 900), L.lb_button_(LB_HOME, 0), run(&L, 2 * SEC);
    for (i = 0; i < 12 && strcmp(m.tabs[m.tab_on], "KICKS"); i++)
        L.lb_turn_(LB_SELECT, 1), run(&L, SEC / 10), L.lb_model_(&m);
    ok(!strcmp(m.tabs[m.tab_on], "KICKS"), "HOME's KICKS in hand", what);
    L.lb_key_(k, 1, 100), run(&L, SEC);
    L.lb_kkeys_(&o);
    ok(o.held == a && o.latched < 0, "the key held", what);
    twice(&Q, &A);
    A.lb_kkeys_do_(1, a, 0xFFFF);
    j = same_sound(SEC * 2);
    ok(j != 0, "a rhythm written under the finger is heard", what);
    L.lb_key_(k, 0, 0), run(&L, SEC / 10);
    L.lb_kkeys_(&o);
    ok(o.held < 0, "and let go", what);
    L.lb_kkeys_do_(6, 1, 0);
    L.lb_key_(k, 1, 100), run(&L, SEC / 10), L.lb_key_(k, 0, 0), run(&L, SEC / 10);
    L.lb_kkeys_(&o);
    ok(o.held < 0 && o.latched == a && o.lat == 1, "the key latched", what);
    L.lb_kkeys_do_(6, 0, 0), L.lb_kkeys_do_(4, o.nmode - 1, 0), run(&L, SEC / 10);
    L.lb_key_(k2, 1, 100), run(&L, SEC / 10), L.lb_key_(k2, 0, 0), run(&L, SEC / 10), L.lb_key_(k, 1, 100), run(&L, SEC / 10), L.lb_key_(k, 0, 0), run(&L, SEC / 10);
    L.lb_kkeys_(&o);
    ok(o.latched < 0 && o.chn == 2 && o.chain[0] == (a + 1) % 15 && o.chain[1] == a && !strcmp(o.modename[o.mode], "CHAIN"), "two keys in the chain", what);
    L.lb_kkeys_do_(4, 1, 0), run(&L, SEC / 10);
}
/* the drums: each memory's block, one put in another's place */
static uint8_t db[3][11][128];
static void drums_all(int i)
{
    int v, k;
    for (v = 0; v < 3; v++)
        for (k = 0; k < 10; k++)
            ok(S.lb_drum_read_(v, k, (i ? ka : db[v][k])) && (!i || !memcmp(ka, db[v][k], S.lb_drum_size_())), "a drum read", what);
}
static void drums(int round)
{
    const uint32_t n = L.lb_drum_size_();
    char nm[24], n2[24];
    int v = round & 1 ? round >> 1 & 1 : R(3), i, k, to, from, live, r;
    ok(n && n <= 128, "a drum's size", what);
    if (round % 3 == 0) {                 /* (the LABs of 0.9.138: still in a save, still heard) */
        static lb_xpart_t lp[32];
        for (i = L.lb_x_parts_(v + 1, lp, 32) - 1; i >= 0; i--)
            if (!strcmp(lp[i].sect, "LAB"))
                L.lb_x_step_(lp[i].ad, R(4), 5 + R(20), 0);
        run(&L, SEC / 10);
    }
    if (round & 1) {             /* (a hit out of a break) */
        static lb_xpart_t dp[32];
        for (i = L.lb_x_parts_(v + 1, dp, 32) - 1; i >= 0 && strcmp(dp[i].part, "BREAK"); i--) {}
        ok(i >= 0, "the BREAK part of a SN, a HH", what);
        if (i >= 0)
            L.lb_x_step_(dp[i].ad, 0, 1 + R(12), 0), run(&L, 2 * SEC), L.lb_x_step_(dp[i].ad, 1, R(4), 0), run(&L, 2 * SEC);
    }
    give(&L, &S);
    state(0);
    give(&L, &S);
    drums_all(0);
    S.lb_drum_read_(v, -1, db[v][10]);
    for (from = 0; from < 9 && !memcmp(db[v][from], db[v][10], n); from++) {}
    S.lb_drum_put_(v, -1, db[v][from]);   /* (which one is in hand: the one that moves) */
    for (live = 0, k = 0; k < 10; k++)
        S.lb_drum_read_(v, k, ka), live = memcmp(ka, db[v][k], n) ? k : live;
    give(&L, &S);
    READS("lb_drum_read", drums_all(1));
    READS("lb_drum_name", ok(S.lb_drum_name_(db[v][live], nm, sizeof nm) > 0 && nm[0], "a drum's name", what));
    from = R(10), to = R(2) ? live : R(10);
    ok(L.lb_drum_put_(v, R(2) && to == live ? -1 : to, db[v][from]), "a drum put", what);
    give(&L, &S);
    for (i = 0; i < 3; i++)
        for (k = 0; k < 10; k++)
            ok(S.lb_drum_read_(i, k, ka) && !memcmp(ka, db[i][i == v && k == to ? from : k], n), i == v && k == to ? "it is the one put" : "the other drums not touched", what);
    ok(S.lb_piece_crc_(db[v][from]) && S.lb_drum_name_(db[v][from], nm, sizeof nm) && S.lb_drum_read_(v, to, ka) && S.lb_drum_name_(ka, n2, sizeof n2) && !strcmp(nm, n2) &&
       S.lb_piece_crc_(ka) == S.lb_piece_crc_(db[v][from]), "its name with it", what);
    give(&L, &S);
    state(1);
    ok(!(S.lb_state_diff_(pln[0], pln[1]) & ~(1u << LB_ST_DRUMS)), "nothing but the drums", what);
    give(&L, &S);
    S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw[0], pln[0]);
    ok(L.lb_state_put_(out, 1) == 1, "UNDO", what);
    give(&L, &S);
    drums_all(1);
    dr_hits += db[v][live][16] != 0;     /* (its break's name in the block) */
    twice(&Q, &A);
    ok(A.lb_drum_put_(v, -1, db[v][live]) && A.lb_drum_put_(v, (live + 1 + R(9)) % 10, db[v][from]), "the same again, another elsewhere", what);
    r = same_sound(SEC / 2);
    ok(!r, "a drum put again, one put elsewhere: no hole", what);
    ok(!L.lb_drum_put_((v + 1) % 3, 0, db[v][0]) && !L.lb_drum_put_(v, 10, db[v][0]) && !L.lb_drum_put_(v, -2, db[v][0]) && !L.lb_drum_put_(3, 0, db[v][0]) &&
       !S.lb_drum_read_(v, 10, ka) && !S.lb_drum_read_(-1, 0, ka), "no such place", what);
    for (i = 0; i < 20; i++) {
        memcpy(ka, db[v][R(10)], n);
        ka[R((int)n)] ^= (uint8_t)(1u << R(8));
        ok(!L.lb_drum_put_(v, 0, ka) && !S.lb_drum_name_(ka, nm, sizeof nm) && !S.lb_drum_render_(v, ka, wa[0], 100) && !S.lb_piece_crc_(ka), "a damaged one refused", what);
    }
    give(&L, &S);
    drums_all(1);
    if (round % 3)
        return;
    for (v = 0; v < 3; v++) {
        float m = 0.0f;
        memcpy(ka, db[v][R(10)], n);
        (void)S.lb_drum_render_(v, ka, wa[0], 1);
        S.lb_twin_take_(LB_TWIN_STATE, tw2);
        ok(S.lb_drum_render_(v, ka, wa[0], SEC / 2) == SEC / 2, "a drum heard alone", what);
        S.lb_twin_take_(LB_TWIN_STATE, tw3);
        ok(!memcmp(tw2, tw3, S.lb_twin_size_(LB_TWIN_STATE)), "lb_drum_render only reads", what);
        S.lb_drum_render_(v, ka, wa[1], SEC / 2);
        ok(!memcmp(wa[0], wa[1], SEC * 4u), "twice the same", what);
        for (i = 0; i < SEC; i++)
            m = fabsf(wa[0][i]) > m ? fabsf(wa[0][i]) : m;
        dr_loud += m > 0.01f;
    }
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
    static lb_xpart_t dp[32], *hit;
    char a[20], b[20];
    int i, r, k, t;
    for (hit = dp + L.lb_x_parts_(1, dp, 32) - 1; hit > dp && strcmp(hit->part, "BREAK"); hit--) {}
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
    for (t = 0; t < 8; t++) {             /* playing one break; one coming in, its second bar being written (1 .. 7 ms into the loop it begins with) */
        const uint32_t on = t ? n + 168u : n;
        memcpy(old, t ? nb : was, on);
        L.lb_bank_(old, on), Q.lb_bank_(t ? nb : was, on);
        if (t) {
            L.lb_break_go_(4 + t);
            run(&L, SEC / 4);
            for (i = 0, k = 0; i < 9000 && (L.lb_seq_(&q), !k || q.bstep); i++)   /* (the loop's next first step) */
                k |= q.bstep == 31, run(&L, SEC / 1000);
            run(&L, SEC / 1000 * (t - 1));
        }
        twice(&Q, &A);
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
        L.lb_x_step_(hit->ad, 0, 200, 0), run(&L, SEC);
        ok(L.lb_drum_read_(0, -1, ka) && L.lb_drum_name_(ka, a, sizeof a) && !strcmp(a, "MINE SN 1"), "a SN out of the new one, by its name", what);
        ok(Q.lb_drum_put_(0, 4, ka) && Q.lb_drum_read_(0, 4, kc) && Q.lb_drum_name_(kc, b, sizeof b) && b[0] && strncmp(b, "MINE", 4), "where it isn't: another of its tempo", what);
        ok(Q.lb_pat_put_(2, kb[0]) && Q.lb_pat_info_(kb[0], &in) && !in.brk && !strcmp(in.brkname, "MINE 1"), "where it isn't: its name still said", what);
    }
}

int main(int argc, char **argv)
{
    static uint8_t *bank, *raw0, *pln0;   /* (.. and the state it starts with) */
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
    if (argc > 4 && (f = fopen(argv[4], "rb")) != 0) {
        bak = malloc(IMG), bakn = (uint32_t)fread(bak, 1, IMG, f);
        fclose(f);
    }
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
    give(&L, &S);
    raw0 = malloc(L.lb_state_size_()), pln0 = malloc(L.lb_state_size_());
    S.lb_state_get_(raw0, pln0);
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
        chains(i);
        rhythms(i);
        drums(i);
    }
    ok(dr_loud > 4, "the drums heard alone", "the rounds");
    ok(dr_hits >= 4, "a hit out of a break in a block", "the rounds");
    snprintf(what, sizeof what, "the keys");
    give(&L, &S);
    S.lb_state_get_(raw[1], pln[1]);
    S.lb_state_step_(out, raw[1], pln[1], raw[1], pln[1], raw0, pln0);
    ok(L.lb_state_put_(out, 1) == 1, "as at the start: nothing out, every level up", what);
    for (i = 0; i < xn; i++)              /* (STACK's SOLO isn't in a save, as on the FM-1: ATTACK alone of a kick with none is silence) */
        for (k = 0; k < 4; k++)
            if (!strcmp(xp[i].kname[k], "SOLO"))
                L.lb_x_step_(xp[i].ad, k, -4, 0);
    run(&L, SEC);
    for (i = 0; i < 3; i++)
        kicks_keys();
    parts();
    snprintf(what, sizeof what, "the bank");
    banks(bank, (uint32_t)n);
    printf("piecetest: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
