#include "nt_tutorial.h"
#include <string.h>

void nt_tutorial_start(NtTutorial *tutorial)
{
    memset(tutorial, 0, sizeof(*tutorial));
    tutorial->active = true;
    tutorial->step = NT_TUT_WALK;
}

void nt_tutorial_event(NtTutorial *tutorial, unsigned step)
{
    if (!tutorial->active || tutorial->step != step || tutorial->complete) return;
    tutorial->complete = true;
    tutorial->wait = 30u;
}

NtTutorialAction nt_tutorial_tick(NtTutorial *tutorial)
{
    if (!tutorial->active || !tutorial->wait || --tutorial->wait) return NT_TUT_NONE;
    tutorial->complete = false;
    ++tutorial->step;
    if (tutorial->step == NT_TUT_FIN) tutorial->wait = 45u;
    if (tutorial->step >= NT_TUT_STEPS) {
        tutorial->step = NT_TUT_STEPS - 1u;
        if (tutorial->portal) return NT_TUT_NONE;
        tutorial->portal = true;
        return NT_TUT_OPEN_PORTAL;
    }
    return tutorial->step == NT_TUT_PICKUP ? NT_TUT_SPAWN_CHEST : NT_TUT_NONE;
}
