#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "nt_gameplay.h"
#include "nt_levelgen.h"

/* Revision 1 regressions: enemy behaviour transcribed from the object GML. */
#define ROOM 24u

static NtGame g_game;
static uint8_t g_tiles[ROOM * ROOM];

static const NtEntity *start_room(uint32_t seed)
{
    unsigned i;
    memset(g_tiles, NT_TILE_FLOOR, sizeof(g_tiles));
    for (i = 0; i < ROOM; ++i) {
        g_tiles[i] = NT_TILE_WALL;
        g_tiles[(ROOM - 1u) * ROOM + i] = NT_TILE_WALL;
        g_tiles[i * ROOM] = NT_TILE_WALL;
        g_tiles[i * ROOM + ROOM - 1u] = NT_TILE_WALL;
    }
    nt_game_init(&g_game, seed);
    nt_game_set_level(&g_game, g_tiles, ROOM, ROOM, 6u, 12u);
    return nt_game_player(&g_game);
}

static NtGameEnemy *spawn_at(const char *name, float range)
{
    const NtEntity *player = nt_game_player(&g_game);
    size_t i;
    assert(player);
    assert(nt_game_spawn_enemy(&g_game, name, player->x + range, player->y, 0x1234u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (g_game.enemy_used[i] && g_game.enemy_storage[i].source &&
            strcmp(g_game.enemy_storage[i].source->name, name) == 0)
            return &g_game.enemy_storage[i];
    assert(0);
    return NULL;
}

/* Run one decision with the enemy pinned at `range` px from the player. */
static void decide(NtGameEnemy *enemy, float range)
{
    NtGameInput input;
    const NtEntity *player = nt_game_player(&g_game);
    NtEntity *body = nt_entity_get(&g_game.entities, enemy->entity);
    memset(&input, 0, sizeof(input));
    assert(player && body);
    body->x = player->x + range;
    body->y = player->y;
    body->vx = body->vy = 0.0f;
    ((NtEntity *)player)->hp = 100; /* many decisions: keep the target alive */
    enemy->alarm2_ticks = 0u;
    enemy->alarm_ticks = 1u;
    nt_game_step(&g_game, input);
}

/* C01: each chaser has its own Alarm_1.gml cadence. */
static void test_chaser_cadence(void)
{
    static const char *const freaks[3] = { "Freak", "RhinoFreak", "ExploFreak" };
    unsigned i;
    for (i = 0; i < 3u; ++i) {
        NtGameEnemy *enemy;
        start_room(100u + i);
        enemy = spawn_at(freaks[i], 120.0f);
        decide(enemy, 120.0f);
        assert(enemy->alarm_ticks >= 6u && enemy->alarm_ticks <= 11u);
    }
    {
        NtGameEnemy *rat;
        start_room(110u);
        rat = spawn_at("Rat", 120.0f);
        decide(rat, 120.0f);
        /* alarm[1] = walk = 40 + random(10); one walk tick already spent */
        assert(rat->alarm_ticks >= 40u && rat->alarm_ticks <= 50u);
        assert(rat->walk_ticks + 1u == rat->alarm_ticks);
    }
}

/* C02: Exploder/Other_10.gml keeps speed 3 every tick. */
static void test_exploder_never_stops(void)
{
    NtGameInput input;
    NtGameEnemy *enemy;
    unsigned t;
    memset(&input, 0, sizeof(input));
    start_room(200u);
    enemy = spawn_at("Exploder", 180.0f);
    enemy->alarm_ticks = 1000u;
    for (t = 0; t < 20u; ++t) {
        const NtEntity *body;
        nt_game_step(&g_game, input);
        body = nt_entity_get(&g_game.entities, enemy->entity);
        assert(body && hypotf(body->vx, body->vy) > 2.0f);
    }
}

/* C04: LaserCrystal/Alarm_1.gml attacks only between 64 and 160 px. */
static void test_laser_crystal_range(void)
{
    NtGameEnemy *enemy;
    unsigned t;
    start_room(300u);
    enemy = spawn_at("LaserCrystal", 200.0f);
    for (t = 0; t < 20u; ++t) { decide(enemy, 200.0f); assert(enemy->ammo == 0u); }
    for (t = 0; t < 20u; ++t) { decide(enemy, 40.0f); assert(enemy->ammo == 0u); }
    decide(enemy, 100.0f);
    assert(enemy->ammo == 4u);
}

/* C05: SnowTank/Alarm_1.gml attacks with random(6) < 1. */
static void test_snow_tank_chance(void)
{
    NtGameEnemy *enemy;
    unsigned t, attacks = 0u;
    start_room(400u);
    enemy = spawn_at("SnowTank", 150.0f);
    for (t = 0; t < 120u; ++t) {
        enemy->ammo = 0u;
        enemy->fire_ticks = 0u;
        decide(enemy, 150.0f);
        if (enemy->ammo == 16u) ++attacks;
    }
    assert(attacks > 5u && attacks < 45u);
}

/* C07: Guardian/Alarm_1.gml + Other_7.gml reappear around the player. */
static void test_guardian_disappears_near_player(void)
{
    NtGameInput input;
    NtGameEnemy *enemy;
    const NtEntity *player, *body;
    unsigned t;
    memset(&input, 0, sizeof(input));
    start_room(500u);
    enemy = spawn_at("Guardian", 80.0f);
    for (t = 0; t < 100u && enemy->rage != 1u; ++t) {
        enemy->aiming = 0u;
        decide(enemy, 80.0f);
    }
    assert(enemy->rage == 1u);
    for (t = 0; t < 40u && enemy->rage == 1u; ++t) nt_game_step(&g_game, input);
    assert(enemy->rage == 2u);
    player = nt_game_player(&g_game);
    body = nt_entity_get(&g_game.entities, enemy->entity);
    assert(player && body);
    assert(hypotf(body->x - player->x, body->y - player->y) <= 190.0f);
    assert(enemy->melee_damage == 0.0f);
}

/* C08: ExploGuardian/Alarm_1.gml charges whenever within 90 px. */
static void test_explo_guardian_always_charges_close(void)
{
    uint32_t seed;
    for (seed = 0u; seed < 8u; ++seed) {
        NtGameEnemy *enemy;
        start_room(600u + seed);
        enemy = spawn_at("ExploGuardian", 60.0f);
        decide(enemy, 60.0f);
        assert(enemy->rage == 1u);
    }
}

/* C09/C13: a visible Raven stays on the ground; no Corpse means no revive. */
static void test_raven_and_necromancer(void)
{
    NtGameEnemy *enemy;
    unsigned t;
    size_t i;
    start_room(700u);
    enemy = spawn_at("Raven", 100.0f);
    for (t = 0; t < 100u; ++t) {
        decide(enemy, 100.0f);
        assert(enemy->flight_phase == 0u);
    }
    start_room(701u);
    enemy = spawn_at("Necromancer", 100.0f);
    for (t = 0; t < 100u; ++t) {
        decide(enemy, 100.0f);
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
            assert(!(g_game.decor_storage[i].bullet_hit == 7u &&
                g_game.decor_storage[i].life_frames));
    }
}

/* C12: Barrel/Destroy_0.gml leaves four GroundFlame. */
static void test_barrel_leaves_ground_flames(void)
{
    const NtEntity *player = start_room(800u);
    unsigned flames = 0u;
    size_t i;
    NtGameEnemy *barrel;
    assert(player);
    assert(nt_game_debug_cell_start(&g_game, "Barrel", 800u));
    barrel = &g_game.enemy_storage[0];
    assert(nt_game_damage_enemy(&g_game, barrel->entity, 999.0f, 0.0f, 0.0f));
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
        if (g_game.decor_storage[i].bullet_hit == 36u && g_game.decor_storage[i].life_frames)
            ++flames;
    assert(flames == 4u);
}

/* D2: SuperFireBaller/Alarm_1.gml shoots unless random(5) >= 4. */
static void test_super_fireballer_rate(void)
{
    NtGameEnemy *enemy;
    unsigned t, volleys = 0u;
    start_room(900u);
    enemy = spawn_at("SuperFireBaller", 140.0f);
    for (t = 0; t < 100u; ++t) {
        enemy->fire_ticks = 0u;
        decide(enemy, 140.0f);
        if (enemy->alarm_ticks == 8u) ++volleys;
    }
    assert(volleys > 60u && volleys < 95u);
}

/* I03: FastRat/Create_0.gml alarm[3] = 900. */
static void test_fast_rat_expires(void)
{
    NtGameEnemy *rat;
    start_room(1000u);
    rat = spawn_at("FastRat", 150.0f);
    assert(rat->life_ticks == 900u);
    rat->life_ticks = 1u;
    decide(rat, 150.0f);
    assert(nt_game_live_enemies(&g_game) == 0u);
}

/* I04: FrogEgg/Create_0.gml alarm[1] = 120. */
static void test_frog_egg_hatch_time(void)
{
    NtGameEnemy *egg;
    start_room(1100u);
    egg = spawn_at("FrogEgg", 150.0f);
    assert(egg->alarm_ticks == 120u);
}

/* I09: Gator/Alarm_1.gml shoots only between 48 and 128 px. */
static void test_gator_range(void)
{
    NtGameEnemy *gator;
    unsigned t, shots = 0u;
    start_room(1200u);
    g_game.level_hard = 0u; /* keep Gator from being replaced by BuffGator */
    gator = spawn_at("Gator", 180.0f);
    for (t = 0; t < 40u; ++t) { decide(gator, 180.0f); assert(gator->fire_ticks == 0u); }
    for (t = 0; t < 60u; ++t) {
        gator->fire_ticks = 0u;
        decide(gator, 90.0f);
        if (gator->fire_ticks) ++shots;
    }
    assert(shots > 5u && shots < 40u);
}

/* I11: IDPD do nothing hostile until freeze > 40. */
static void test_grunt_freeze_gate(void)
{
    NtGameEnemy *grunt;
    unsigned t;
    size_t i;
    start_room(1300u);
    grunt = spawn_at("Grunt", 100.0f);
    for (t = 0; t < 30u; ++t) {
        grunt->freeze = 0u;
        decide(grunt, 100.0f);
        assert(grunt->roll_ticks == 0u);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            assert(!(g_game.projectile_used[i] && g_game.projectile_storage[i].hostile == 9u));
    }
}

/* I05/I06: SnowMan drops 6 rads; a RadMaggot dies on contact. */
static void test_snowman_rads_and_rad_maggot(void)
{
    NtGameEnemy *enemy;
    NtGameInput input;
    unsigned rads = 0u;
    size_t i;
    memset(&input, 0, sizeof(input));
    start_room(1400u);
    enemy = spawn_at("SnowMan", 150.0f);
    assert(nt_game_damage_enemy(&g_game, enemy->entity, 999.0f, 0.0f, 0.0f));
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i)
        if (g_game.rad_used[i]) ++rads;
    assert(rads > 0u);
    start_room(1401u);
    (void)spawn_at("RadMaggot", 0.0f);
    nt_game_step(&g_game, input);
    nt_game_step(&g_game, input);
    assert(nt_game_live_enemies(&g_game) == 0u);
}

/* Heading fix: SnowTank/Alarm_1.gml "direction = x" turns a moving tank. */
static void test_new_direction_turns_velocity(void)
{
    NtGameEnemy *tank;
    NtEntity *body;
    const NtEntity *player;
    NtGameInput input;
    memset(&input, 0, sizeof(input));
    start_room(1500u);
    tank = spawn_at("SnowTank", 150.0f);
    player = nt_game_player(&g_game);
    body = nt_entity_get(&g_game.entities, tank->entity);
    assert(player && body);
    body->x = player->x + 150.0f;
    body->y = player->y;
    body->vx = -1.0f; /* heading straight at the player */
    body->vy = 0.0f;
    tank->ammo = 0u;
    tank->alarm_ticks = 1u;
    nt_game_step(&g_game, input);
    assert(fabsf(body->vy) > 0.5f); /* turned 70..110 degrees */
}

/* M01: MeleeFake wakes at 64 px, not 80. */
static void test_ambush_wake_range(void)
{
    NtGameEnemy *bandit;
    NtGameInput input;
    memset(&input, 0, sizeof(input));
    start_room(1600u);
    (void)spawn_at("Bandit", 190.0f); /* so it is not the last enemy */
    bandit = spawn_at("MeleeBandit", 72.0f);
    bandit->rage = 2u;
    nt_game_step(&g_game, input);
    assert(bandit->rage == 2u);
}

/* M02: Scorpion/Alarm_1.gml walks 40 ticks when the player is closer than 64 px. */
static void test_scorpion_repositions(void)
{
    NtGameEnemy *scorpion;
    start_room(1700u);
    scorpion = spawn_at("Scorpion", 50.0f);
    decide(scorpion, 50.0f);
    assert(scorpion->walk_ticks >= 38u);
}

/* M03: a walking Turtle always spins (Turtle/Other_10.gml). */
static void test_turtle_walk_is_spin(void)
{
    NtGameEnemy *turtle;
    unsigned t;
    start_room(1800u);
    turtle = spawn_at("Turtle", 150.0f);
    for (t = 0; t < 30u; ++t) {
        turtle->walk_ticks = 0u;
        decide(turtle, 150.0f);
        assert((turtle->walk_ticks > 0u) == (turtle->melee_damage > 0.0f));
    }
}

/* M04: death debris. */
static void test_raven_drops_feathers(void)
{
    NtGameEnemy *raven;
    unsigned feathers = 0u;
    size_t i;
    start_room(1900u);
    raven = spawn_at("Raven", 150.0f);
    assert(nt_game_damage_enemy(&g_game, raven->entity, 999.0f, 0.0f, 0.0f));
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
        if (g_game.decor_storage[i].life_frames && g_game.decor_storage[i].bullet_hit == 40u)
            ++feathers;
    assert(feathers >= 6u && feathers <= 10u);
}

/* Shielder/Destroy_0.gml: an active shield dissolves when its owner dies. */
static void test_shield_dissolves(void)
{
    NtGameEnemy *shielder;
    unsigned ends = 0u;
    size_t i;
    start_room(2000u);
    shielder = spawn_at("Shielder", 150.0f);
    shielder->rage = 1u;
    assert(nt_game_damage_enemy(&g_game, shielder->entity, 999.0f, 0.0f, 0.0f));
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
        if (g_game.decor_storage[i].life_frames && g_game.decor_storage[i].bullet_hit == 43u)
            ++ends;
    assert(ends == 1u);
}

/* scrPopulate.gml:226-237: a Bandit camps on each chest. */
static void test_bandits_guard_chests(void)
{
    static uint8_t flags[ROOM * ROOM];
    unsigned chests = 0u;
    size_t i, e;
    start_room(2100u);
    memset(flags, NT_CANDIDATE_CHEST, sizeof(flags));
    (void)nt_game_spawn_level_chests(&g_game, flags, ROOM * ROOM, 1u, 1u, 3u, 0u, 0x21u);
    memset(flags, NT_CANDIDATE_ENEMY, sizeof(flags));
    assert(nt_game_spawn_area_population(&g_game, flags, ROOM * ROOM, ROOM, 1, 1u, 3u, 0u, 0x22u));
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        const NtGamePickup *chest = &g_game.pickup_storage[i];
        bool guarded = false;
        if (!g_game.pickup_used[i] || (chest->type != NT_PICKUP_WEAPON_CHEST &&
            chest->type != NT_PICKUP_AMMO_CHEST && chest->type != NT_PICKUP_AMMO_CHEST_MYSTERY))
            continue;
        ++chests;
        for (e = 0; e < NT_GAME_ENEMY_CAPACITY; ++e) {
            const NtEntity *body;
            if (!g_game.enemy_used[e] || !g_game.enemy_storage[e].source ||
                strcmp(g_game.enemy_storage[e].source->name, "Bandit") != 0) continue;
            body = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[e].entity);
            if (body && fabsf(body->x - chest->x) < 1.0f && fabsf(body->y - chest->y) < 1.0f)
                guarded = true;
        }
        assert(guarded);
    }
    assert(chests > 0u);
}

/* scrAreaGetMapName.gml: only the Vault is "???". */
static void test_area_map_names(void)
{
    static const struct { int area; unsigned sub, loops; const char *name; } cases[] = {
        { 1, 2u, 0u, "1-2" }, { 101, 1u, 0u, "1-?" }, { 103, 1u, 0u, "3-?" },
        { 100, 1u, 0u, "???" }, { 106, 2u, 0u, "HQ2" }, { 107, 1u, 0u, "$$$" },
        { 5, 3u, 1u, "5-3 L1" } };
    char name[16];
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        nt_area_map_name(cases[i].area, cases[i].sub, cases[i].loops, name, sizeof(name));
        assert(strcmp(name, cases[i].name) == 0);
    }
}

/* Bandit/Draw_0.gml:7: a bubble only in the Oasis. */
static unsigned g_bubbles;
static void count_bubbles(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    (void)user; (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_PLAYER_BUBBLE) ++g_bubbles;
}

static void test_underwater_bubbles(void)
{
    start_room(2200u);
    (void)spawn_at("Bandit", 60.0f);
    g_bubbles = 0u;
    nt_game_draw(&g_game, count_bubbles, NULL);
    assert(g_bubbles == 0u);
    nt_game_set_area_id(&g_game, 101);
    nt_game_draw(&g_game, count_bubbles, NULL);
    assert(g_bubbles >= 1u);
}

/* A lone 16 px block: an enemy overlapping it rejected every step and only flipped. */
static bool pillar_walkable(void *user, int sx, int sy)
{
    (void)user;
    return sx >= 2 && sy >= 2 && sx < (int)ROOM * 2 - 2 && sy < (int)ROOM * 2 - 2 &&
        !(sx == 24 && sy == 24);
}

static bool pillar_wall(void *user, int sx, int sy) { return !pillar_walkable(user, sx, sy); }

static void test_enemy_leaves_lone_block(void)
{
    static const char *const names[] = { "Salamander", "Rat", "Bandit", "Scorpion" };
    size_t n;
    for (n = 0; n < sizeof(names) / sizeof(names[0]); ++n) {
        NtGameEnemy *enemy;
        NtEntity *ent;
        NtGameInput input;
        unsigned tick;
        int sx, sy;
        start_room(2300u + (uint32_t)n);
        nt_game_set_world_callbacks(&g_game, NULL, pillar_walkable, pillar_wall, NULL);
        enemy = spawn_at(names[n], 60.0f);
        ent = nt_entity_get(&g_game.entities, enemy->entity);
        assert(ent);
        ent->x = 392.0f + 6.0f; /* centre of the block is 392 */
        ent->y = 392.0f;
        memset(&input, 0, sizeof(input));
        for (tick = 0; tick < 3u; ++tick) nt_game_step(&g_game, input); /* at once, even idle */
        ent = nt_entity_get(&g_game.entities, enemy->entity);
        assert(ent);
        for (sy = (int)floorf((ent->y - enemy->mask_top) / 16.0f);
             sy <= (int)floorf((ent->y + enemy->mask_bottom) / 16.0f); ++sy)
            for (sx = (int)floorf((ent->x - enemy->mask_left) / 16.0f);
                 sx <= (int)floorf((ent->x + enemy->mask_right) / 16.0f); ++sx)
                assert(pillar_walkable(NULL, sx, sy));
    }
}

int main(void)
{
    test_chaser_cadence();
    test_exploder_never_stops();
    test_laser_crystal_range();
    test_snow_tank_chance();
    test_guardian_disappears_near_player();
    test_explo_guardian_always_charges_close();
    test_raven_and_necromancer();
    test_barrel_leaves_ground_flames();
    test_super_fireballer_rate();
    test_fast_rat_expires();
    test_frog_egg_hatch_time();
    test_gator_range();
    test_grunt_freeze_gate();
    test_snowman_rads_and_rad_maggot();
    test_new_direction_turns_velocity();
    test_ambush_wake_range();
    test_scorpion_repositions();
    test_turtle_walk_is_spin();
    test_raven_drops_feathers();
    test_shield_dissolves();
    test_bandits_guard_chests();
    test_area_map_names();
    test_underwater_bubbles();
    test_enemy_leaves_lone_block();
    return 0;
}
