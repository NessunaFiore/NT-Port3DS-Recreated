#include "nt_boss_intro.h"
#include "nt_boss_data.h"
#include <string.h>

int nt_boss_intro_art(uint8_t boss_id)
{
    switch (boss_id) {
    case NT_BOSS_BANDIT: return 0;
    case NT_BOSS_SCRAP: return 1;
    case NT_BOSS_LIL_HUNTER: return 2;
    case NT_BOSS_NOTHING: return 3;
    case NT_BOSS_NOTHING2: return 4;
    case 3: return 5; /* Frog Queen */
    case NT_BOSS_HYPER_CRYSTAL: return 6;
    case NT_BOSS_TECHNOMANCER: return 7;
    case 10: return 8; /* Captain */
    default: return -1;
    }
}

void nt_boss_intro_start(NtBossIntro *intro, uint8_t art)
{
    if (!intro) return;
    memset(intro, 0, sizeof(*intro));
    intro->art = art;
    intro->boss_x = 320.0f;
    intro->active = true;
}

bool nt_boss_intro_step(NtBossIntro *intro)
{
    if (!intro || !intro->active) return false;
    intro->boss_x -= intro->boss_x > 20.0f || intro->boss_x < 5.0f ? 60.0f : 0.5f;
    if (intro->boss_x < 20.0f) {
        if (intro->show_name && intro->splat < 3u) ++intro->splat;
        intro->show_name = true;
        intro->name_x += intro->boss_x < 5.0f ? 20.0f : 0.5f;
    }
    if (++intro->tick >= NT_BOSS_INTRO_TICKS) {
        intro->active = false;
        return true;
    }
    return false;
}
