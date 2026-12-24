#include "nt_profile.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    NtProfile a, b;
    uint8_t buf[NT_PROFILE_BYTES];

    nt_profile_default(&a);
    assert(!a.hard_unlocked && a.proto_weapon == NT_PROFILE_RUSTY_REVOLVER && !a.proto_cursed);

    assert(!nt_profile_reach_loop(&a, 1u) && !a.hard_unlocked);
    assert(nt_profile_reach_loop(&a, 2u) && a.hard_unlocked); /* GameCont/Other_5.gml:158 */
    assert(!nt_profile_reach_loop(&a, 3u));

    a.proto_weapon = 127u;
    a.proto_cursed = 1u;
    assert(nt_profile_encode(&a, buf, sizeof(buf)) == NT_PROFILE_BYTES);
    assert(nt_profile_decode(&b, buf, sizeof(buf)));
    assert(b.hard_unlocked && b.proto_weapon == 127u && b.proto_cursed);

    assert(!nt_profile_decode(&b, buf, sizeof(buf) - 1u)); /* truncated */
    assert(!b.hard_unlocked && b.proto_weapon == NT_PROFILE_RUSTY_REVOLVER);
    buf[13] ^= 1u; /* corrupt body */
    assert(!nt_profile_decode(&b, buf, sizeof(buf)));
    buf[13] ^= 1u;
    buf[4] = 9u; /* unknown version */
    assert(!nt_profile_decode(&b, buf, sizeof(buf)));
    assert(!nt_profile_decode(&b, NULL, 0u)); /* missing */
    assert(nt_profile_encode(&a, buf, 4u) == 0u);
    /* A version-1 file (no statistics) still loads. */
    {
        static const uint8_t v1[NT_PROFILE_V1_BYTES] = {'N','T','3','P', 1,0, 4,0, 0,0,0,0, 1,120,0,0};
        uint8_t old[NT_PROFILE_V1_BYTES];
        uint32_t crc = 0xFFFFFFFFu;
        unsigned i, k;
        memcpy(old, v1, sizeof(old));
        for (i = 12u; i < sizeof(old); ++i)
            for (crc ^= old[i], k = 0u; k < 8u; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        crc = ~crc;
        for (i = 0u; i < 4u; ++i) old[8u + i] = (uint8_t)(crc >> (8u * i));
        assert(nt_profile_decode(&b, old, sizeof(old)));
        assert(b.hard_unlocked && b.proto_weapon == 120u && b.race[0].runs == 0u);
    }
    /* scrPlayerUpdateBestRunStats. */
    {
        NtRunEnd run = {0};
        char name[24];
        nt_profile_default(&a);
        nt_profile_run_start(&a, 1u, false);
        nt_profile_add_loops(&a, 1u, 2u);
        run.kills = 50u; run.ticks = 900u; run.area = 3u; run.sub = 2u; run.loop = 1u; run.won = true;
        nt_profile_run_end(&a, 1u, &run);
        run.kills = 10u; run.ticks = 600u; run.won = false; run.died = true;
        nt_profile_run_start(&a, 1u, false);
        nt_profile_run_end(&a, 1u, &run);
        assert(a.race[0].runs == 2u && a.race[0].kills == 60u && a.race[0].loops == 2u);
        assert(a.race[0].wins == 1u && a.race[0].deaths == 1u && a.race[0].time_ticks == 1500u);
        assert(a.race[0].streak == 0u && a.race[0].best_streak == 1u && a.race[0].fast_ticks == 900u);
        assert(a.race[0].best.kills == 50u);
        nt_profile_map_name(name, sizeof(name), &a.race[0].best, false);
        assert(strcmp(name, "3-2 L1") == 0);
        nt_profile_run_start(&a, 0u, false); /* out of range: ignored */
        nt_profile_run_start(&a, 17u, false);
        assert(nt_profile_encode(&a, buf, sizeof(buf)) == NT_PROFILE_BYTES);
        assert(nt_profile_decode(&b, buf, sizeof(buf)));
        assert(memcmp(&a.race[0], &b.race[0], sizeof(a.race[0])) == 0);
    }
    { /* daily and weekly: counted apart, survive a save, and a version-3 file still loads */
        static NtProfile p, q;
        static uint8_t data[NT_PROFILE_BYTES];
        NtRunEnd run = {0};
        nt_profile_default(&p);
        nt_profile_run_special(&p, 1u, 1u);
        nt_profile_run_special(&p, 1u, 2u);
        nt_profile_run_special(&p, 1u, 0u);
        run.kills = 7u; run.special = 1u; run.area = 2u;
        nt_profile_run_end(&p, 1u, &run);
        assert(p.race[0].days == 1u && p.race[0].weeks == 1u);
        assert(p.race[0].day_best.kills == 7u && p.race[0].week_best.kills == 0u);
        assert(nt_profile_encode(&p, data, sizeof(data)) == NT_PROFILE_BYTES);
        assert(nt_profile_decode(&q, data, sizeof(data)));
        assert(q.race[0].days == 1u && q.race[0].day_best.area == 2u && q.race[0].best.kills == 7u);
    }
    puts("test_profile: OK");
    return 0;
}
