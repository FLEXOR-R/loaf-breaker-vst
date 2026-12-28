/* LOAF BREAKER VST: the last of the core's object files on the link line: where its variables end (lb_lo.c, lbtwin.c) */
#ifdef _WIN32
char lb_hi_data[32] __attribute__((aligned(32), used, section(".data$zzzzzzzz_lb0"))) = {1};
char lb_hi_bss[32] __attribute__((aligned(32), used, section(".data$zzzzzzzz_lb2"))) = {1};
#else
char lb_hi_data[32] __attribute__((aligned(32), used)) = {1};
char lb_hi_bss[32] __attribute__((aligned(32), used));
#endif
