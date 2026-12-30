#define PLAT_HOST 1
#define FELUCCA_ID "FM-1_2623022000"     /* (1.0.0: firmware/scripts/loaf_version.sh) */
#include "app.h"
#undef APP_BACKUP_BUF                    /* (app.c's 3,840 bytes: its own here) */
#include <setjmp.h>
#include <string.h>
#include "Fm1Pretend.h"

static fp_world_t fw;
static uint8_t nor[0x100000], kept[0x100000];
static int lose, taking;
static jmp_buf again;

static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= ((const uint8_t *)src)[i];
    return 0;
}
#include "../../firmware/base/device/storage.c"

static uint8_t wire[4096];
static uint32_t wire_n;
static int ota_wire_send(const uint8_t *p, uint32_t n) { return fw.send(p, n); }
static int ota_frame_get(const uint8_t **p, uint32_t *n)   /* (what is between F0 and F7) */
{
    const int k = fw.get(wire, sizeof wire);
    if (k <= 0)
        return 0;
    wire_n = (uint32_t)k;
    *p = wire, *n = wire_n;
    return 1;
}
static void ota_frame_done(void) {}
static uint32_t ota_now_ms(void) { return fw.ms(); }
static void ota_idle(void)
{
    if (fw.stop())
        longjmp(again, 2);
    fw.idle();
}
static int ota_erase(uint32_t off) { return st_erase(off); }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { return st_prog(off, p, n); }
static int ota_fread(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
static void ota_show(uint32_t step, int32_t code) { (void)step, (void)code; }
static void ota_commit(const uint8_t *parm) { (void)parm; }
#include "../../firmware/base/bsp/chip/ota.c"
#include "../../firmware/base/device/backup.c"

/* unity.c's hooks */
static int rs_fetch(uint32_t addr, uint8_t *dst, uint32_t n) { return ota_read(addr, dst, n); }
static int rs_note(uint32_t addr)
{
    uint8_t b[8];
    ota_deadline = 0;
    return ota_read(addr, b, 8);
}
static int rs_playing(void) { return fw.playing(); }
static void rs_begin(void)
{
    ota_try_ms = 5000u;
    ota_deadline = ota_now_ms() + 120000u;
    memcpy(kept, nor, sizeof kept);
}
static void rs_show(uint32_t pct) { (void)pct; }
static int rs_ask(void)
{
    const uint32_t t0 = ota_now_ms();
    int was = fw.hand();
    while (ota_now_ms() - t0 < 60000u) {
        const int b = fw.hand();
        if (b != was && b == 1)
            return 1;
        if (b != was && b == 2)
            return RS_ASK_HOME;
        was = b;
        if (rs_playing())
            return RS_ASK_PLAYING;
        ota_idle();
    }
    return RS_ASK_TIMEOUT;
}
static void rs_reload(void)              /* (app_backup_restored: plat_restart, which never comes back) */
{
    if (lose)
        memcpy(nor, kept, sizeof nor);
    longjmp(again, 1);
}
static int rs_rec_erase(void) { return ota_erase(RS_REC); }
static int rs_rec_prog(uint32_t off, const void *src, uint32_t n) { return ota_prog(RS_REC + off, src, n); }
static int rs_rec_read(uint32_t off, void *dst, uint32_t n) { return ota_fread(RS_REC + off, dst, n); }
static int bu_room(void) { return fw.usb() ? 1 : -1; }
static int bu_send(const uint8_t *p, uint32_t n) { return ota_wire_send(p, n); }
static void bu_flush(void) {}
static void bu_hold(int on) { (void)on; }

static void usb_cmd(uint32_t d)          /* main_fm1.c's */
{
    if (d < 7u || ota_dec[2] == 0x11u)
        return;
    if (d == 11u && ota_dec[2] == BU_REQ && bu_rd32(ota_dec + 6) == BU_MAGIC) {
        bu_start(rs_playing());
        return;
    }
    if (d == 15u && ota_dec[2] == RS_REQ) {
        const uint32_t len = ota_rd32(ota_dec + 6), crc = ota_rd32(ota_dec + 10);
        int begun = 0;
        if (bu.on)
            bu_stop();
        ota_try_ms = 300u;
        ota_deadline = ota_now_ms() + 3000u;
        taking = 1;
        restore_rx(len, crc, &begun);
        taking = 0;
        ota_try_ms = 5000u;
        ota_deadline = 0;
    }
}

void fp_new(void)
{
    memset(nor, 0xFF, sizeof nor);
    lose = 0;
}
void fp_lose(int on) { lose = on; }
int fp_taking(void) { return taking; }
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
uint32_t fp_image(uint8_t *out, uint32_t cap)
{
    static const uint16_t objs[] = APP_BACKUP_OBJS;
    const uint32_t cnt = sizeof objs / sizeof objs[0];
    uint32_t i, at = 16;
    if (cap < 16u + cnt * (8u + ST_PAYLOAD_MAX) + 4u)
        return 0;
    memset(out, 0, 16);
    w32(out, BU_MAGIC), out[4] = APP_BACKUP_VERSION, out[6] = (uint8_t)cnt;
    w32(out + 12, bu_crc(0, out, 12));
    for (i = 0; i < cnt; i++) {
        const int n = st_load(objs[i], out + at + 8, ST_PAYLOAD_MAX);
        const uint32_t k = n > 0 ? (uint32_t)n : 0u;
        out[at] = (uint8_t)objs[i], out[at + 1] = (uint8_t)(objs[i] >> 8);
        out[at + 2] = (uint8_t)k, out[at + 3] = (uint8_t)(k >> 8);
        w32(out + at + 4, bu_crc(0, out + at + 8, k));
        at += 8u + k;
    }
    w32(out + at, bu_crc(0, out, at));
    return at + 4u;
}
int fp_save(const uint8_t *img, uint32_t n)
{
    uint32_t i, at = 16, cnt;
    if (n < 20u || bu_rd32(img) != BU_MAGIC)
        return 1;
    cnt = bu_rd16(img + 6);
    for (i = 0; i < cnt; i++) {
        const uint32_t obj = bu_rd16(img + at), len = bu_rd16(img + at + 2);
        if (len == BU_LEFT) {
            at += 8u;
            continue;
        }
        if (len && st_save(obj, img + at + 8, len))
            return 2;
        at += 8u + len;
    }
    return 0;
}
/* what LOAF BREAKER does of itself at a start with a save put in (tried on the firmware): the breaks' PITCH at 0, two tables made longer */
static void start(void)
{
    static uint8_t b[ST_PAYLOAD_MAX];
    int n = st_load(OBJ_SETTINGS, b, sizeof b);
    if (n > 6 && b[6]) {
        b[6] = 0;
        st_save(OBJ_SETTINGS, b, (uint32_t)n);
    }
    memset(b, 0, sizeof b);
    n = st_load(OBJ_KX2, b, sizeof b);   /* (30 Dec 2026: it said OBJ_DX, which no firmware makes longer than its own) */
    if (n > 0 && n < 2312)
        st_save(OBJ_KX2, b, 2312u);
}
int fp_run(const fp_world_t *w)
{
    int r;
    fw = *w;
    if ((r = setjmp(again)) != 0)
        return r == 1;
    bu.on = 0;
    taking = 0;
    ota_try_ms = 5000u;
    ota_deadline = 0;
    rs_boot();
    start();
    for (;;) {
        const uint32_t d = ota_service();
        if (d)
            usb_cmd(d);
        bu_step();
        ota_idle();
    }
}
