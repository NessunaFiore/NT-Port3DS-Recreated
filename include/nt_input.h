#ifndef NT_INPUT_H
#define NT_INPUT_H

#include <stdbool.h>

typedef struct NtRawInput {
    float circle_x, circle_y; /* normalized platform axis, nominally [-1,1] */
    float cstick_x, cstick_y; /* right stick: New 3DS C-Stick / Old 3DS Circle Pad Pro */
    bool up, down, left, right;
    bool fire_pressed, fire_held, pickup_pressed;
    bool active_skill_pressed, active_skill_held;
    bool next_area, next_subarea, regenerate, cycle_weapon, quit;
    bool touch_active;
    float touch_x, touch_y;
} NtRawInput;

typedef struct NtInputIntent {
    float move_x, move_y;
    float aim_degrees;
    bool aim_valid, fire_pressed, fire_held, pickup_pressed;
    bool active_skill_pressed, active_skill_held;
    bool next_area, next_subarea, regenerate, cycle_weapon, quit;
} NtInputIntent;

/* Pure mapping: touch aims at the screen center; otherwise retain last aim. */
NtInputIntent nt_input_resolve(const NtRawInput *raw, float last_aim_degrees);

/* Pure SELECT-release pause gate: triggers pause ONLY when SELECT is released
   and no other button (e.g. SELECT+R/L/Y/A/X) was pressed while SELECT was held. */
bool nt_input_select_pause_step(bool select_held, bool other_key_pressed,
    bool *select_was_held, bool *select_combo_used);

#endif
