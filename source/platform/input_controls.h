#ifndef NT3DS_INPUT_CONTROLS_H
#define NT3DS_INPUT_CONTROLS_H
#include <3ds.h>

/* Single editable mapping table: platform key mask -> raw intent field. */
typedef enum NtControlAction {
    NT_CONTROL_FIRE, NT_CONTROL_PICKUP, NT_CONTROL_NEXT_AREA,
    NT_CONTROL_NEXT_SUBAREA, NT_CONTROL_REGENERATE, NT_CONTROL_CYCLE,
    NT_CONTROL_QUIT, NT_CONTROL_SELECT_MODE
} NtControlAction;
typedef struct NtControlBinding { u32 key; NtControlAction action; } NtControlBinding;
static const NtControlBinding NT_CONTROL_TABLE[] = {
    { KEY_A, NT_CONTROL_FIRE }, { KEY_B, NT_CONTROL_PICKUP },
    { KEY_R, NT_CONTROL_NEXT_AREA }, { KEY_L, NT_CONTROL_NEXT_SUBAREA },
    { KEY_X, NT_CONTROL_REGENERATE }, { KEY_Y, NT_CONTROL_CYCLE },
    { KEY_START, NT_CONTROL_QUIT }, { KEY_SELECT, NT_CONTROL_SELECT_MODE }
};
/* In Normal Run (remapped in main.c):
 *   R = Fire, A = Pickup, B = Swap weapon, SELECT = Pause, START = Menu,
 *   Touch / Circle Pad Pro / New 3DS C-Stick = Aim, Pad/D-Pad = Move.
 *   Area/subarea/seed/stress debug shortcuts are disabled.
 * In Debug Run (godmode + infinite ammo):
 *   Uses NT_CONTROL_TABLE (A = Fire, B = Pickup, Y = Swap, R = Area, L = Subarea,
 *   X = Seed, SELECT = Pause, SELECT+Y = Stress, START = Menu).
 * In Enemy Debug Map:
 *   R/L change enemy cell, X resets cell, B returns to menu, A fires.
 */
#define NT_CONTROL_TABLE_COUNT (sizeof(NT_CONTROL_TABLE)/sizeof(NT_CONTROL_TABLE[0]))
#endif
