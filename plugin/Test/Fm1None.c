/* No FM-1 for the tests (Microsoft's compiler doesn't take the machine's own code, Fm1Pretend.c): the names alone; a test asks LB_FM1_PRETEND before it plugs one in. */
#include "Fm1Pretend.h"
void fp_new(void) {}
int fp_save(const uint8_t *img, uint32_t n) { (void) img; (void) n; return -1; }
uint32_t fp_image(uint8_t *out, uint32_t cap) { (void) out; (void) cap; return 0; }
int fp_taking(void) { return 0; }
int fp_run(const fp_world_t *w) { (void) w; return 0; }
void fp_lose(int on) { (void) on; }
