#include "nt3ds_input.h"
#include <string.h>

/* 4 KiB page-aligned static buffer for Old 3DS ir:USER (Circle Pad Pro over IR). */
static u32    g_iru_sharedmem[0x1000 / sizeof(u32)] __attribute__((aligned(0x1000)));
static Result g_ir_result = -1;
static bool   g_is_new3ds = false;
static bool   g_ir_ok = false;
static bool   g_iru_ok = false;
static u32    g_prev_ir_held = 0;

/* Cached CPP state (persists across frames between IR packets). */
static s16    g_cpp_cx = 0x800, g_cpp_cy = 0x800;
static bool   g_cpp_calibrated = false;
static s16    g_cpp_dx = 0, g_cpp_dy = 0;
static u32    g_cpp_held = 0;

void nt3ds_input_init(void)
{
    g_is_new3ds = false;
    APT_CheckNew3DS(&g_is_new3ds);
    g_prev_ir_held = 0;
    g_cpp_dx = 0;
    g_cpp_dy = 0;
    g_cpp_held = 0;
    g_cpp_calibrated = false;

    if (g_is_new3ds) {
        g_ir_result = irrstInit();
        g_ir_ok = R_SUCCEEDED(g_ir_result);
        g_iru_ok = false;
    } else {
        /* Old 3DS: Circle Pad Pro communicates over infrared via ir:USER (3dbrew spec). */
        g_ir_result = iruInit(g_iru_sharedmem, sizeof(g_iru_sharedmem));
        g_iru_ok = R_SUCCEEDED(g_ir_result);
        if (g_iru_ok) {
            (void)IRU_SetBitRate(4); /* 115200 baud */
        }
        g_ir_ok = false;
    }
}

void nt3ds_input_exit(void)
{
    if (g_ir_ok) irrstExit();
    if (g_iru_ok) iruExit();
    g_ir_ok = false;
    g_iru_ok = false;
}

bool nt3ds_input_ir_ok(void) { return g_ir_ok || g_iru_ok; }
Result nt3ds_input_ir_result(void) { return g_ir_result; }

static void poll_old3ds_cpp_ir(void)
{
    /* 3dbrew Circle Pad Pro IR polling packet:
       Send 3-byte poll request {0x01, 0x00, 0x00}, non-blocking read of 6+ byte response:
       byte 0: 0x10 (status packet ID)
       byte 1..3: 12-bit RX (bits 0..11) and 12-bit RY (bits 12..23)
       byte 4: active-low shoulder flags (bit 1 = ZR, bit 2 = ZL, bit 3 = R) */
    u8 req[3] = { 0x01u, 0x00u, 0x00u };
    u8 resp[16];
    u32 rx_count = 0;
    Result rc;

    memset(resp, 0, sizeof(resp));
    (void)iruSendData(req, sizeof(req), false);
    rc = iruRecvData(resp, sizeof(resp), 0, &rx_count, false);
    if (R_SUCCEEDED(rc) && rx_count >= 6u && resp[0] == 0x10u) {
        const s16 raw_x = (s16)((u16)resp[1] | (((u16)resp[2] & 0x0Fu) << 8));
        const s16 raw_y = (s16)(((u16)resp[2] >> 4) | ((u16)resp[3] << 4));
        const u8 btn = resp[4];
        s32 dx, dy;
        if (!g_cpp_calibrated) {
            g_cpp_cx = raw_x;
            g_cpp_cy = raw_y;
            g_cpp_calibrated = true;
        }
        /* Map 12-bit delta (~+-1600) to libctru circlePosition range (-156..+156). */
        dx = ((s32)(raw_x - g_cpp_cx) * 156) / 1400;
        dy = ((s32)(raw_y - g_cpp_cy) * 156) / 1400;
        if (dx > 156) dx = 156;
        if (dx < -156) dx = -156;
        if (dy > 156) dy = 156;
        if (dy < -156) dy = -156;
        g_cpp_dx = (s16)dx;
        g_cpp_dy = (s16)dy;
        g_cpp_held = 0;
        if ((btn & 0x02u) == 0u) g_cpp_held |= KEY_ZR;
        if ((btn & 0x04u) == 0u) g_cpp_held |= KEY_ZL;
        if ((btn & 0x08u) == 0u) g_cpp_held |= KEY_R;
    }
}

void nt3ds_input_poll(u32 *down, u32 *held,
                      circlePosition *circle, circlePosition *cstick,
                      touchPosition *touch)
{
    u32 d, h;

    hidScanInput();
    d = hidKeysDown();
    h = hidKeysHeld();

    memset(circle, 0, sizeof(*circle));
    memset(cstick, 0, sizeof(*cstick));
    memset(touch, 0, sizeof(*touch));

    hidCircleRead(circle);

    if (g_ir_ok) {
        const u32 ZKEYS = KEY_ZL | KEY_ZR;
        circlePosition ir_c;
        u32 ir_held;

        memset(&ir_c, 0, sizeof(ir_c));
        irrstScanInput();
        ir_held = irrstKeysHeld() & ZKEYS;
        irrstCstickRead(&ir_c);
        *cstick = ir_c;

        h |= ir_held;
        d |= ir_held & ~g_prev_ir_held;
        g_prev_ir_held = ir_held;
    } else if (g_iru_ok) {
        poll_old3ds_cpp_ir();
        cstick->dx = g_cpp_dx;
        cstick->dy = g_cpp_dy;
        h |= g_cpp_held;
        d |= g_cpp_held & ~g_prev_ir_held;
        g_prev_ir_held = g_cpp_held;
    }

    if (g_is_new3ds && cstick->dx == 0 && cstick->dy == 0)
        hidCstickRead(cstick);

    hidTouchRead(touch);

    *down = d;
    *held = h;
}
