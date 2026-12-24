#include <assert.h>
#include <stdio.h>
#include "nt_tutorial.h"

static NtTutorialAction run(NtTutorial *t, unsigned frames)
{
    NtTutorialAction last = NT_TUT_NONE, a;
    while (frames--) if ((a = nt_tutorial_tick(t)) != NT_TUT_NONE) last = a;
    return last;
}

int main(void)
{
    NtTutorial t;
    unsigned s;
    nt_tutorial_start(&t);
    nt_tutorial_event(&t, NT_TUT_SHOOT); /* not the current step: ignored */
    assert(run(&t, 100u) == NT_TUT_NONE && t.step == NT_TUT_WALK);
    nt_tutorial_event(&t, NT_TUT_WALK);
    assert(run(&t, 29u) == NT_TUT_NONE && t.step == NT_TUT_WALK);
    assert(run(&t, 1u) == NT_TUT_SPAWN_CHEST && t.step == NT_TUT_PICKUP);
    for (s = NT_TUT_PICKUP; s <= NT_TUT_POWER; ++s) {
        nt_tutorial_event(&t, s);
        (void)run(&t, 30u);
        assert(t.step == s + 1u);
    }
    assert(run(&t, 44u) == NT_TUT_NONE);
    assert(run(&t, 1u) == NT_TUT_OPEN_PORTAL);
    assert(run(&t, 200u) == NT_TUT_NONE);
    puts("test_tutorial OK");
    return 0;
}
