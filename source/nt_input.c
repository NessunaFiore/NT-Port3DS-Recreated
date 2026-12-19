#include "nt_input.h"
#include <math.h>
#include <string.h>

#define NT_RAD_TO_DEG 57.29577951308232f
/* Hardware-noise filter, not a gameplay value: prevents idle Circle Pad drift. */
#define NT_CIRCLE_DEADZONE 0.12f
#define NT_CSTICK_DEADZONE 0.18f

NtInputIntent nt_input_resolve(const NtRawInput *raw, float last_aim_degrees)
{
    NtInputIntent out;
    float x, y, length, cx, cy;
    memset(&out, 0, sizeof(out));
    if (!raw) return out;
    x = raw->circle_x + (raw->right ? 1.0f : 0.0f) - (raw->left ? 1.0f : 0.0f);
    y = raw->circle_y + (raw->down ? 1.0f : 0.0f) - (raw->up ? 1.0f : 0.0f);
    if (!raw->left && !raw->right && !raw->up && !raw->down &&
        x * x + y * y < NT_CIRCLE_DEADZONE * NT_CIRCLE_DEADZONE) {
        x = 0.0f;
        y = 0.0f;
    }
    length = sqrtf(x * x + y * y);
    if (length > 1.0f) { x /= length; y /= length; }
    out.move_x = x; out.move_y = y;
    out.fire_pressed = raw->fire_pressed; out.fire_held = raw->fire_held;
    out.pickup_pressed = raw->pickup_pressed;
    out.active_skill_pressed = raw->active_skill_pressed;
    out.active_skill_held = raw->active_skill_held;
    out.next_area = raw->next_area; out.next_subarea = raw->next_subarea;
    out.regenerate = raw->regenerate; out.cycle_weapon = raw->cycle_weapon;
    out.quit = raw->quit;
    out.aim_degrees = last_aim_degrees;
    cx = raw->cstick_x;
    cy = raw->cstick_y;
    if (raw->touch_active) {
        const float dx = raw->touch_x - 160.0f;
        const float dy = 120.0f - raw->touch_y;
        if (dx != 0.0f || dy != 0.0f) {
            out.aim_degrees = atan2f(dy, dx) * NT_RAD_TO_DEG;
            if (out.aim_degrees < 0.0f) out.aim_degrees += 360.0f;
        }
        out.aim_valid = true;
    } else if (cx * cx + cy * cy >= NT_CSTICK_DEADZONE * NT_CSTICK_DEADZONE) {
        /* Circle Pad Pro (Old 3DS) / C-Stick (New 3DS) right-stick aiming. */
        out.aim_degrees = atan2f(-cy, cx) * NT_RAD_TO_DEG;
        if (out.aim_degrees < 0.0f) out.aim_degrees += 360.0f;
        out.aim_valid = true;
    } else if (x != 0.0f || y != 0.0f) {
        /* World y increases downward; weapon angles are screen-up positive. */
        out.aim_degrees = atan2f(-y, x) * NT_RAD_TO_DEG;
        if (out.aim_degrees < 0.0f) out.aim_degrees += 360.0f;
        out.aim_valid = true;
    }
    return out;
}

bool nt_input_select_pause_step(bool select_held, bool other_key_pressed,
    bool *select_was_held, bool *select_combo_used)
{
    bool pause_triggered = false;
    if (!select_was_held || !select_combo_used) return false;
    if (select_held) {
        if (!*select_was_held) {
            *select_was_held = true;
            *select_combo_used = other_key_pressed;
        } else if (other_key_pressed) {
            *select_combo_used = true;
        }
    } else if (*select_was_held) {
        if (!*select_combo_used) pause_triggered = true;
        *select_was_held = false;
        *select_combo_used = false;
    }
    return pause_triggered;
}
