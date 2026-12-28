/* LOAF BREAKER VST: the first of the core's object files on the link line (core/build_core.sh): where its variables begin
 * (lbtwin.c: what one core hands another lies between this file's and lb_hi.c's, never the C library's own). On Windows the
 * linker sorts a variable's own section by its name: these are named to come first; on a Mac the linker gives the bounds itself */
#ifdef _WIN32
char lb_lo_data[32] __attribute__((aligned(32), used, section(".data$0lb_lo"))) = {1};
char lb_lo_bss[32] __attribute__((aligned(32), used, section(".data$zzzzzzzz_lb1"))) = {1};
#else
char lb_lo_data[32] __attribute__((aligned(32), used)) = {1};
char lb_lo_bss[32] __attribute__((aligned(32), used));
#endif
