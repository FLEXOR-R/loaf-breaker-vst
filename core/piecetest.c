/* LOAF BREAKER VST (28 Dec 2026): the one window's sounds, patterns, chains, rhythms and breaks (lbpiece.c): piecetest LIBRARY BANK [seed].
 * Everything asked here (lbcore.h, ABI 37) against what the core itself says or plays; whatever only reads leaves it as it was. */
#define ALL(X) X(lb_bank) X(lb_init) X(lb_ms) X(lb_audio_ex) X(lb_abi)
#include "testcore.h"

int main(int argc, char **argv)
{
    static core_t c;
    static uint8_t *bank;
    long n = 0;
    FILE *f = argc > 2 ? fopen(argv[2], "rb") : 0;
    if (!f || !load(&c, argv[1]))
        return puts("piecetest LIBRARY BANK [seed]"), 2;
    fseek(f, 0, SEEK_END), n = ftell(f), rewind(f);
    bank = malloc((size_t)n);
    n = (long)fread(bank, 1, (size_t)n, f);
    fclose(f);
    rs = argc > 3 ? (uint32_t)atoi(argv[3]) | 1u : 1u;
    c.lb_bank_(bank, (uint32_t)n);
    c.lb_init_(100);
    c.ms = 100;
    c.fr = 4410;
    run(&c, 4410);
    ok(c.lb_abi_() == LB_ABI, "the version", "the start");
    printf("piecetest: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
