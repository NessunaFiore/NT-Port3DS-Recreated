#include "nt3ds_input.h"
#include <string.h>

static Result g_ir_result = -1;
static bool   g_ir_ok = false;
static u32    g_prev_ir_held = 0;

void nt3ds_input_init(void)
{
    g_ir_result = irrstInit();
    g_ir_ok = R_SUCCEEDED(g_ir_result);
    g_prev_ir_held = 0;
}

void nt3ds_input_exit(void)
{
    if (g_ir_ok) irrstExit();
    g_ir_ok = false;
}

bool nt3ds_input_ir_ok(void) { return g_ir_ok; }
Result nt3ds_input_ir_result(void) { return g_ir_result; }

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
        d |= ir_held & ~g_prev_ir_held;   /* flanco calculado aquí */
        g_prev_ir_held = ir_held;
    }

    /* Respaldo: New 3DS o versiones de libctru donde HID ya trae el C-Stick. */
    if (cstick->dx == 0 && cstick->dy == 0)
        hidCstickRead(cstick);

    hidTouchRead(touch);

    *down = d;
    *held = h;
}