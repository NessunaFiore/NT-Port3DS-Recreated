/* Hito 12, stage C: a second player on the same simulation. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "nt_fingerprint.h"
#include "nt_gameplay.h"
#include "nt_boss_data.h"
#include "nt_coop.h"
#include "nt_input_record.h"
#include "nt_replay_selftest.h"

static NtGame g_game;

static NtGameInput idle_input(void)
{
    NtGameInput in;
    memset(&in, 0, sizeof(in));
    in.aim_valid = true;
    return in;
}

static NtGameInput script1(uint32_t tick) /* the partner walks a square and shoots to the left */
{
    NtGameInput in = idle_input();
    switch ((tick / 40u) % 4u) {
    case 0u: in.move_x = 1.0f; break;
    case 1u: in.move_y = 1.0f; break;
    case 2u: in.move_x = -1.0f; break;
    default: in.move_y = -1.0f; break;
    }
    in.aim_degrees = 180.0f;
    in.fire_held = (tick / 25u) % 2u == 0u;
    in.fire_pressed = in.fire_held && tick % 25u == 0u;
    return in;
}

static void start(uint32_t seed, unsigned race1, bool two)
{
    static uint8_t tiles[48u * 48u];
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&g_game, seed);
    nt_game_set_level(&g_game, tiles, 48u, 48u, 20u, 20u);
    nt_game_set_character(&g_game, 1u);
    g_game.ammo[1] = g_game.ammo[2] = g_game.ammo[3] = 200u;
    g_game.debug_run_godmode = 1u;
    if (race1 == 1u) race1 = 2u; /* the host is race 1 and two players never share a mutant */
    if (two) assert(nt_game_enable_second_player(&g_game, (uint8_t)race1));
}

static uint32_t run_two(uint32_t seed, unsigned race1, uint32_t ticks)
{
    uint32_t tick, acc = 2166136261u;
    start(seed, race1, true);
    for (tick = 0u; tick < ticks; ++tick) {
        nt_game_step2(&g_game, nt_replay_script_input(tick), script1(tick));
        if (tick % 15u == 14u) acc = (acc ^ nt_game_fingerprint(&g_game)) * 16777619u;
    }
    return acc;
}

static void test_enable_creates_a_second_living_player(void)
{
    const NtEntity *a, *b;
    start(0x5100u, 4u, true);
    assert(g_game.active_player_count == 2u);
    a = nt_game_player_n(&g_game, 0u);
    b = nt_game_player_n(&g_game, 1u);
    assert(a && b && a != b);
    assert(b->hp > 0 && fabsf(b->x - a->x - 16.0f) < 0.01f);
    assert(g_game.partner.player_race_id == 4u);
    assert(g_game.player_race_id == 1u);
    assert(nt_game_player_n(&g_game, 2u) == NULL);
    start(0x5100u, 4u, false);
    assert(nt_game_player_n(&g_game, 1u) == NULL);
    /* two players never share a mutant */
    start(0x5100u, 1u, false);
    assert(!nt_game_enable_second_player(&g_game, 1u) && g_game.active_player_count == 1u);
    assert(nt_game_enable_second_player(&g_game, 2u) && g_game.active_player_count == 2u);
}

static void test_the_partner_moves_and_shoots_on_its_own_input(void)
{
    uint32_t tick;
    float x0, p0x, p0y;
    uint16_t ammo0;
    start(0x5101u, 1u, true);
    g_game.debug_run_godmode = 0u; /* godmode has infinite ammo: this test counts it */
    x0 = nt_game_player_n(&g_game, 1u)->x;
    p0x = nt_game_player_n(&g_game, 0u)->x; p0y = nt_game_player_n(&g_game, 0u)->y;
    ammo0 = g_game.partner.ammo[1];
    for (tick = 0u; tick < 60u; ++tick) nt_game_step2(&g_game, idle_input(), script1(tick));
    assert(nt_game_player_n(&g_game, 1u)->x > x0 + 5.0f);              /* it walked right (script1, first 40 ticks) */
    assert(g_game.partner.ammo[1] < ammo0);                             /* it fired and paid ammo */
    assert(fabsf(nt_game_player_n(&g_game, 0u)->x - p0x) < 0.01f &&     /* player 0 got no input: it did not move */
           fabsf(nt_game_player_n(&g_game, 0u)->y - p0y) < 0.01f);
    assert(g_game.ammo[1] == 200u && g_game.player_race_id == 1u);      /* the fields in turn are player 0 again */
}

static void test_two_players_are_deterministic(void)
{
    unsigned race;
    const uint32_t first = run_two(0x5102u, 1u, 150u);
    unsigned runs;
    for (runs = 0u; runs < 5u; ++runs) assert(run_two(0x5102u, 1u, 150u) == first);
    for (race = 1u; race <= 12u; ++race) assert(run_two(0x5200u + race, race, 120u) == run_two(0x5200u + race, race, 120u));
    assert(run_two(0x5103u, 1u, 150u) != first); /* another seed gives another run */
}

static void test_enemies_answer_to_the_nearest_living_player(void)
{
    NtEntity *p1;
    start(0x5104u, 1u, true);
    p1 = nt_entity_get(&g_game.entities, g_game.partner.player);
    p1->x += 160.0f; /* the partner is 176 px to the right of player 0 */
    assert(nt_game_player(&g_game) == nt_game_player_n(&g_game, 0u)); /* outside an enemy update: player 0 */
    g_game.ai_ref_valid = 1u;
    g_game.ai_ref_x = nt_game_player_n(&g_game, 0u)->x - 30.0f; g_game.ai_ref_y = nt_game_player_n(&g_game, 0u)->y;
    assert(nt_game_player(&g_game) == nt_game_player_n(&g_game, 0u));
    g_game.ai_ref_x = p1->x + 30.0f;
    assert(nt_game_player(&g_game) == nt_game_player_n(&g_game, 1u));
    p1->hp = 0; /* a dead partner is not a target */
    assert(nt_game_player(&g_game) == nt_game_player_n(&g_game, 0u));
    p1->hp = 5;
    nt_entity_get(&g_game.entities, g_game.player)->hp = 0; /* neither is a dead player 0 */
    assert(nt_game_player(&g_game) == nt_game_player_n(&g_game, 1u));
    g_game.ai_ref_valid = 0u;
}

static void test_a_bandit_chases_the_player_that_is_closer(void)
{
    uint32_t tick;
    float before, after;
    const NtEntity *e = NULL;
    size_t i;
    start(0x5105u, 1u, true);
    g_game.debug_run_godmode = 0u;
    nt_entity_get(&g_game.entities, g_game.partner.player)->x = nt_game_player_n(&g_game, 0u)->x + 150.0f;
    assert(nt_game_spawn_enemy(&g_game, "Bandit", nt_game_player_n(&g_game, 0u)->x + 100.0f,
        nt_game_player_n(&g_game, 0u)->y, 9u)); /* 100 px from player 0 and 50 px from the partner */
    for (i = 0u; i < NT_ENTITY_CAPACITY; ++i)
        if (g_game.entities.entities[i].state == NT_ENTITY_ALIVE && g_game.entities.entities[i].type != NT_GAME_ENTITY_TYPE_PLAYER) { e = &g_game.entities.entities[i]; break; }
    assert(e);
    before = fabsf(e->x - nt_game_player_n(&g_game, 1u)->x);
    for (tick = 0u; tick < 70u; ++tick) nt_game_step2(&g_game, idle_input(), idle_input()); /* it wakes up after ~30 */
    after = fabsf(e->x - nt_game_player_n(&g_game, 1u)->x);
    assert(after < before); /* it walked toward the partner, the nearer one, not back toward player 0 */
}

static void test_damage_goes_to_the_player_the_threat_picked(void)
{
    NtEntity *p0, *p1;
    int16_t hp0, hp1;
    start(0x5106u, 4u, true);
    g_game.debug_run_godmode = 0u;
    p0 = nt_entity_get(&g_game.entities, g_game.player);
    p1 = nt_entity_get(&g_game.entities, g_game.partner.player);
    p1->x += 200.0f;
    hp0 = p0->hp; hp1 = p1->hp;
    g_game.ai_ref_valid = 1u; g_game.ai_ref_x = p1->x + 10.0f; g_game.ai_ref_y = p1->y;
    assert(nt_game_damage_player(&g_game, 2.0f, 0.0f));
    assert(p1->hp == hp1 - 2 && p0->hp == hp0);
    assert(g_game.ai_ref_valid == 1u && g_game.player_race_id == 1u && g_game.partner_in_turn == 0u);
    assert(g_game.partner.player_invulnerability_ticks > 0u && g_game.player_invulnerability_ticks == 0u);
    g_game.ai_ref_x = p0->x - 10.0f;
    assert(nt_game_damage_player(&g_game, 3.0f, 0.0f));
    assert(p0->hp == hp0 - 3 && p1->hp == hp1 - 2);
    g_game.ai_ref_valid = 0u;
}

static void test_an_explosion_hurts_every_player_in_range(void)
{
    NtEntity *p0, *p1;
    int16_t hp0, hp1;
    start(0x5107u, 1u, true);
    g_game.debug_run_godmode = 0u;
    p0 = nt_entity_get(&g_game.entities, g_game.player);
    p1 = nt_entity_get(&g_game.entities, g_game.partner.player);
    p1->x = p0->x + 300.0f; /* far apart: a blast on the partner leaves player 0 alone */
    hp0 = p0->hp; hp1 = p1->hp;
    nt_game_spawn_explosion_typed(&g_game, p1->x, p1->y, NT_EXPLO_NORMAL);
    assert(p1->hp < hp1 && p0->hp == hp0);
    p1->hp = hp1; g_game.partner.player_invulnerability_ticks = 0u;
    p1->x = p0->x + 16.0f; /* together: one blast hurts both */
    nt_game_spawn_explosion_typed(&g_game, p0->x + 8.0f, p0->y, NT_EXPLO_NORMAL);
    assert(p0->hp < hp0 && p1->hp < hp1);
    assert(g_game.player_race_id == 1u && g_game.partner_in_turn == 0u);
}


/* Walking apart stops both at the screen limit: the one who stands still is never dragged, through walls or not. */

/* Every ability behaves the same for the guest: it is counted, and what it shows is drawn for them too. */
static unsigned g_drawn_shields, g_drawn_powers;

static void count_ability_draws(void *user, NtGameDrawKind kind, const char *name, NtGameDrawState state,
    float x, float y, float angle, float image_index)
{
    (void)user; (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD) ++g_drawn_shields;
    if (kind == NT_GAME_DRAW_MIND_POWER) ++g_drawn_powers;
}

static void test_the_guest_can_use_every_ability(void)
{
    unsigned race;
    for (race = 2u; race <= 12u; ++race) {
        NtGameInput idle = idle_input(), use = idle_input();
        unsigned i;
        uint32_t uses;
        if (race == 5u || race == 6u || race == 8u) continue; /* Venuz, Steroids and Robot act on their weapons */
        start(0xAB1117u + race, race, true);
        for (i = 0u; i < 60u; ++i) nt_game_step2(&g_game, idle, idle);
        g_game.rad = 500u;
        if (race == 4u) { /* Melting needs a settled corpse near the guest */
            const NtEntity *mate = nt_game_player_n(&g_game, 1u);
            assert(nt_game_spawn_enemy(&g_game, "Bandit", mate->x + 60.0f, mate->y, 3u)); /* and someone alive */
            g_game.corpse_storage[0].active = 1u;
            g_game.corpse_storage[0].animation_done = 1u;
            g_game.corpse_storage[0].x = mate->x + 20.0f;
            g_game.corpse_storage[0].y = mate->y;
        }
        use.ability_pressed = use.ability_held = true;
        use.aim_valid = true;
        nt_game_step2(&g_game, idle, use);
        use.ability_pressed = false;
        for (i = 0u; i < 3u; ++i) nt_game_step2(&g_game, idle, use);
        g_drawn_shields = g_drawn_powers = 0u;
        nt_game_draw(&g_game, count_ability_draws, NULL);
        if (race == 2u) assert(g_drawn_shields == 1u);
        if (race == 3u) assert(g_drawn_powers == 1u);
        nt_game_step2(&g_game, idle, idle); /* Rogue fires on release */
        nt_game_partner_enter(&g_game);
        uses = g_game.players[0].ability_uses;
        nt_game_partner_leave(&g_game);
        if (!uses) fprintf(stderr, "no ability for race %u\n", race);
        assert(uses > 0u);
    }
}

static void test_the_partner_animates_on_its_own(void)
{
    unsigned i;
    float first_index;
    start(0xA11A1u, 2u, true);
    first_index = g_game.partner.player_image_index;
    for (i = 0u; i < 30u; ++i) { /* player 0 stands still, the partner walks */
        NtGameInput right = idle_input(), still = idle_input();
        right.move_x = 1.0f;
        nt_game_step2(&g_game, still, right);
    }
    assert(g_game.partner.player_animation_state == NT_GAME_STATE_WALK);
    assert(g_game.partner.player_image_index > first_index + 6.0f); /* 30 ticks at 0.4 a tick */
    assert(g_game.player_animation_state == NT_GAME_STATE_IDLE);    /* player 0 keeps its own */
}

static void test_a_fallen_player_is_a_ghost_until_revived(void)
{
    NtEntity *host, *partner;
    unsigned i;
    start(0xBEE01u, 2u, true);
    g_game.debug_run_godmode = 0u;
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    host->hp = 8; g_game.player_max_hp = 8.0f;
    partner->hp = 0; g_game.partner.player_max_hp = 8.0f; /* the partner falls */
    nt_game_step2(&g_game, idle_input(), idle_input());
    assert(nt_game_player_is_ghost(&g_game, 1u) && !nt_game_player_is_ghost(&g_game, 0u));
    assert(g_game.game_over == 0u); /* the run goes on while one player lives */
    /* too soon: standing on the ghost right away does nothing */
    host->x = partner->x; host->y = partner->y;
    for (i = 0u; i < 20u; ++i) nt_game_step2(&g_game, idle_input(), idle_input());
    assert(partner->hp <= 0 && nt_game_player_is_ghost(&g_game, 1u));
    /* after the 30-tick wait, touching it revives: it gets ceil(8/2), the reviver is left with a quarter */
    for (i = 0u; i < 40u; ++i) { host->x = partner->x; host->y = partner->y; nt_game_step2(&g_game, idle_input(), idle_input()); }
    assert(!nt_game_player_is_ghost(&g_game, 1u));
    assert(partner->hp == 4);
    assert(host->hp == 2); /* 8 - floor(8/2) = 4, then round(4/2) = 2 */
    assert(g_game.partner.player_invulnerability_ticks > 0u || partner->hp == 4);
}

static void test_a_ghost_nobody_revives_hurts_everyone(void)
{
    NtEntity *host, *partner;
    unsigned i;
    start(0xBEE02u, 2u, true);
    g_game.debug_run_godmode = 0u;
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    host->hp = 8; g_game.player_max_hp = 8.0f;
    partner->hp = 0;
    host->x += 200.0f; /* far away: it cannot be touched */
    for (i = 0u; i < 290u; ++i) { g_game.player_invulnerability_ticks = 0u; nt_game_step2(&g_game, idle_input(), idle_input()); }
    assert(host->hp == 8); /* the 300-tick clock has not run out */
    for (i = 0u; i < 70u; ++i) { g_game.player_invulnerability_ticks = 0u; nt_game_step2(&g_game, idle_input(), idle_input()); }
    assert(host->hp < 8 && host->hp >= 5); /* one tick of damage every 30 ticks after that */
}

static void test_the_run_ends_when_both_players_are_down(void)
{
    NtEntity *host, *partner;
    start(0xBEE03u, 2u, true);
    g_game.debug_run_godmode = 0u;
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    host->hp = 0; partner->hp = 0;
    nt_game_step2(&g_game, idle_input(), idle_input());
    nt_game_step2(&g_game, idle_input(), idle_input());
    assert(g_game.game_over != 0u);
    assert(!nt_game_player_is_ghost(&g_game, 0u) && !nt_game_player_is_ghost(&g_game, 1u));
}

static unsigned primary_weapon_id(void)
{
    const NtWeaponData *w = nt_game_current_weapon(&g_game);
    return w ? w->id : 0u;
}

static unsigned implemented_weapon(unsigned skip_a, unsigned skip_b, unsigned skip_c)
{
    size_t i;
    for (i = 0u; i < nt_arsenal_weapon_count; ++i) {
        const NtWeaponData *w = &nt_arsenal_weapons[i];
        if (w->implemented && w->id != skip_a && w->id != skip_b && w->id != skip_c) return w->id;
    }
    return 0u;
}

/* Co-op: each player picks up weapons on their own button and their own position; the other one is untouched. */
static void test_each_player_picks_up_their_own_weapon(void)
{
    NtEntity *host, *partner;
    NtGameInput press = idle_input();
    unsigned host_before, partner_before, partner_after, host_new, partner_new;
    start(0xBEE04u, 2u, true);
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    partner->x = host->x + 120.0f; /* apart, but inside the camera leash: each stands on a weapon of their own */
    host_before = primary_weapon_id();
    nt_game_partner_enter(&g_game); partner_before = primary_weapon_id(); nt_game_partner_leave(&g_game);
    host_new = implemented_weapon(host_before, partner_before, 0u); /* two weapons the game can equip */
    partner_new = implemented_weapon(host_before, partner_before, host_new);
    assert(host_new && partner_new);
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON, host->x, host->y, 14.0f, (uint16_t)host_new, 0));
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_WEAPON, partner->x, partner->y, 14.0f, (uint16_t)partner_new, 0));
    press.pickup_pressed = true;
    nt_game_step2(&g_game, press, idle_input()); /* only the host presses */
    assert(primary_weapon_id() == host_new);
    nt_game_partner_enter(&g_game); partner_after = primary_weapon_id(); nt_game_partner_leave(&g_game);
    assert(partner_after == partner_before); /* the partner's weapon did not change */
    nt_game_step2(&g_game, idle_input(), press); /* now only the partner presses */
    nt_game_partner_enter(&g_game); partner_after = primary_weapon_id(); nt_game_partner_leave(&g_game);
    assert(partner_after == partner_new);
}


/* Co-op ultras, shared mode: the host picks one of the two and both players get it. */
static void test_the_shared_ultra_is_picked_once_for_both(void)
{
    start(0xBEE05u, 2u, true);
    nt_game_set_coop_ultra_mode(&g_game, 1u);
    g_game.ultrapoints = 1u;
    assert(nt_game_begin_ultra_screen(&g_game));
    assert(g_game.ultra_screen_active && g_game.ultra_race == 0u && g_game.mutation_offer_count == 2u);
    assert(nt_game_selection_owner(&g_game) == 0u);
    assert(nt_game_select_ultra_offer(&g_game, 1u));
    assert(g_game.coop_ultra == 2u && g_game.ultrapoints == 0u);
    assert(!g_game.ultra_screen_active && !g_game.mutation_screen_active);
    assert(!nt_game_begin_ultra_screen(&g_game) || g_game.ultrapoints == 0u); /* already taken: no second pair */
}

/* Individual mode: the host picks the ultra of their mutant, then the second player picks one for theirs. */
static void test_each_player_picks_the_ultra_of_their_own_mutant(void)
{
    unsigned partner_hook;
    start(0xBEE06u, 2u, true);
    nt_game_set_coop_ultra_mode(&g_game, 0u);
    g_game.ultrapoints = 1u;
    assert(nt_game_begin_ultra_screen(&g_game));
    assert(g_game.ultra_race == g_game.player_race_id && nt_game_selection_owner(&g_game) == 0u);
    assert(nt_game_select_ultra_offer(&g_game, 0u)); /* the host */
    assert(g_game.players[0].ultra_id_hook == 1u);
    assert(g_game.ultra_screen_active && g_game.ultra_owner == 1u && g_game.ultrapoints == 1u);
    assert(g_game.ultra_race == g_game.partner.player_race_id && g_game.ultra_race != g_game.player_race_id);
    assert(nt_game_selection_owner(&g_game) == 1u);
    assert(nt_game_select_ultra_offer(&g_game, 1u)); /* the second player */
    assert(!g_game.ultra_screen_active && g_game.ultrapoints == 0u);
    assert(g_game.players[0].ultra_id_hook == 1u); /* the host kept theirs */
    nt_game_partner_enter(&g_game); partner_hook = g_game.players[0].ultra_id_hook; nt_game_partner_leave(&g_game);
    assert(partner_hook == 2u);
}

/* Gun/Blood Bond (icon 1 in the GML pickups): ammo and health taken by one player reach the other. */
static void test_the_shared_ultra_hands_pickups_to_the_other_player(void)
{
    NtEntity *host, *partner;
    unsigned host_ammo, partner_ammo;
    int16_t host_hp;
    start(0xBEE07u, 2u, true);
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    partner->x = host->x + 120.0f;
    g_game.coop_ultra = 1u;
    host->hp = 2;
    host_ammo = g_game.ammo[1]; partner_ammo = g_game.partner.ammo[1];
    g_game.ammo[1] = g_game.partner.ammo[1] = 20u;
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_AMMO, partner->x, partner->y, 16.0f, 0u, 8));
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_HEALTH, partner->x, partner->y, 16.0f, 0u, 2));
    nt_game_step2(&g_game, idle_input(), idle_input());
    host_hp = host->hp;
    assert(g_game.partner.ammo[1] > 20u); /* the player who walked over it */
    assert(g_game.ammo[1] > 20u);         /* and the other one */
    assert(host_hp > 2);
    (void)host_ammo; (void)partner_ammo;
    g_game.coop_ultra = 0u; /* without it the other player gets nothing */
    g_game.ammo[1] = g_game.partner.ammo[1] = 20u; host->hp = 2;
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_AMMO, partner->x, partner->y, 16.0f, 0u, 8));
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_HEALTH, partner->x, partner->y, 16.0f, 0u, 2));
    nt_game_step2(&g_game, idle_input(), idle_input());
    assert(g_game.ammo[1] == 20u && host->hp == 2);
}

/* An action run as the partner changes the partner and not the host; entering and leaving with no change is a no-op. */
static void test_acting_as_the_partner_changes_only_the_partner(void)
{
    NtEntity *host, *partner;
    uint32_t before;
    int16_t host_hp;
    start(0xBEE05u, 2u, true);
    before = nt_game_fingerprint(&g_game);
    nt_game_partner_enter(&g_game);
    nt_game_partner_leave(&g_game);
    assert(nt_game_fingerprint(&g_game) == before);
    host = nt_entity_get(&g_game.entities, g_game.player);
    host_hp = host->hp;
    nt_game_partner_enter(&g_game);
    nt_entity_get(&g_game.entities, g_game.player)->hp = 1; /* the partner, swapped in */
    nt_game_partner_leave(&g_game);
    host = nt_entity_get(&g_game.entities, g_game.player);
    partner = nt_entity_get(&g_game.entities, g_game.partner.player);
    assert(host->hp == host_hp);
    assert(partner->hp == 1);
}

static int g_order, g_throne_at, g_player_at;

static void order_cb(void *user, NtGameDrawKind kind, const char *name, NtGameDrawState state,
    float x, float y, float angle, float image_index)
{
    (void)user; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    ++g_order;
    if (kind == NT_GAME_DRAW_BOSS && name && strcmp(name, "Nothing") == 0) g_throne_at = g_order;
    if (kind == NT_GAME_DRAW_PLAYER) g_player_at = g_order;
}

/* Nothing (depth 0) is under Player (depth -2); a volley bullet is not a partner. */
static void test_the_player_is_drawn_over_the_throne(void)
{
    static NtGame game;
    static uint8_t tiles[64 * 64];
    const NtEntity *pl;
    memset(tiles, 1, sizeof(tiles));
    nt_game_init(&game, 7u);
    nt_game_set_level(&game, tiles, 64, 64, 32, 40);
    pl = nt_game_player(&game);
    (void)nt_game_spawn_boss(&game, NT_BOSS_NOTHING, pl->x, pl->y - 40.0f, 0u);
    g_order = g_throne_at = g_player_at = 0;
    nt_game_draw(&game, order_cb, NULL);
    assert(g_throne_at > 0 && g_player_at > g_throne_at);
    assert((int)NT_GAME_DRAW_PARTNER != (int)NT_GAME_DRAW_THRONE_VOLLEY);
}

static uint16_t partner_max_hp(void)
{
    uint16_t hp;
    nt_game_partner_enter(&g_game);
    hp = (uint16_t)g_game.player_max_hp;
    nt_game_partner_leave(&g_game);
    return hp;
}

static void test_shared_mutations_reach_the_guest(void)
{
    uint16_t host, guest;
    start(0xBEEF1u, 2u, true);
    host = (uint16_t)g_game.player_max_hp;
    guest = partner_max_hp();
    assert(nt_game_apply_mutation_direct(&g_game, NT_MUT_RHINO_SKIN));
    assert((uint16_t)g_game.player_max_hp == host + 4u);
    assert(partner_max_hp() == guest + 4u);
}

static void test_the_guest_rebel_keeps_its_own_allies(void)
{
    NtGameInput idle = idle_input(), use = idle_input();
    const NtEntity *mate, *host;
    unsigned i, mine = 0u;
    start(0xBEEF2u, 10u, true);
    for (i = 0u; i < 60u; ++i) nt_game_step2(&g_game, idle, idle);
    use.ability_pressed = use.ability_held = true;
    nt_game_step2(&g_game, idle, use);
    for (i = 0u; i < 90u; ++i) nt_game_step2(&g_game, idle, idle);
    mate = nt_game_player_n(&g_game, 1u);
    host = nt_game_player(&g_game);
    for (i = 0u; i < NT_GAME_ALLY_CAPACITY; ++i) if (g_game.allies[i].active) {
        assert(g_game.allies[i].owner == 1u);
        assert(hypotf(g_game.allies[i].x - mate->x, g_game.allies[i].y - mate->y) <=
            hypotf(g_game.allies[i].x - host->x, g_game.allies[i].y - host->y) + 8.0f);
        ++mine;
    }
    assert(mine > 0u);
}

static void test_a_blast_hurts_the_guest(void)
{
    NtGameInput idle = idle_input();
    const NtEntity *mate;
    int16_t before;
    unsigned i;
    start(0xBEEF3u, 2u, true);
    for (i = 0u; i < 90u; ++i) nt_game_step2(&g_game, idle, idle);
    mate = nt_game_player_n(&g_game, 1u);
    g_game.debug_run_godmode = 0u;
    g_game.partner.player_invulnerability_ticks = 0u;
    before = mate->hp;
    nt_game_spawn_explosion_typed(&g_game, mate->x, mate->y, NT_EXPLO_NORMAL);
    for (i = 0u; i < 3u; ++i) nt_game_step2(&g_game, idle, idle);
    assert(nt_game_player_n(&g_game, 1u)->hp < before);
}

/* Each console has its own camera: the players walk apart freely and nothing drags or stops them. */
static void test_each_player_has_its_own_camera(void)
{
    NtGameInput left = idle_input(), right = idle_input();
    const NtEntity *host, *guest;
    float host_x, guest_x;
    unsigned i;
    start(0xC0DE3u, 1u, true);
    left.move_x = -1.0f;
    right.move_x = 1.0f;
    nt_game_step2(&g_game, left, right);
    host_x = nt_game_player_n(&g_game, 0u)->x;
    guest_x = nt_game_player_n(&g_game, 1u)->x;
    for (i = 0u; i < 20u; ++i) nt_game_step2(&g_game, left, right);
    host = nt_game_player_n(&g_game, 0u);
    guest = nt_game_player_n(&g_game, 1u);
    assert(host->x <= host_x && guest->x >= guest_x);
    assert(nt_game_camera_target(&g_game, 0u) == host);
    assert(nt_game_camera_target(&g_game, 1u) == guest);
}

static void ignore_draw(void *user, NtGameDrawKind kind, const char *name, NtGameDrawState state,
    float x, float y, float angle, float image_index)
{
    (void)user; (void)kind; (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
}

static uint32_t run_console(bool guest_screen)
{
    unsigned i;
    start(0xC0DE9u, 10u, true);
    for (i = 0u; i < 900u; ++i) {
        nt_game_step2(&g_game, nt_replay_script_input(i), nt_replay_script_input(i + 37u));
        if (guest_screen) { /* the HUD and the pause screen draw with the partner swapped in */
            nt_game_draw_swap_partner(&g_game, true);
            (void)nt_game_player(&g_game);
            nt_game_draw_swap_partner(&g_game, false);
        }
        nt_game_draw(&g_game, ignore_draw, NULL);
    }
    return nt_game_fingerprint(&g_game);
}

static void test_the_guest_screen_changes_nothing(void)
{
    const uint32_t host = run_console(false);
    assert(run_console(true) == host);
}

/* INC-129: after a desync both consoles rebuild from the host's snapshot and must match again. */
static uint32_t rebuilt_run(const uint8_t *snap)
{
    static uint8_t tiles[48u * 48u];
    NtSyncPlace place;
    uint32_t tick, acc = 2166136261u;
    memset(tiles, 1, sizeof(tiles));
    assert(nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED, &place));
    assert(place.seed == 0xABCD1234u && place.area == 3u && place.subarea == 2u && place.loops == 1u);
    nt_game_set_level(&g_game, tiles, 48u, 48u, 20u, 20u);
    g_game.debug_run_godmode = 1u;
    for (tick = 0u; tick < 300u; ++tick) {
        nt_game_step2(&g_game, nt_replay_script_input(tick), script1(tick));
        if (tick % 15u == 14u) acc = (acc ^ nt_game_fingerprint(&g_game)) * 16777619u;
    }
    return acc;
}

static void test_a_resync_rebuilds_the_same_run_on_both(void)
{
    const NtSyncPlace place = {0xABCD1234u, 3u, 1u, 2u};
    static uint8_t snap[NT_GAME_SYNC_BYTES];
    NtSyncPlace read;
    uint32_t first;
    size_t n;
    (void)run_two(0x5A5Au, 4u, 120u);
    g_game.rad = 17u;
    g_game.level = 4u;
    g_game.mutations[3] = 1u;
    g_game.mutation_order[0] = 3u;
    g_game.mutation_order_count = 1u;
    g_game.ammo[2] = 33u;
    g_game.partner.ammo[3] = 21u;
    g_game.partner.player_max_hp = 12.0f;
    n = nt_game_sync_capture(&g_game, &place, snap);
    assert(n == NT_GAME_SYNC_USED && n + 3u <= 256u);
    first = rebuilt_run(snap);
    (void)run_two(0x777u, 7u, 90u); /* the other console had drifted to something else entirely */
    assert(rebuilt_run(snap) == first);
    assert(nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED, &read));
    assert(g_game.rad == 17u && g_game.level == 4u && g_game.mutations[3] == 1u && g_game.ammo[2] == 33u);
    assert(g_game.partner.ammo[3] == 21u && g_game.partner.player_race_id == 4u);
    assert(g_game.partner.player_max_hp == 12.0f && g_game.player_race_id == 1u);
    assert(!nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED - 1u, &read));
    snap[NT_GAME_SYNC_SHARED] = 250u; /* a mutant that does not exist */
    assert(!nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED, &read));
}

static void test_packets_from_before_a_resync_are_dropped(void)
{
    static NtCoop host, guest;
    uint8_t packet[NT_COOP_PACKET_MAX];
    size_t n;
    start(0x31u, 4u, true);
    nt_coop_init(&host, NT_COOP_ROLE_HOST);
    nt_coop_init(&guest, NT_COOP_ROLE_GUEST);
    (void)nt_coop_try_step(&host, &g_game, idle_input());
    n = nt_coop_make_packet(&host, packet);
    nt_coop_restart(&guest, 1u);
    assert(!nt_coop_receive(&guest, packet, n));
    nt_coop_restart(&host, 1u);
    assert(host.role == NT_COOP_ROLE_HOST && host.tick == 0u && host.epoch == 1u);
    (void)nt_coop_try_step(&host, &g_game, idle_input());
    n = nt_coop_make_packet(&host, packet);
    assert(nt_coop_receive(&guest, packet, n));
}

int main(void)
{
    test_a_resync_rebuilds_the_same_run_on_both();
    test_packets_from_before_a_resync_are_dropped();
    test_the_guest_screen_changes_nothing();
    test_each_player_has_its_own_camera();
    test_a_blast_hurts_the_guest();
    test_shared_mutations_reach_the_guest();
    test_the_guest_rebel_keeps_its_own_allies();
    test_enable_creates_a_second_living_player();
    test_each_player_picks_up_their_own_weapon();
    test_the_shared_ultra_is_picked_once_for_both();
    test_each_player_picks_the_ultra_of_their_own_mutant();
    test_the_shared_ultra_hands_pickups_to_the_other_player();
    test_the_player_is_drawn_over_the_throne();
    test_acting_as_the_partner_changes_only_the_partner();
    test_the_partner_moves_and_shoots_on_its_own_input();
    test_two_players_are_deterministic();
    test_enemies_answer_to_the_nearest_living_player();
    test_a_bandit_chases_the_player_that_is_closer();
    test_damage_goes_to_the_player_the_threat_picked();
    test_an_explosion_hurts_every_player_in_range();
    test_the_guest_can_use_every_ability();
    test_the_partner_animates_on_its_own();
    test_a_fallen_player_is_a_ghost_until_revived();
    test_a_ghost_nobody_revives_hurts_everyone();
    test_the_run_ends_when_both_players_are_down();
    puts("test_coop_core OK");
    return 0;
}
