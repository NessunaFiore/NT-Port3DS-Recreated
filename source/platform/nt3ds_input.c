#include "nt3ds_input.h"
#include "nt3ds_cpp.h"
#include <string.h>

static Result g_ir_result = -1;
static bool   g_is_new3ds = false;
static bool   g_ir_ok = false;
static bool   g_cpp_ok = false; /* Old 3DS: the Circle Pad Pro driver is running */
static u32    g_prev_ir_held = 0;

void nt3ds_input_init(void)
{
    g_is_new3ds = false;
    APT_CheckNew3DS(&g_is_new3ds);
    g_prev_ir_held = 0;

    if (g_is_new3ds) {
        g_ir_result = irrstInit();
        g_ir_ok = R_SUCCEEDED(g_ir_result);
        g_cpp_ok = false;
    } else {
        g_cpp_ok = nt3ds_cpp_start();
        g_ir_result = g_cpp_ok ? 0 : -1;
        g_ir_ok = false;
    }
}

void nt3ds_input_exit(void)
{
    if (g_ir_ok) irrstExit();
    if (g_cpp_ok) nt3ds_cpp_stop();
    g_ir_ok = false;
    g_cpp_ok = false;
}

bool nt3ds_input_ir_ok(void) { return g_ir_ok || g_cpp_ok; }
Result nt3ds_input_ir_result(void) { return g_ir_result; }
bool nt3ds_input_is_new3ds(void) { return g_is_new3ds; }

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
    } else if (g_cpp_ok) {
        u32 keys;
        nt3ds_cpp_read(cstick, &keys);
        d |= keys & ~g_prev_ir_held & ~h; /* R also exists on the console: no second press */
        h |= keys;
        g_prev_ir_held = keys;
    }

    if (g_is_new3ds && cstick->dx == 0 && cstick->dy == 0)
        hidCstickRead(cstick);

    hidTouchRead(touch);

    *down = d;
    *held = h;
}
