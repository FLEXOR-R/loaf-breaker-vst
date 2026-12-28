/* LOAF BREAKER VST (28 Dec 2026), LIVE: two copies of the core, one the plugin's, the other an FM-1 with the same kick at the end of a cable: every knob a
 * hand turns in the first (lb_x_turn, step, put, pick) goes to the second as the FM-1's own Studio messages (lb_x_runs, ED_KNOB), and after each its answer
 * must be what the first says; at the end their kicks the same to the byte: livetest LIBRARY BANK [seed] [turns]. Linux, Windows (MinGW), Mac. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_button) X(lb_x_turn) X(lb_x_step) X(lb_x_put) X(lb_x_pick) X(lb_x_list) X(lb_x_parts) X(lb_x_read) \
    X(lb_x_runs) X(lb_fm1_says) X(lb_kick_size) X(lb_kick_read) X(lb_fm1_export) X(lb_fm1_import) X(lb_flash_get) X(lb_flash_set) X(lb_roles) X(lb_edition)
#include "testcore.h"
static core_t A, B, T;
static uint32_t say(const uint8_t *d, uint32_t n, uint8_t cmd, uint8_t *a)   /* a question to the FM-1, its answer; 0 none, or refused */
{
    static uint8_t m[64], o[65536];
    uint32_t k = 4, i, j, r = 0, len;
    m[0] = 0x7D, m[1] = 0x43, m[2] = 0x48, m[3] = cmd;
    for (i = 0; i < n; i += 7) {
        const uint32_t hi = k++;
        m[hi] = 0;
        for (j = 0; j < 7 && i + j < n; j++)
            m[hi] |= (uint8_t)((d[i + j] >> 7) << j), m[k++] = d[i + j] & 0x7F;
    }
    len = B.lb_fm1_says_(m, k, o, sizeof o);
    if (len < 7 || o[5])
        return 0;
    for (i = 6; i < len - 1u; i += 8)
        for (j = 1; j < 8 && i + j < len - 1u; j++)
            a[r++] = (uint8_t)(o[i + j] | (o[i] >> (j - 1) & 1) << 7);
    return r;
}
static int band_at[256];                 /* (a page's band in hand there; -1 not known) */
static uint32_t sent;
static int healed, most;
static void turn(int part, int knob, int n, int page, uint8_t *a)
{
    do {
        const int d = knob > 3 || part == 91 || (knob == 3 && (part == 89 || part == 90 || part == 92)) ? (n > 0 ? 1 : -1) : n > 100 ? 100 : n < -100 ? -100 : n;
        const uint8_t q[5] = {0, (uint8_t)part, (uint8_t)knob, (uint8_t)(int8_t)d, (uint8_t)page};
        if (!say(q, 5, 8, a))
            ok(0, "a turn taken", "the FM-1");
        sent++, n -= d;
    } while (n);
}
static int follow(const char *what)      /* what the first was turned by, done there; 0 nothing */
{
    static lb_xrun_t r[256];
    static uint8_t a[512];
    lb_xknob_t k[4];
    int lost = 0, i, j, n = A.lb_x_runs_(r, 256, &lost);
    ok(!lost, "none forgotten", what);
    for (i = 0; i < n; i++) {
        const int eq = (r[i].ad.a == 89 || r[i].ad.a == 90 || r[i].ad.a == 92) && r[i].ad.c;
        if (eq && band_at[r[i].ad.a] != r[i].ad.c) {
            if (!band_at[r[i].ad.a])
                turn(r[i].ad.a, 3, -8, 0, a), band_at[r[i].ad.a] = 1;
            if (band_at[r[i].ad.a] != r[i].ad.c)
                turn(r[i].ad.a, 3, r[i].ad.c - band_at[r[i].ad.a], 0, a), band_at[r[i].ad.a] = r[i].ad.c;
        }
        turn(r[i].ad.a, r[i].knob, r[i].n, r[i].ad.c, a);
        if (r[i].ad.a == 91)             /* (its knob is a band: MID EQ's in hand from then on) */
            band_at[90] = r[i].knob + 1;
    }
    if (n) {
        const lb_xaddr_t ad = r[n - 1].ad;
        A.lb_x_read_(&ad, 1, k);
        for (j = 0; j < 4; j++) {
            char t[200], v[17], nm[13];
            int tries = 0, i0, i1;
            static lb_xlist_t l;
            for (l.o.n = 0;; tries++) {
                memset(v, 0, 17), memset(nm, 0, 13);
                memcpy(nm, a + 2 + 29 * j, 12), memcpy(v, a + 14 + 29 * j, 16);
                if ((!strncmp(nm, k[j].name, 12) && !strncmp(v, k[j].val, 16)) || tries >= 20)
                    break;
                healed++;
                if (!l.o.n) A.lb_x_list_(ad, j, &l);
                for (i0 = 0; i0 < l.o.n && strncmp(l.o.v[i0], v, 16); i0++) {}
                for (i1 = 0; i1 < l.o.n && strncmp(l.o.v[i1], k[j].val, 16); i1++) {}
                run(&B, 441 * 33);
                turn(ad.a, j, i0 == l.o.n || i1 == l.o.n || i0 == i1 ? 1 : i1 - i0, ad.c, a);
            }
            if (tries > most) most = tries;
            snprintf(t, sizeof t, "part %d.%d %s, knob %d of %d by %d: %s \"%s\" here, %s \"%s\" there; %d", ad.a, ad.c, what, r[n - 1].knob, j, r[n - 1].n, k[j].name, k[j].val, nm, v, tries);
            ok(!strncmp(nm, k[j].name, 12) && !strncmp(v, k[j].val, 16), "the same words", t);
        }
    }
    return n;
}
int main(int argc, char **argv)
{
    static lb_xpart_t x[128];
    static uint8_t img[100000], ka[4096], kb[4096];
    static lb_xlist_t l;
    static char rep[2048];
    const int turns = argc > 4 ? atoi(argv[4]) : 1000;
    int i, n, np, live = 0;
    uint32_t z, seed = argc > 3 ? (uint32_t)atoi(argv[3]) : 1u;
    long bn = 0;
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : 0;
    uint8_t *bank = f ? malloc(64u << 20) : 0, *fl = malloc(1u << 21);
    if (argc < 3 || !f || !load(&A, argv[1]) || !load(&B, argv[1]) || !load(&T, argv[1]))
        return 2;
    bn = (long)fread(bank, 1, 64u << 20, f);
    srand(seed);
    A.lb_bank_(bank, (uint32_t)bn), A.lb_roles_(1), A.lb_init_(2500);
    z = A.lb_fm1_export_(img, sizeof img, rep, sizeof rep);
    T.lb_roles_(1), T.lb_init_(100);
    ok(z && T.lb_fm1_import_(img, z, rep, sizeof rep) == 0, "the FM-1 has its save", "the export");
    n = (int)T.lb_flash_get_(fl, 1u << 21);
    B.lb_flash_set_(fl, (uint32_t)n), B.lb_roles_(1), B.lb_init_(2500);
    np = A.lb_x_parts_(0, x, 128);
    A.lb_x_runs_(0, 0, &i);
    for (i = 0; i < turns; i++) {
        lb_xaddr_t a = x[rand() % np].ad;
        int k = rand() % 4, d = rand() % 41 - 20, how = rand() % 5;
        const int fx = a.a == 13 || a.a == 14;
        if (a.a == 65)                   /* (MAKE: it draws) */
            continue;
        if (fx)
            a.c = (uint8_t)(rand() % 3), k = rand() % 6;
        else if (a.a >= 89 && a.a <= 92 && rand() % 3)   /* (a band by its own address: PRE EQ's three, MID EQ's, MID TYPE's, KICK EQ's four) */
            a.c = (uint8_t)(1 + rand() % (a.a == 89 ? 3 : 4));
        if (how == 0 && k < 4)
            A.lb_x_step_(a, k, d / 4, 0);
        else if (how == 1 && k < 4)
            A.lb_x_put_(a, k, (float)(rand() % 101) / 100.0f, 400, 0);
        else if (how == 2 && k < 4 && A.lb_x_list_(a, k, &l) && l.o.n > 0)
            A.lb_x_pick_(a, k, l.o.v[rand() % l.o.n], 0);
        else
            A.lb_x_turn_(a, k, k == 5 ? (d > 0 ? 1 : -1) : d, 0);
        live += follow(how == 0 ? "step" : how == 1 ? "put" : how == 2 ? "pick" : "turn") > 0;
        if (rand() % 3 == 0)
            run(&A, 441), run(&B, 441);
    }
    n = A.lb_kick_read_(0, 0, 0, ka), i = B.lb_kick_read_(0, 0, 0, kb);
    for (z = 0, i = 0; i < (int)A.lb_kick_size_(); i++)
        if (ka[i] != kb[i] && z++ < 12)
            printf("  byte %d: %d %d\n", i, ka[i], kb[i]);
    ok(!z, "the kick in hand, to the byte", "all of it");
    printf("livetest: %d gestures, %d with turns, %u messages, %d parts; %d checks, %d bad; %d steps more, %d at most\n", turns, live, sent, np, checks, bad, healed, most);
    return bad != 0;
}
