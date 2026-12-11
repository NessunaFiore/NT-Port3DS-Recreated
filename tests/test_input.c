#include "nt_input.h"
#include <assert.h>
#include <math.h>
#include <string.h>

int main(void)
{
    NtRawInput raw; NtInputIntent out;
    memset(&raw, 0, sizeof(raw));
    raw.circle_x = 0.8f; raw.right = true; raw.up = true;
    out = nt_input_resolve(&raw, 17.0f);
    assert(fabsf(sqrtf(out.move_x*out.move_x + out.move_y*out.move_y) - 1.0f) < 0.0001f);
    assert(out.aim_valid && fabsf(out.aim_degrees - atan2f(1.0f, 1.8f) * 57.2957795f) < 0.001f);
    assert(!out.next_area && !out.next_subarea && !out.fire_pressed && !out.pickup_pressed);
    memset(&raw, 0, sizeof(raw));
    out = nt_input_resolve(&raw, 123.0f);
    assert(!out.aim_valid && out.aim_degrees == 123.0f);
    raw.circle_x = 0.04f; raw.circle_y = -0.03f;
    out = nt_input_resolve(&raw, 123.0f);
    assert(out.move_x == 0.0f && out.move_y == 0.0f);
    assert(!out.aim_valid && out.aim_degrees == 123.0f);
    raw.right = true;
    out = nt_input_resolve(&raw, 123.0f);
    assert(out.move_x > 0.9f);
    raw.touch_active = true; raw.touch_x = 160; raw.touch_y = 0;
    out = nt_input_resolve(&raw, 123.0f);
    assert(out.aim_valid && fabsf(out.aim_degrees - 90.0f) < 0.001f);
    /* Circle Pad Pro / New 3DS C-Stick aiming + deadzone + touch priority. */
    memset(&raw, 0, sizeof(raw));
    raw.cstick_x = 0.05f; raw.cstick_y = -0.05f;
    out = nt_input_resolve(&raw, 45.0f);
    assert(!out.aim_valid && out.aim_degrees == 45.0f);
    raw.cstick_x = 0.0f; raw.cstick_y = -0.8f; /* up on C-Stick -> 90 deg */
    out = nt_input_resolve(&raw, 45.0f);
    assert(out.aim_valid && fabsf(out.aim_degrees - 90.0f) < 0.001f);
    raw.cstick_x = -0.8f; raw.cstick_y = 0.0f; /* left on C-Stick -> 180 deg */
    out = nt_input_resolve(&raw, 45.0f);
    assert(out.aim_valid && fabsf(out.aim_degrees - 180.0f) < 0.001f);
    raw.touch_active = true; raw.touch_x = 320; raw.touch_y = 120; /* touch overrides C-Stick -> 0 deg */
    out = nt_input_resolve(&raw, 45.0f);
    assert(out.aim_valid && fabsf(out.aim_degrees - 0.0f) < 0.001f);
    memset(&raw, 0, sizeof(raw));
    raw.fire_pressed = raw.fire_held = raw.pickup_pressed = true;
    raw.next_area = raw.next_subarea = raw.regenerate = raw.cycle_weapon = raw.quit = true;
    out = nt_input_resolve(&raw, 0.0f);
    assert(out.fire_pressed && out.fire_held && out.pickup_pressed && out.next_area);
    assert(out.next_subarea && out.regenerate && out.cycle_weapon && out.quit);
    return 0;
}
