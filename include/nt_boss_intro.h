#ifndef NT_BOSS_INTRO_H
#define NT_BOSS_INTRO_H

/* Boss presentation (scripts/scrBossIntro + objects/UberCont/Draw_0). Portable, 30 Hz. */
#include <stdbool.h>
#include <stdint.h>

#define NT_BOSS_INTRO_TICKS 40u /* UberCont alarm[2] */
#define NT_BOSS_INTRO_ARTS 9    /* sprBossIntro subimages used by the port: 0..8 */

typedef struct NtBossIntro {
    float boss_x, name_x; /* offsets from the centre of the view */
    uint8_t art, tick, splat;
    bool active, show_name;
} NtBossIntro;

/* Art index of a boss id (data/nt_boss_data.h), or -1 if it has no presentation. */
int nt_boss_intro_art(uint8_t boss_id);
void nt_boss_intro_start(NtBossIntro *intro, uint8_t art);
/* One tick; returns true on the tick the presentation ends. */
bool nt_boss_intro_step(NtBossIntro *intro);

#endif
