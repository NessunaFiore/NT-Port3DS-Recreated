#include "nt_unlock.h"
#include "nt_sheet_cache.h"
#include "nt_achievement_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool popped(const NtPopups *q, unsigned kind, unsigned id)
{
    unsigned i;
    for (i = 0u; i < q->count; ++i)
        if (q->items[i].kind == kind && q->items[i].id == id) return true;
    return false;
}

/* A sheet drawn this frame or the last is never replaced. */
static void test_sheet_slots(void)
{
    const int full[NT_SHEET_SLOTS] = {1, 2, 3, 4}, part[NT_SHEET_SLOTS] = {1, 2, -1, -1};
    const unsigned used[NT_SHEET_SLOTS] = {10u, 4u, 9u, 6u};
    const unsigned busy[NT_SHEET_SLOTS] = {10u, 9u, 10u, 9u};
    assert(nt_sheet_slot(full, used, 3, 10u, true) == 2);
    assert(nt_sheet_slot(full, used, 7, 10u, true) == 1);
    assert(nt_sheet_slot(full, busy, 7, 10u, true) == -1);
    assert(nt_sheet_slot(part, used, 7, 10u, true) == 2);
    assert(nt_sheet_slot(part, used, 7, 10u, false) == 1);
}

int main(void)
{
    test_sheet_slots();
    NtProfile p, b;
    NtPopups q = {0};
    uint8_t buf[NT_PROFILE_BYTES];
    unsigned got, max, r;

    nt_profile_default(&p);
    /* scrInit.gml: a new profile has Fish and Crystal only. */
    assert(nt_unlock_has_race(&p, 1u) && nt_unlock_has_race(&p, 2u));
    for (r = 3u; r <= 16u; ++r) assert(!nt_unlock_has_race(&p, r));

    nt_unlock_race(&p, 4u, &q); /* Player/Destroy_0: dying unlocks Melting */
    assert(popped(&q, NT_POP_RACE, 4u) && popped(&q, NT_POP_ACHIEVEMENT, 0u));
    q.count = 0u;
    nt_unlock_race(&p, 4u, &q);
    assert(q.count == 0u); /* once only */

    /* scrUnlocksArea. */
    {
        static const struct { unsigned area, race; } rules[] = {
            {2, 3}, {3, 5}, {103, 6}, {5, 8}, {105, 9}, {6, 7}};
        for (r = 0u; r < 6u; ++r) {
            assert(!nt_unlock_has_race(&p, rules[r].race));
            nt_unlock_area(&p, 1u, rules[r].area, 0u, false, &q);
            assert(nt_unlock_has_race(&p, rules[r].race));
        }
    }
    nt_unlock_area(&p, 1u, 1u, 0u, false, &q);
    assert(!nt_unlock_has_race(&p, 10u));
    nt_unlock_area(&p, 1u, 1u, 1u, true, &q); /* Hard starts on loop 1: not a loop yet */
    assert(!nt_unlock_has_race(&p, 10u));
    nt_unlock_area(&p, 1u, 1u, 1u, false, &q);
    assert(nt_unlock_has_race(&p, 10u));
    nt_unlock_area(&p, 3u, 102u, 0u, false, &q); /* Eyes B at the pizza sewers */
    assert(nt_unlock_has_skin_b(&p, 3u));
    nt_unlock_area(&p, 1u, 104u, 0u, false, &q); /* only as Crystal */
    assert(!nt_unlock_has_skin_b(&p, 2u));
    nt_unlock_area(&p, 2u, 104u, 0u, false, &q);
    assert(nt_unlock_has_skin_b(&p, 2u));
    nt_unlock_area(&p, 9u, 2u, 1u, true, &q);
    assert(nt_unlock_has_skin_b(&p, 9u));

    q.count = 0u;
    nt_unlock_loop(&p, 1u, &q);
    assert(!p.hard_unlocked && nt_unlock_has_achievement(&p, NT_ACH_LOOPED));
    nt_unlock_loop(&p, 2u, &q);
    assert(p.hard_unlocked && popped(&q, NT_POP_HARD, 0u));

    /* Crowns: per mutant; all twelve grant Vault Raider. */
    nt_unlock_crown(&p, 1u, 1u, &q);
    assert(!nt_unlock_has_achievement(&p, NT_ACH_CROWN_LIFE));
    nt_unlock_crown(&p, 1u, 2u, &q);
    assert(nt_unlock_has_crown(&p, 1u, 2u) && !nt_unlock_has_crown(&p, 2u, 2u));
    assert(nt_unlock_has_achievement(&p, NT_ACH_CROWN_LIFE));
    for (r = 3u; r < 14u; ++r) nt_unlock_crown(&p, 1u, r, &q);
    assert(nt_unlock_has_achievement(&p, NT_ACH_VAULT_RAIDER));

    /* Golden weapons. */
    assert(!nt_unlock_gold(&p, 1u, 40u, 39u, false, false, &q));
    assert(!nt_unlock_gold(&p, 1u, 39u, 39u, true, false, &q));
    assert(nt_unlock_gold(&p, 1u, 127u, 39u, true, false, &q) && p.gold[0] == 127u);
    assert(nt_unlock_has_achievement(&p, NT_ACH_GOOD_FIND));

    /* scrOnBossKill. */
    nt_unlock_boss(&p, 1u, 3u, &q);
    assert(nt_unlock_has_achievement(&p, NT_ACH_MOM) && !nt_unlock_has_skin_b(&p, 10u));
    nt_unlock_boss(&p, 10u, 3u, &q);
    assert(nt_unlock_has_skin_b(&p, 10u));
    nt_unlock_boss(&p, 1u, 9u, &q);
    assert(nt_unlock_has_race(&p, 11u));
    nt_unlock_throne(&p, 4u, true, false, 100u, &q);
    assert(!nt_unlock_has_skin_b(&p, 4u));
    nt_unlock_throne(&p, 4u, false, false, 100u, &q);
    assert(nt_unlock_has_skin_b(&p, 4u));
    nt_unlock_throne(&p, 5u, false, false, 18000u, &q);
    assert(!nt_unlock_has_skin_b(&p, 5u));

    nt_unlock_ultra(&p, 1u, &q);
    assert(!nt_unlock_has_race(&p, 14u));
    nt_unlock_ultra(&p, 14u, &q);
    assert(nt_unlock_has_race(&p, 14u));

    nt_unlock_sit(&p, 1u, false, 0u, &q);
    assert(!nt_unlock_has_skin_b(&p, 6u) && !nt_unlock_has_skin_b(&p, 1u));
    for (r = 0u; r < 12u; ++r) { p.gold[r] = 127u; p.race[r].loops = 1u; }
    nt_unlock_sit(&p, 1u, false, 0u, &q);
    assert(nt_unlock_has_skin_b(&p, 6u) && nt_unlock_has_skin_b(&p, 1u));

    /* Progress and the 100 % achievement. */
    nt_unlock_reset(&p);
    nt_unlock_progress(&p, 0u, &got, &max);
    assert(got == 2u && max == 12u * 14u + 1u);
    nt_unlock_check_complete(&p, &q);
    assert(!nt_unlock_has_achievement(&p, NT_ACH_ULTRA_MUTANT));
    nt_unlock_all(&p);
    nt_unlock_progress(&p, 0u, &got, &max);
    assert(got == max);

    /* Hidden achievements show once the Throne has fallen. */
    nt_unlock_reset(&p);
    assert(nt_unlock_achievement_hidden(&p, 36u, true));
    assert(!nt_unlock_achievement_hidden(&p, 0u, false));
    nt_unlock_achievement(&p, NT_ACH_THRONE, &q);
    assert(!nt_unlock_achievement_hidden(&p, 36u, true));
    assert(nt_unlock_achievement_hidden(&p, NT_ACH_UNSTOPPABLE, true));
    nt_unlock_all(&p);
    assert(!nt_unlock_achievement_hidden(&p, NT_ACH_UNSTOPPABLE, true));

    /* Version 3 round trip. */
    nt_unlock_reset(&p);
    nt_unlock_crown(&p, 2u, 5u, &q);
    nt_unlock_achievement(&p, 57u, &q);
    p.gold[15] = 127u; p.skin_pick[2] = 1u; p.race[14].uniq = 77u; p.bandit_kills = 9u;
    assert(nt_profile_encode(&p, buf, sizeof(buf)) == NT_PROFILE_BYTES);
    assert(nt_profile_decode(&b, buf, sizeof(buf)));
    assert(b.races == p.races && b.achievements == p.achievements && b.crowns[1] == p.crowns[1]);
    assert(b.gold[15] == 127u && b.skin_pick[2] == 1u && !b.skin_pick[3]);
    assert(b.race[14].uniq == 77u && b.bandit_kills == 9u);
    /* Achievements without art (44..58) no longer exist: every rule id stays below. */
    assert(NT_ACHIEVEMENT_COUNT == 44 && NT_ACH_ULTRA_MUTANT < NT_ACHIEVEMENT_COUNT);
    nt_profile_default(&b);
    q.count = 0u;
    nt_unlock_achievement(&b, NT_ACHIEVEMENT_COUNT, &q);
    assert(q.count == 0u && b.achievements == 0u);
    nt_unlock_all(&b);
    assert(b.achievements == ((uint64_t)1u << NT_ACHIEVEMENT_COUNT) - 1u);
    /* English (setting 0) must show English, Spanish (1) Spanish. */
    for (r = 0u; r < nt_unlock_text_count; ++r)
        if (nt_unlock_texts[r].race == 3u && nt_unlock_texts[r].skin == 0u) break;
    assert(r < nt_unlock_text_count);
    assert(strstr(nt_unlock_texts[r].title[nt_unlock_text_column(0u)], "UNLOCKED"));
    assert(strstr(nt_unlock_texts[r].title[nt_unlock_text_column(1u)], "DESBLOQUEAD"));
    puts("test_unlock: OK");
    return 0;
}
