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
 *   R/ZR = Fire, L/ZL = Active Skill, A = Pickup, B = Swap weapon,
 *   SELECT (release, no combo) = Pause, START = Menu,
 *   PAUSE + D-Pad Left/Right = Auto-Aim 0%..100% (10% steps, default 0% OFF),
 *   Touch / Circle Pad Pro / New 3DS C-Stick = Aim, Pad/D-Pad = Move.
 *   X = Y.V. airhorn (also in Debug Run while in Y.V.'s Crib).
 *   Area/subarea/seed/stress debug shortcuts are disabled.
 * In Debug Run (godmode + infinite ammo):
 *   A = Fire, B = Pickup, Y = Swap, L/ZL = Active Skill, R = Cycle 121 weapons,
 *   X = Seed, SELECT+R = Area, SELECT+L = Subarea, SELECT+Y = Stress,
 *   SELECT+B = Cycle character, SELECT+A = Level Up + Mutation Screen,
 *   SELECT+X = Grant next mutation, SELECT+LEFT = Remove last mutation,
 *   SELECT+RIGHT = Cycle Ultra (0..2/3), SELECT+UP = Spawn Rad source,
 *   SELECT+DOWN = Ability Room, press again for Trajectory Test Scene,
 *   SELECT (release, no combo) = Pause, START = Menu.
 * In Enemy Debug Map:
 *   R/L change enemy cell, X resets cell, B returns to menu, A fires.
 */
#define NT_CONTROL_TABLE_COUNT (sizeof(NT_CONTROL_TABLE)/sizeof(NT_CONTROL_TABLE[0]))
#endif
