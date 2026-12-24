#ifndef NT_TUTORIAL_H
#define NT_TUTORIAL_H
#include <stdbool.h>
#include <stdint.h>

/* objects/TutCont: the steps of the first run of a new player. */
enum {
    NT_TUT_WALK = 1, NT_TUT_PICKUP, NT_TUT_SHOOT, NT_TUT_SWAP, NT_TUT_POWER, NT_TUT_FIN, NT_TUT_STEPS
};
typedef enum NtTutorialAction { NT_TUT_NONE = 0, NT_TUT_SPAWN_CHEST, NT_TUT_OPEN_PORTAL } NtTutorialAction;
typedef struct NtTutorial {
    bool active, complete, portal;
    uint8_t step;
    uint8_t wait; /* alarm[0] */
} NtTutorial;

void nt_tutorial_start(NtTutorial *tutorial);
/* complete_step(): only the current step counts, 30 frames before the next one. */
void nt_tutorial_event(NtTutorial *tutorial, unsigned step);
/* One game frame (TutCont/Alarm_0.gml). */
NtTutorialAction nt_tutorial_tick(NtTutorial *tutorial);
#endif
