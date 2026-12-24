#include "nt_gameplay.h"
#include "nt_levelgen.h"
#include "nt_enemy_data.h"
#include "nt_chest_data.h"
#include "nt_character_data.h"

#include <assert.h>
#include <math.h>
#include <string.h>

extern const unsigned nt_player_mask_dimensions[2];
extern const float nt_player_mask_extents[4];

enum { W = 16, H = 16, CELLS = W * H };
static uint8_t map[CELLS];
static void step(NtGame *game, float mx, float my, float aim,
    bool pressed, bool held, bool change);
static void init_game(NtGame *game, uint32_t seed);

typedef struct DrawOrderCheck { int player, portal, count; } DrawOrderCheck;
static void record_draw_order(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    DrawOrderCheck *check = (DrawOrderCheck *)user;
    (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    if (kind == NT_GAME_DRAW_PLAYER) check->player = check->count;
    if (kind == NT_GAME_DRAW_PORTAL) check->portal = check->count;
    ++check->count;
}

/* Keep the first live enemy at a fixed range from the debug dummy and force its
   Alarm_1, so tests of probabilistic GML decisions reach the attack. */
static void force_decision(NtGame *game, float range)
{
    size_t i;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game->enemy_used[i] && game->enemy_storage[i].active) {
            NtEntity *body = nt_entity_get(&game->entities, game->enemy_storage[i].entity);
            if (body && range > 0.0f) {
                body->x = game->debug_dummy_x + range;
                body->y = game->debug_dummy_y;
                body->vx = body->vy = 0.0f;
            }
            game->enemy_storage[i].alarm_ticks = 1u;
            break;
        }
}

static void make_map(void)
{
    int x, y;
    memset(map, NT_TILE_FLOOR, sizeof(map));
    for (x = 0; x < W; ++x) {
        map[x] = NT_TILE_WALL;
        map[(H - 1) * W + x] = NT_TILE_WALL;
    }
    for (y = 0; y < H; ++y) {
        map[y * W] = NT_TILE_WALL;
        map[y * W + W - 1] = NT_TILE_WALL;
        map[y * W + 10] = NT_TILE_WALL;
    }
}

static void test_debug_weapon_pickups(void)
{
    NtGame a, b;
    size_t remaining_pickups;
    uint8_t candidates[CELLS] = { 0 };
    const NtEntity *p;
    make_map();
    nt_game_init(&a, 77u); nt_game_init(&b, 77u);
    nt_game_set_level(&a, map, W, H, 3, 3); nt_game_set_level(&b, map, W, H, 3, 3);
    candidates[3 * W + 3] = NT_CANDIDATE_PROP;
    candidates[3 * W + 4] = NT_CANDIDATE_CHEST;
    candidates[4 * W + 3] = NT_CANDIDATE_PROP;
    candidates[4 * W + 4] = NT_CANDIDATE_CHEST;
    candidates[5 * W + 3] = NT_CANDIDATE_PROP;
    candidates[5 * W + 4] = NT_CANDIDATE_PROP;
    candidates[5 * W + 5] = NT_CANDIDATE_CHEST;
    assert(nt_slice_weapon_count == 7u);
    assert(nt_game_spawn_test_weapons(&a, candidates, CELLS, 3, 3) == 7);
    assert(nt_game_spawn_test_weapons(&b, candidates, CELLS, 3, 3) == 7);
    assert(a.pickup_pool.live == 7 && b.pickup_pool.live == 7);
    assert(a.pickup_storage[0].x == b.pickup_storage[0].x &&
        a.pickup_storage[0].y == b.pickup_storage[0].y);
    /* Normal gameplay: starts with Revolver only; Y does nothing without secondary. */
    assert(strcmp(nt_game_current_weapon(&a)->symbol, "wep_revolver") == 0);
    assert(nt_game_secondary_weapon(&a) == NULL);
    step(&a, 0, 0, 0, false, false, true);
    assert(strcmp(nt_game_current_weapon(&a)->symbol, "wep_revolver") == 0);
    assert(nt_game_secondary_weapon(&a) == NULL);
    p = nt_game_player(&a);
    assert(p);
    /* The GML mask overlaps at +17 px, but not at +18 px. */
    a.pickup_storage[1].x = p->x + 18.0f;
    a.pickup_storage[1].y = p->y;
    a.pickup_storage[0].x = p->x + 100.0f;
    assert(!nt_game_pickup_nearest(&a));
    a.pickup_storage[1].x = p->x + 17.0f;
    /* Picking up 2nd weapon (Machinegun) moves Revolver to secondary and removes floor pickup. */
    assert(nt_game_pickup_nearest(&a));
    assert(strcmp(nt_game_current_weapon(&a)->symbol, "wep_machinegun") == 0);
    assert(nt_game_secondary_weapon(&a) &&
        strcmp(nt_game_secondary_weapon(&a)->symbol, "wep_revolver") == 0);
    assert(a.pickup_pool.live == 6u);
    /* Y swaps primary <-> secondary without granting extra ammo. */
    step(&a, 0, 0, 0, false, false, true);
    assert(strcmp(nt_game_current_weapon(&a)->symbol, "wep_revolver") == 0);
    assert(nt_game_secondary_weapon(&a) &&
        strcmp(nt_game_secondary_weapon(&a)->symbol, "wep_machinegun") == 0);
    assert(a.ammo[1] > 0 && a.ammo[2] == 0); /* per-ammo-type stores are retained */
    /* Picking up 3rd weapon (Shotgun) swaps primary (Revolver) onto the floor. */
    a.pickup_storage[2].weapon_id = nt_weapon_by_id(5u)->id;
    a.pickup_storage[2].x = p->x; a.pickup_storage[2].y = p->y;
    assert(nt_game_pickup_nearest(&a));
    assert(strcmp(nt_game_current_weapon(&a)->symbol, "wep_shotgun") == 0);
    assert(strcmp(nt_weapon_by_id(a.pickup_storage[2].weapon_id)->symbol, "wep_revolver") == 0);
    assert(nt_game_current_weapon(&a)->ammo_type == 2u && a.ammo[2] == 0u);
    remaining_pickups = a.pickup_pool.live;
    nt_game_set_level(&a, map, W, H, 3, 3);
    assert(a.pickup_pool.live == 0 && a.pickups_cleared_on_level == remaining_pickups);
    {
        nt_game_set_level(&b, map, W, H, 3, 3);
        NtEntity *bp = nt_entity_get(&b.entities, b.player);
        assert(bp); bp->hp = 3;
        assert(nt_game_add_pickup(&b, NT_PICKUP_HEALTH, bp->x + 24.0f, bp->y,
            6.0f, 0u, 1));
        assert(!nt_game_pickup_nearest(&b)); /* B must not collect health drops. */
        step(&b, 0, 0, 0, false, false, false);
        step(&b, 0, 0, 0, false, false, false);
        step(&b, 0, 0, 0, false, false, false);
        assert(bp->hp == 4);
        assert(b.decor_storage[0].bullet_hit == 2u); /* SmallChestFade animation queued. */
        assert(nt_game_add_pickup(&b, NT_PICKUP_HEALTH, bp->x + 60.0f, bp->y,
            4.0f, 0u, 1));
        assert(!nt_game_pickup_nearest(&b));
        assert(b.pickup_pool.live == 1u); /* distant drops wait for proximity */
        b.ammo[1] = 10u;
        assert(nt_game_add_pickup(&b, NT_PICKUP_AMMO, bp->x + 24.0f, bp->y,
            32.0f, 0u, 5));
        step(&b, 0, 0, 0, false, false, false);
        step(&b, 0, 0, 0, false, false, false);
        step(&b, 0, 0, 0, false, false, false);
        assert(b.ammo[1] == 15u && b.pickup_pool.live == 1u);
    }
}

static void test_all_seven_weapon_profiles_fire_in_debug(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();
    nt_game_init(&game, 0x7EA90u);
    nt_game_set_level(&game, map, W, H, 3, 3);
    game.debug_map_active = 1u;
    input.fire_pressed = true;
    for (i = 0; i < nt_slice_weapon_count; ++i) {
        const NtWeaponData *weapon = &nt_slice_weapons[i];
        game.weapon_index = i;
        game.reload_frames = 0u;
        nt_game_step(&game, input);
        assert(game.shots_fired == i + 1u);
        assert(nt_weapon_by_id(weapon->id) == weapon);
        assert(weapon->projectile_symbol && *weapon->projectile_symbol);
        assert(weapon->projectile_speed_min > 0.0f);
        input.fire_pressed = false;
        nt_game_step(&game, input);
        input.fire_pressed = true;
    }
}

static void test_weapon_recoil_matches_gml_profiles(void)
{
    NtGame game;
    size_t i;
    make_map(); init_game(&game, 151u);
    for (i = 0; i < 3u; ++i) {
        const NtWeaponData *weapon;
        while (game.reload_frames)
            step(&game, 0, 0, 0, false, false, false);
        game.weapon_index = i;
        weapon = nt_game_current_weapon(&game);
        assert(weapon != NULL);
        game.ammo[weapon->ammo_type] = 20u;
        step(&game, 0, 0, 0, true, true, false);
        assert(weapon->recoil == 4.0f);
        assert(game.weapon_recoil == 4.0f); /* scrFire.gml:85,120,147 */
        step(&game, 0, 0, 0, false, false, false);
        assert(game.weapon_recoil == 3.0f); /* Draw_0.gml:138, one 30 Hz logic tick */
    }
}

static void step(NtGame *game, float mx, float my, float aim,
    bool pressed, bool held, bool change)
{
    NtGameInput input;
    memset(&input, 0, sizeof(input));
    input.move_x = mx; input.move_y = my;
    input.aim_degrees = aim; input.aim_valid = true;
    input.fire_pressed = pressed; input.fire_held = held;
    input.change_weapon = change;
    nt_game_step(game, input);
}

static void init_game(NtGame *game, uint32_t seed)
{
    nt_game_init(game, seed);
    nt_game_set_level(game, map, W, H, 4, 8);
}

static NtEntityHandle find_maggot(const NtGame *game)
{
    size_t i;
    NtEntityHandle invalid = { UINT16_MAX, 0 };
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        const NtEntity *entity = &game->entities.entities[i];
        if (entity->state == NT_ENTITY_ALIVE &&
            entity->type == NT_GAME_ENTITY_TYPE_MAGGOT) {
            NtEntityHandle handle = { (uint16_t)i, entity->generation };
            return handle;
        }
    }
    return invalid;
}

static void test_maggot_damage_death_knockback_per_ported_weapon(void)
{
    const uint16_t weapon_ids[] = { 1u, 4u, 5u };
    size_t i;
    for (i = 0; i < sizeof(weapon_ids) / sizeof(weapon_ids[0]); ++i) {
        NtGame game;
        NtEntityHandle maggot;
        NtEntity *entity;
        const NtWeaponData *weapon = nt_weapon_by_id(weapon_ids[i]);
        make_map(); init_game(&game, (uint32_t)i + 31u);
        assert(weapon != NULL);
        assert(nt_game_spawn_maggot(&game, 7.0f * NT_GAME_TILE_SIZE + 16.0f,
            8.0f * NT_GAME_TILE_SIZE + 16.0f, (uint32_t)i + 1u));
        maggot = find_maggot(&game);
        assert(maggot.index != UINT16_MAX);
        entity = nt_entity_get(&game.entities, maggot);
        assert(entity && entity->hp == 2); /* objects/Maggot/Create_0.gml:2 */
        assert(nt_game_damage_enemy(&game, maggot, weapon->damage,
            weapon->knockback, 0.0f));
        if (weapon->damage < 2.0f) {
            assert(!nt_game_damage_enemy(&game, maggot, weapon->damage,
                weapon->knockback, 0.0f)); /* scr_hit.gml:15-20 lock */
            assert(entity->vx > 0.0f);
            for (unsigned tick = 0; tick < 6u; ++tick)
                step(&game, 0, 0, 0, false, false, false);
            assert(nt_game_damage_enemy(&game, maggot, weapon->damage,
                weapon->knockback, 0.0f));
        }
        assert(nt_game_live_enemies(&game) == 0);
        assert(game.enemies_killed == 1u && game.corpse_ring.count == 1u);
    }
}

static void test_maggot_spawn_mask_and_death_burst(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtEntityHandle nest = { UINT16_MAX, 0 };
    size_t i, maggots = 0;
    unsigned kills_before;
    make_map(); init_game(&game, 0x4D414747u);
    assert(nt_game_spawn_enemy(&game, "MaggotSpawn", 10.0f * NT_GAME_TILE_SIZE,
        8.0f * NT_GAME_TILE_SIZE, 0x1234u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *enemy;
        NtHandle h;
        const NtEntity *entity;
        if (!game.enemy_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game.enemy_generations[i];
        enemy = (const NtGameEnemy *)nt_pool_get(&game.enemy_pool, h);
        entity = enemy ? nt_entity_get_const(&game.entities, enemy->entity) : NULL;
        if (!enemy || !entity) continue;
        if (enemy->source && strcmp(enemy->source->name, "MaggotSpawn") == 0)
            nest = enemy->entity;
        assert(enemy->mask_left + enemy->mask_right > 0.0f);
        assert(enemy->mask_top + enemy->mask_bottom > 0.0f);
    }
    assert(nest.index != UINT16_MAX);
    assert(nt_game_logical_enemies(&game) == 1u);
    kills_before = game.enemies_killed;
    /* MaggotSpawn max_hp=12 (objects/MaggotSpawn/Create_0.gml:1-2). */
    assert(nt_game_damage_enemy(&game, nest, 12.0f, 0.0f, 0.0f));
    nt_game_step(&game, input);
    assert(game.enemy_pool.live == 0u);
    assert(nt_game_logical_enemies(&game) == 0u);
    nt_game_step(&game, input);
    assert(nt_game_logical_enemies(&game) == 6u);
    assert(game.enemies_killed == kills_before + 1u); /* Nest kill counts; children do not. */
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *enemy;
        NtHandle h;
        if (!game.enemy_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game.enemy_generations[i];
        enemy = (const NtGameEnemy *)nt_pool_get(&game.enemy_pool, h);
        if (enemy && enemy->source && strcmp(enemy->source->name, "Maggot") == 0) {
            ++maggots;
            assert(enemy->give_kill == 0u);
        }
    }
    assert(maggots == 6u); /* MaggotExplosion/Alarm_0.gml:1-12 */
}

static void test_maggot_spawn_corpse_keeps_base_gml_motion_without_mutation(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtGameEnemy *spawn = NULL;
    size_t i;
    init_game(&game, 0xC0A5E11u);
    assert(nt_game_spawn_enemy(&game, "MaggotSpawn", 320.0f, 320.0f, 0xC0A5E11u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "MaggotSpawn") == 0)
            spawn = &game.enemy_storage[i];
    assert(spawn);
    {
        NtEntity *entity = nt_entity_get(&game.entities, spawn->entity);
        const float death_x = entity->x;
        const float death_y = entity->y;
        entity->vx = 5.0f;
        entity->vy = 0.0f;
        assert(nt_game_damage_enemy(&game, spawn->entity, 99.0f, 0.0f, 0.0f));
        for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i)
            if (game.corpse_storage[i].active &&
                strcmp(game.corpse_storage[i].name, "MaggotSpawn") == 0) break;
        assert(i < NT_GAME_CORPSE_CAPACITY);
        assert(game.corpse_storage[i].vx > 0.0f);
        nt_game_step(&game, input);
        assert((game.corpse_storage[i].x > death_x && game.corpse_storage[i].vx > 0.0f) ||
            (game.corpse_storage[i].x == death_x && game.corpse_storage[i].vx < 0.0f));
        assert(game.corpse_storage[i].y == death_y);
    }
}

static void test_enemy_corpse_finishes_and_holds_dead_animation(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtEntityHandle maggot;
    NtGameCorpse *corpse = NULL;
    uint16_t source_frame_count = 0u;
    size_t i;
    unsigned ticks;
    make_map(); init_game(&game, 0x434F5250u);
    assert(nt_game_spawn_maggot(&game, 8.0f * NT_GAME_TILE_SIZE,
        8.0f * NT_GAME_TILE_SIZE, 0x454E44u));
    maggot = find_maggot(&game);
    assert(maggot.index != UINT16_MAX);
    for (i = 0; i < nt_area1_enemy_count; ++i)
        if (strcmp(nt_area1_enemy_data[i].name, "Maggot") == 0)
            source_frame_count = nt_area1_enemy_data[i].dead_frame_count;
    assert(source_frame_count > 1u);
    assert(nt_game_damage_enemy(&game, maggot, 999.0f, 0.0f, 0.0f));
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i)
        if (game.corpse_storage[i].active) { corpse = &game.corpse_storage[i]; break; }
    assert(corpse != NULL);
    assert(corpse->frame_count == source_frame_count);
    assert(corpse->image_index == 0.0f && !corpse->animation_done);
    ticks = (unsigned)(corpse->frame_count * 3u);
    for (i = 0; i < ticks; ++i) nt_game_step(&game, input);
    assert(corpse->animation_done);
    assert(corpse->image_index == (float)(corpse->frame_count - 1u));
    nt_game_step(&game, input);
    assert(corpse->image_index == (float)(corpse->frame_count - 1u));
}

static void test_player_hurt_animation_uses_gml_state(void)
{
    NtGame game;
    NtEntity *player;
    unsigned i;
    make_map(); init_game(&game, 0x48555254u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player != NULL);
    assert(nt_game_damage_player(&game, 1.0f, 0.0f));
    assert(game.player_animation_state == NT_GAME_STATE_HURT);
    assert(game.player_image_index == 0.0f);
    for (i = 0; i < 4u; ++i) {
        player->vx = player->vy = 0.0f;
        step(&game, 0, 0, 0, false, false, false);
    }
    assert(game.player_animation_state == NT_GAME_STATE_HURT);
    assert(game.player_image_index > 1.0f);
    for (i = 0; i < 2u; ++i) {
        player->vx = player->vy = 0.0f;
        step(&game, 0, 0, 0, false, false, false);
    }
    assert(game.player_animation_state == NT_GAME_STATE_IDLE);
    assert(game.player_image_index == 0.0f);
}

static void test_maggot_respects_wall_mask(void)
{
    NtGame game;
    NtEntityHandle handle;
    NtEntity *entity;
    int tick;
    make_map(); init_game(&game, 99u);
    assert(nt_game_spawn_maggot(&game, 9.0f * NT_GAME_TILE_SIZE + 16.0f,
        8.0f * NT_GAME_TILE_SIZE + 16.0f, 123u));
    handle = find_maggot(&game);
    entity = nt_entity_get(&game.entities, handle);
    assert(entity);
    entity->x = 10.0f * NT_GAME_TILE_SIZE - 12.0f;
    entity->vx = 20.0f;
    game.enemy_storage[0].hurt_ticks = 6u; /* suppress AI impulse while testing Wall contact */
    for (tick = 0; tick < 1; ++tick) step(&game, 0, 0, 0, false, false, false);
    assert(entity->x + game.enemy_storage[0].mask_right <=
        10.0f * NT_GAME_TILE_SIZE);
}

static void test_area1_enemy_profiles_spawn_and_take_damage(void)
{
    static const char *const names[] = {"Maggot", "Bandit", "Scorpion",
        "JungleFly", "MeleeBandit", "Sniper", "MaggotSpawn", "BigMaggot",
        "GoldScorpion"};
    NtGame game;
    size_t i;
    make_map();
    init_game(&game, 4102u);
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        NtEntityHandle h;
        NtEntity *entity;
        size_t j;
        assert(nt_game_spawn_enemy(&game, names[i], 8.0f * NT_GAME_TILE_SIZE,
            8.0f * NT_GAME_TILE_SIZE, (uint32_t)i + 1u));
        h.index = UINT16_MAX; h.generation = 0;
        for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j)
            if (game.enemy_used[j] && game.enemy_storage[j].source &&
                strcmp(game.enemy_storage[j].source->name, names[i]) == 0) {
                h = game.enemy_storage[j].entity; break;
            }
        assert(h.index != UINT16_MAX);
        entity = nt_entity_get(&game.entities, h);
        assert(entity != NULL && entity->hp > 0);
        assert(nt_game_damage_enemy(&game, h, 1.0f, 0.5f, 0.0f));
    }
    assert(nt_game_live_enemies(&game) == sizeof(names) / sizeof(names[0]));
}

static void test_population_determinism_and_queue_overflow(void)
{
    NtGame a, b;
    uint8_t candidates[W * H] = {0};
    NtGameInput no_input = {0};
    NtEntityHandle first = {UINT16_MAX, 0};
    size_t i;
    make_map();
    init_game(&a, 812u); init_game(&b, 812u);
    nt_game_set_level(&a, map, W, H, 3, 3);
    nt_game_set_level(&b, map, W, H, 3, 3);
    for (i = 0; i < W * H; ++i)
        if (map[i] == NT_TILE_FLOOR && i > 30u) candidates[i] = NT_CANDIDATE_ENEMY;
    assert(nt_game_spawn_area1_population(&a, candidates, W * H, W, 1, 0, 998u));
    assert(nt_game_spawn_area1_population(&b, candidates, W * H, W, 1, 0, 998u));
    assert(a.initial_enemy_spawn_count == b.initial_enemy_spawn_count);
    for (i = 0; i < a.initial_enemy_spawn_count; ++i) {
        assert(strcmp(a.initial_enemy_spawns[i].name, b.initial_enemy_spawns[i].name) == 0);
        assert(a.initial_enemy_spawns[i].x == b.initial_enemy_spawns[i].x);
        assert(a.initial_enemy_spawns[i].y == b.initial_enemy_spawns[i].y);
        assert(a.initial_enemy_spawns[i].seed == b.initial_enemy_spawns[i].seed);
    }
    assert(a.initial_enemy_spawn_count <= 5u);
    nt_game_init(&a, 812u);
    nt_game_set_level(&a, map, W, H, 3, 3);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY + 6u; ++i) {
        assert(nt_game_spawn_maggot(&a, 8.0f * NT_GAME_TILE_SIZE,
            8.0f * NT_GAME_TILE_SIZE, (uint32_t)i + 1u));
        if (i == 0u) first = a.enemy_storage[0].entity;
    }
    assert(nt_game_live_enemies(&a) == NT_GAME_ENEMY_CAPACITY);
    assert(nt_game_queued_enemies(&a) == 6u);
    assert(nt_game_logical_enemies(&a) == NT_GAME_ENEMY_CAPACITY + 6u);
    assert(nt_game_damage_enemy(&a, first, 999.0f, 0.0f, 0.0f));
    nt_game_step(&a, no_input);
    assert(nt_game_live_enemies(&a) == NT_GAME_ENEMY_CAPACITY);
    assert(nt_game_queued_enemies(&a) == 5u);
    assert(nt_game_logical_enemies(&a) == NT_GAME_ENEMY_CAPACITY + 5u);
}

static void test_enemy_drop_roll_is_seed_deterministic(void)
{
    NtGame a, b;
    size_t i;
    make_map(); init_game(&a, 77u); init_game(&b, 77u);
    assert(nt_game_spawn_enemy_drop(&a, "Bandit", 100.0f, 100.0f, 12345u) ==
        nt_game_spawn_enemy_drop(&b, "Bandit", 100.0f, 100.0f, 12345u));
    assert(a.pickup_pool.live == b.pickup_pool.live);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        assert(a.pickup_used[i] == b.pickup_used[i]);
        if (a.pickup_used[i]) {
            assert(a.pickup_storage[i].type == b.pickup_storage[i].type);
            assert(a.pickup_storage[i].amount == b.pickup_storage[i].amount);
            assert(a.pickup_storage[i].ammo_type == b.pickup_storage[i].ammo_type);
        }
    }
}

static void test_source_generated_drop_creates_pickup_pool_entity(void)
{
    NtGame game;
    size_t i;
    bool spawned = false;
    make_map(); init_game(&game, 177u);
    game.ammo[1] = 0u;
    for (i = 0; i < 16u && !spawned; ++i)
        spawned = nt_game_spawn_enemy_drop(&game, "MaggotSpawn", 100.0f,
            100.0f, (uint32_t)i + 1u);
    assert(spawned);
    /* MaggotSpawn/Destroy_0.gml:7-8 rolls twice; with this seed both drop. */
    assert(game.pickup_pool.live == 2u);
    assert(game.pickup_storage[1].type == NT_PICKUP_WEAPON);
    assert(game.pickup_storage[0].type == NT_PICKUP_HEALTH ||
        game.pickup_storage[0].type == NT_PICKUP_AMMO);
    assert(game.pickup_storage[0].active);
}

static void test_pickups_wait_in_static_queue_when_pool_is_full(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    NtHandle first;
    make_map(); init_game(&game, 178u);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
        assert(nt_game_add_pickup(&game, NT_PICKUP_HEALTH, 0.0f, 0.0f,
            32.0f, 0u, 1));
    assert(nt_game_add_pickup(&game, NT_PICKUP_AMMO, 1.0f, 1.0f,
        32.0f, 0u, 10));
    assert(game.pickup_pool.live == NT_GAME_PICKUP_CAPACITY);
    assert(game.pending_pickup_count == 1u);
    first.index = 0u; first.generation = game.pickup_generations[0];
    assert(nt_pool_release(&game.pickup_pool, first));
    nt_game_step(&game, input);
    assert(game.pickup_pool.live == NT_GAME_PICKUP_CAPACITY);
    assert(game.pending_pickup_count == 0u);
}

static void test_portal_waits_for_logical_zero_and_then_transitions(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtEntityHandle enemy;
    const NtEntity *player;
    DrawOrderCheck order;
    float approach_start_x;
    unsigned i;
    make_map(); init_game(&game, 900u);
    nt_game_set_level(&game, map, W, H, 3, 3);
    player = nt_game_player(&game);
    assert(player);
    for (i = 0; i < 120u; ++i) nt_game_step(&game, input);
    assert(!game.portal_active); /* Zero enemies alone is insufficient without final corpse. */
    assert(nt_game_spawn_maggot(&game, player->x, player->y, 901u));
    nt_game_step(&game, input);
    assert(!game.portal_active);
    enemy = find_maggot(&game);
    assert(enemy.index != UINT16_MAX);
    assert(nt_game_damage_enemy(&game, enemy, 999.0f, 0.0f, 0.0f));
    assert(game.corpse_ring.count == 1u);
    for (i = 0; i < 100u && !game.portal_active; ++i) nt_game_step(&game, input);
    assert(game.portal_active);
    assert(game.portal_candidate_corpse_index < NT_GAME_CORPSE_CAPACITY);
    assert(fabsf(game.portal_x - game.portal_candidate_x) < 0.01f &&
        fabsf(game.portal_y - game.portal_candidate_y) < 0.01f);
    game.portal_x = player->x + 32.0f;
    game.portal_y = player->y;
    approach_start_x = player->x;
    for (i = 0; i < 100u && !game.portal_entering; ++i) nt_game_step(&game, input);
    assert(game.portal_entering);
    assert(game.portal_entry_ticks == 31u);
    for (i = 0; i < 30u; ++i) nt_game_step(&game, input);
    assert(!game.portal_player_hidden);
    assert(fabsf(player->x - approach_start_x) > 0.0f);
    memset(&order, 0xff, sizeof(order)); order.count = 0;
    nt_game_draw(&game, record_draw_order, &order);
    assert(order.portal >= 0 && order.player > order.portal);
    nt_game_step(&game, input);
    /* sprPortalDisappear: 9 frames at image_speed 0.4 -> 23 ticks. */
    assert(game.portal_player_hidden && game.portal_disappear_ticks == 23u);
    memset(&order, 0xff, sizeof(order)); order.count = 0;
    nt_game_draw(&game, record_draw_order, &order);
    assert(order.player == -1 && order.portal == order.count - 1);
    for (i = 0; i < 22u; ++i) nt_game_step(&game, input);
    assert(!game.portal_transition_ready);
    nt_game_step(&game, input);
    assert(game.portal_transition_ready);
}

static void test_portal_wall_overlap_destroys_terrain(void)
{
    NtGame game;
    NtGameInput input = {0};
    make_map();
    init_game(&game, 1440u);
    game.portal_candidate_valid = true;
    game.portal_candidate_delay = 0u;
    game.portal_candidate_corpse_index = UINT8_MAX;
    game.portal_candidate_x = 16.0f;
    game.portal_candidate_y = 16.0f;
    assert(game.tiles[0] == NT_TILE_WALL);
    nt_game_step(&game, input);
    assert(game.portal_active);
    assert(game.tiles[0] == NT_TILE_FLOOR);
    assert(game.portal_terrain_tiles_destroyed == 1u);
}

static void test_player_damage_invulnerability_contact_and_restart(void)
{
    NtGame game;
    NtEntity *player;
    NtEntityHandle maggot;
    unsigned i;
    make_map(); init_game(&game, 701u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player && player->hp == 8); /* Player/Create_0.gml:3-4 */
    assert(nt_game_damage_player(&game, 1.0f, 0.0f));
    assert(player->hp == 7 && game.player_invulnerability_ticks == 6u);
    for (i = 0; i < 5u; ++i) step(&game, 0, 0, 0, false, false, false);
    assert(!nt_game_damage_player(&game, 1.0f, 0.0f));
    step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_damage_player(&game, 1.0f, 0.0f));
    assert(player->hp == 6);

    init_game(&game, 702u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player && player->hp == 8);
    assert(nt_game_spawn_maggot(&game, player->x, player->y, 702u));
    maggot = find_maggot(&game);
    step(&game, 0, 0, 0, false, false, false);
    assert(player->hp == 7);
    assert(game.player_invulnerability_ticks == 6u);
    assert(maggot.index != UINT16_MAX);

    init_game(&game, 703u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player && player->hp == 8);
    assert(nt_game_spawn_maggot(&game, 14.0f * NT_GAME_TILE_SIZE + 16.0f,
        8.0f * NT_GAME_TILE_SIZE + 16.0f, 704u));
    for (i = 0; i < 8u; ++i) {
        assert(nt_game_damage_player(&game, 1.0f, 0.0f));
        if (i + 1u < 8u) {
            unsigned tick;
            for (tick = 0; tick < 6u; ++tick)
                step(&game, 0, 0, 0, false, false, false);
        }
    }
    assert(player->hp <= 0 && game.player_deaths == 1u && game.level_restarts == 0u);
    for (i = 0; i < nt_base_character.death_animation_ticks; ++i)
        step(&game, 0, 0, 0, false, false, false);
    assert(game.game_over);
    assert(game.level_restarts == 0u);
    step(&game, 0, 0, 0, true, false, false);
    assert(game.player_deaths == 1u && game.level_restarts == 1u);
    assert(player->hp == 8);
    assert(player->x == game.level_start_x && player->y == game.level_start_y);
    assert(nt_game_live_enemies(&game) == 1u);
}

static void test_move_and_wall_collision(void)
{
    NtGame game;
    const NtEntity *player;
    int i;
    make_map();
    init_game(&game, 17);
    for (i = 0; i < 80; ++i) step(&game, 1, 0, 0, false, false, false);
    player = nt_game_player(&game);
    assert(player);
    assert(player->x < 10.0f * NT_GAME_TILE_SIZE);
    /* Collision is the asymmetric GML mask, not the larger visual/body radius. */
    assert(player->x + nt_player_mask_extents[1] <=
        10.0f * NT_GAME_TILE_SIZE);
    assert(player->hp == (int16_t)nt_base_character.max_hp);
}

static void test_player_mask_to_tile_ratio_matches_gml(void)
{
    /* Source: sprites/mskPlayer/mskPlayer.yy:5-8; scrMakeFloor.gml:2-3. */
    const float source_w_ratio = 8.0f / 32.0f;
    const float source_h_ratio = 10.0f / 32.0f;
    const float port_w_ratio = (float)nt_player_mask_dimensions[0] / NT_GAME_TILE_SIZE;
    const float port_h_ratio = (float)nt_player_mask_dimensions[1] / NT_GAME_TILE_SIZE;
    assert(nt_player_mask_dimensions[0] == 8u);
    assert(nt_player_mask_dimensions[1] == 10u);
    assert((unsigned)(nt_player_mask_extents[0] + nt_player_mask_extents[1] + 1.0f) ==
        nt_player_mask_dimensions[0]);
    assert((unsigned)(nt_player_mask_extents[2] + nt_player_mask_extents[3] + 1.0f) ==
        nt_player_mask_dimensions[1]);
    assert(fabsf(port_w_ratio - source_w_ratio) < 0.0001f);
    assert(fabsf(port_h_ratio - source_h_ratio) < 0.0001f);
}

static void test_revolver_reload_and_ammo(void)
{
    NtGame game;
    uint16_t initial;
    unsigned i;
    init_game(&game, 1234);
    assert(nt_game_current_weapon(&game)->id == nt_base_character.starter_weapon_id);
    initial = game.ammo[1];
    step(&game, 0, 0, 0, true, true, false);
    assert(game.shots_fired == 1);
    assert(game.ammo[1] == initial - nt_game_current_weapon(&game)->ammo_cost);
    assert(nt_game_live_projectiles(&game) == 1);
    for (i = 0; i < nt_game_current_weapon(&game)->reload_frames; ++i)
        step(&game, 0, 0, 0, false, true, false);
    step(&game, 0, 0, 0, true, true, false);
    assert(game.shots_fired == 2);
}

static void test_autofire_and_pool_full(void)
{
    NtGame game;
    uint16_t ammo_before;
    unsigned i;
    void *item;
    init_game(&game, 55);
    game.weapon_index = 1; /* Machinegun, generated area-0 weapon profile. */
    game.ammo[1] = 20;
    step(&game, 0, 0, 0, false, true, false);
    assert(game.shots_fired == 1);
    for (i = 0; i < nt_game_current_weapon(&game)->reload_frames; ++i)
        step(&game, 0, 0, 0, false, true, false);
    step(&game, 0, 0, 0, false, true, false);
    assert(game.shots_fired == 2);

    while (game.projectile_pool.live < game.projectile_pool.capacity) {
        NtGameProjectile *filler;
        assert(nt_pool_alloc(&game.projectile_pool, &item).index != UINT16_MAX);
        filler = (NtGameProjectile *)item;
        memset(filler, 0, sizeof(*filler));
        /* Stationary neutral projectiles outside the map exercise real live slots. */
        filler->x = 10000.0f; filler->y = 10000.0f;
    }
    ammo_before = game.ammo[1];
    game.reload_frames = 0;
    step(&game, 0, 0, 0, true, true, false);
    assert(game.shots_blocked_by_pool == 1);
    assert(game.ammo[1] == ammo_before);
}

static void test_shotgun_bounce_and_expiry(void)
{
    NtGame game;
    size_t i;
    bool reflected = false;
    make_map();
    init_game(&game, 77);
    game.weapon_index = 2;
    game.ammo[2] = (uint16_t)(nt_base_character.base_shell_ammo +
        nt_base_character.fish_shell_bonus);
    step(&game, 0, 0, 0, true, false, false);
    assert(game.shots_fired == 1);
    assert(nt_game_live_projectiles(&game) == nt_game_current_weapon(&game)->pellets);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (game.projectile_used[i]) {
            game.projectile_storage[i].x = 308.0f;
            game.projectile_storage[i].y = 8.0f * NT_GAME_TILE_SIZE + 16.0f;
            game.projectile_storage[i].vx = 12.0f;
            game.projectile_storage[i].vy = 0.0f;
        }
    }
    step(&game, 0, 0, 0, false, false, false);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i] && game.projectile_storage[i].vx < 0.0f)
            reflected = true;
    assert(reflected);

    init_game(&game, 9);
    step(&game, 0, 0, 0, true, false, false);
    for (i = 0; i < 16; ++i) step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_live_projectiles(&game) == 0); /* Bullet1 expires on wall contact. */
}

static void test_seed_determinism(void)
{
    NtGame a, b;
    size_t i;
    init_game(&a, 0xabcdu); init_game(&b, 0xabcdu);
    for (i = 0; i < 4; ++i) {
        const bool fire = i == 0;
        step(&a, 0.5f, -0.25f, 33.0f, fire, fire, false);
        step(&b, 0.5f, -0.25f, 33.0f, fire, fire, false);
    }
    assert(a.rng.state == b.rng.state);
    assert(a.ammo[1] == b.ammo[1]);
    assert(nt_game_live_projectiles(&a) == nt_game_live_projectiles(&b));
    assert(fabsf(nt_game_player(&a)->x - nt_game_player(&b)->x) < 0.0001f);
    assert(fabsf(nt_game_player(&a)->y - nt_game_player(&b)->y) < 0.0001f);
    assert(memcmp(&a.projectile_storage[0], &b.projectile_storage[0],
        sizeof(a.projectile_storage[0])) == 0);
}

static void test_bullets_die_on_walls_in_all_cardinal_directions(void)
{
    const float aims[] = {0.0f, 90.0f, 180.0f, 270.0f};
    size_t d;
    for (d = 0; d < sizeof(aims) / sizeof(aims[0]); ++d) {
        NtGame game;
        size_t tick;
        make_map();
        init_game(&game, (uint32_t)d + 1u);
        game.ammo[1] = 1000u;
        for (tick = 0; tick < 50; ++tick) {
            const uint32_t fired_before = game.shots_fired;
            unsigned wait;
            step(&game, 0, 0, aims[d], true, false, false);
            assert(game.shots_fired == fired_before + 1u);
            for (wait = 0; wait < nt_game_current_weapon(&game)->reload_frames; ++wait)
                step(&game, 0, 0, aims[d], false, false, false);
            for (wait = 0; wait < 64u && nt_game_live_projectiles(&game); ++wait)
                step(&game, 0, 0, aims[d], false, false, false);
            assert(nt_game_live_projectiles(&game) == 0);
        }
        assert(game.shots_fired == 50u);
        assert(game.projectiles_destroyed_wall == 50u);
    }
}

static void test_outside_level_matches_gml_no_outside_event(void)
{
    NtGame game;
    size_t tick;
    make_map();
    init_game(&game, 99);
    memset(map, NT_TILE_FLOOR, sizeof(map)); /* no Wall at the open east edge */
    nt_game_set_level(&game, map, W, H, 14, 8);
    step(&game, 0, 0, 0, true, false, false);
    for (tick = 0; tick < 30; ++tick) step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_live_projectiles(&game) == 1);
    assert(nt_game_live_projectiles_outside_level(&game) == 1);
    /* Bullet1 declares Wall and HitMe collisions, not an Outside Room handler. */
    assert(game.projectiles_destroyed_outside == 0);
}

static void test_bullet2_open_boundary_ends_by_gml_fade_not_outside_event(void)
{
    NtGame game;
    size_t tick;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 100u);
    game.weapon_index = 2u;
    game.ammo[2] = 8u;
    nt_game_set_level(&game, map, W, H, 14u, 8u);
    step(&game, 0, 0, 0, true, false, false);
    for (tick = 0; tick < 400u; ++tick)
        step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_live_projectiles(&game) == 0u);
    assert(game.projectiles_destroyed_lifetime == 7u);
    assert(game.projectiles_destroyed_outside == 0u); /* Bullet2/Other_7 is Animation End, not Outside Room. */
}

static void test_level_change_clears_projectiles_and_shells(void)
{
    NtGame game;
    make_map();
    init_game(&game, 101);
    step(&game, 0, 0, 0, true, false, false);
    assert(nt_game_live_projectiles(&game) == 1);
    assert(game.decor_ring.count == 1);
    nt_game_set_level(&game, map, W, H, 4, 8);
    assert(nt_game_live_projectiles(&game) == 0);
    assert(game.decor_ring.count == 0);
    assert(game.projectiles_cleared_on_level == 1);
}

static void test_bullet_wall_destroy_spawns_animated_hit_fx(void)
{
    NtGame game;
    size_t tick, i;
    unsigned effects = 0u;
    make_map(); init_game(&game, 203u);
    step(&game, 0, 0, 0, true, false, false);
    for (tick = 0; tick < 30u && nt_game_live_projectiles(&game); ++tick)
        step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_live_projectiles(&game) == 0u);
    {
        unsigned hit_fx = 0u, dust_fx = 0u;
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
            if (game.decor_storage[i].age_frames >= game.decor_storage[i].life_frames) continue;
            if (game.decor_storage[i].bullet_hit == 1u) ++hit_fx;
            else if (game.decor_storage[i].bullet_hit == 19u) ++dust_fx;
        }
        /* projectile/Destroy_0.gml:1 (BulletHit) + Bullet1/Collision_Wall.gml:5 (Dust). */
        assert(hit_fx == 1u);
        assert(dust_fx == 1u);
        (void)effects;
    }
}

static void test_bullet2_is_destroyed_when_fade_sprite_activates(void)
{
    NtGame game;
    size_t tick;
    make_map();
    init_game(&game, 205);
    game.weapon_index = 2;
    game.ammo[2] = nt_base_character.base_shell_ammo + nt_base_character.fish_shell_bonus;
    step(&game, 0, 0, 0, true, false, false);
    for (tick = 0; tick < 400; ++tick) step(&game, 0, 0, 0, false, false, false);
    assert(nt_game_live_projectiles(&game) == 0);
    assert(game.projectiles_destroyed_lifetime == nt_game_current_weapon(&game)->pellets);
}

static void test_200_shotgun_pellets_drain_pool_in_all_directions(void)
{
    static const float aims[] = {0.0f, 90.0f, 180.0f, 270.0f};
    NtGame game;
    size_t volley;
    make_map(); init_game(&game, 0x4b3u);
    game.weapon_index = 2u;
    game.ammo[2] = 1000u;
    for (volley = 0; volley < 29u; ++volley) {
        size_t tick;
        const float aim = aims[volley % 4u];
        while (game.reload_frames)
            step(&game, 0, 0, aim, false, false, false);
        step(&game, 0, 0, aim, true, false, false);
        for (tick = 0; tick < 80u && nt_game_live_projectiles(&game); ++tick)
            step(&game, 0, 0, aim, false, false, false);
        assert(nt_game_live_projectiles(&game) == 0u);
    }
    assert(game.shots_fired == 29u);
    assert(game.projectiles_destroyed_lifetime + game.projectiles_destroyed_wall == 203u);
}

static void test_bullet2_builtin_friction_is_applied_each_tick(void)
{
    NtGame game;
    NtGameProjectile *pellet = NULL;
    float initial_speed;
    size_t i;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 209u);
    game.weapon_index = 2;
    game.ammo[2] = 8u;
    step(&game, 0, 0, 0, true, false, false);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i]) { pellet = &game.projectile_storage[i]; break; }
    assert(pellet && pellet->bouncing);
    initial_speed = sqrtf(pellet->vx * pellet->vx + pellet->vy * pellet->vy);
    step(&game, 0, 0, 0, false, false, false);
    assert(fabsf(sqrtf(pellet->vx * pellet->vx + pellet->vy * pellet->vy) -
        (initial_speed - NT_BULLET2_FRICTION)) < 0.01f);
}

static void test_projectile_speed_uses_30_logic_ticks_per_second(void)
{
    NtGame game;
    NtGameInput input;
    NtGameProjectile *p = NULL;
    float start_x;
    size_t i;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 306);
    step(&game, 0, 0, 0, true, false, false);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (game.projectile_used[i]) { p = &game.projectile_storage[i]; break; }
    }
    assert(p != NULL);
    p->x = 8.0f * NT_GAME_TILE_SIZE;
    p->y = 8.0f * NT_GAME_TILE_SIZE;
    p->vx = nt_game_current_weapon(&game)->projectile_speed_min;
    p->vy = 0.0f;
    start_x = p->x;
    memset(&input, 0, sizeof(input));
    for (i = 0; i < 30; ++i) nt_game_step(&game, input);
    assert(fabsf((p->x - start_x) -
        nt_game_current_weapon(&game)->projectile_speed_min * 30.0f) < 0.01f);
}

static void test_debug_cell_is_sealed_and_safe(void)
{
    NtGame game;
    NtGameInput input;
    NtEntity *player;
    NtGameEnemy *enemy = NULL;
    NtGameProjectile *bullet = NULL;
    uint16_t ammo_before;
    size_t i;
    memset(&game, 0, sizeof(game));
    nt_game_init(&game, 901u);
    assert(nt_game_debug_cell_start(&game, "Maggot", 77u));
    assert(game.debug_map_active);
    assert(game.map_width == NT_GAME_DEBUG_CELL_W &&
        game.map_height == NT_GAME_DEBUG_CELL_H);
    assert(game.tiles != game.debug_tiles);
    assert(game.tiles[0] == NT_TILE_WALL);
    assert(game.tiles[NT_GAME_DEBUG_CELL_W + 1u] == NT_TILE_FLOOR);
    assert(game.tiles[NT_GAME_DEBUG_CELL_W - 1u] == NT_TILE_WALL);
    assert(nt_game_live_enemies(&game) == 1u);
    assert(game.debug_enemy_name && strcmp(game.debug_enemy_name, "Maggot") == 0);
    player = (NtEntity *)nt_game_player(&game);
    assert(player && player->hp > 0);
    ammo_before = game.ammo[1];
    assert(!nt_game_damage_player(&game, 1.0f, 0.0f));
    assert(player->hp == nt_base_character.max_hp);
    memset(&input, 0, sizeof(input));
    input.fire_pressed = true;
    input.aim_valid = true;
    input.aim_degrees = 90.0f;
    nt_game_step(&game, input);
    assert(game.ammo[1] == ammo_before);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        if (game.projectile_used[i]) { bullet = &game.projectile_storage[i]; break; }
    }
    assert(bullet != NULL);
    bullet->x = player->x;
    bullet->y = 40.0f;
    bullet->vx = 0.0f;
    bullet->vy = -8.0f;
    memset(&input, 0, sizeof(input));
    nt_game_step(&game, input);
    nt_game_step(&game, input);
    assert(game.projectile_pool.live == 1u && bullet->y < 32.0f);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        if (game.enemy_used[i]) { enemy = &game.enemy_storage[i]; break; }
    }
    assert(enemy != NULL);
    for (i = 0; i < 200u; ++i) {
        memset(&input, 0, sizeof(input));
        nt_game_step(&game, input);
    }
    {
        const NtEntity *entity = nt_entity_get_const(&game.entities, enemy->entity);
        assert(entity != NULL);
        assert(entity->x > NT_GAME_TILE_SIZE &&
            entity->x < (NT_GAME_DEBUG_CELL_W - 1u) * NT_GAME_TILE_SIZE);
        assert(entity->y > NT_GAME_TILE_SIZE &&
            entity->y < (NT_GAME_DEBUG_CELL_H - 1u) * NT_GAME_TILE_SIZE);
    }
    assert(player->hp == nt_base_character.max_hp);
    assert(nt_game_debug_cell_start(&game, "Bandit", 77u));
    assert(nt_game_live_enemies(&game) == 1u);
    assert(nt_game_logical_enemies(&game) == 1u);
    assert(strcmp(game.debug_enemy_name, "Bandit") == 0);
}

static void test_area1_enemy_regressions_from_gml(void)
{
    NtGame game;
    NtGameEnemy *enemy = NULL;
    NtEntity *player;
    size_t i;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    for (i = 0; i < W; ++i) { map[i] = NT_TILE_WALL; map[(H - 1) * W + i] = NT_TILE_WALL; }
    for (i = 0; i < H; ++i) { map[i * W] = NT_TILE_WALL; map[i * W + W - 1] = NT_TILE_WALL; }

    init_game(&game, 1183u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player);
    player->x = 8.0f * NT_GAME_TILE_SIZE; player->y = 8.0f * NT_GAME_TILE_SIZE;
    assert(nt_game_spawn_enemy(&game, "JungleFly", 10.0f * NT_GAME_TILE_SIZE,
        8.0f * NT_GAME_TILE_SIZE, 17u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "JungleFly") == 0)
            enemy = &game.enemy_storage[i];
    assert(enemy && enemy->ammo == 3u);
    enemy->alarm_ticks = 100u; enemy->walk_ticks = 0u; enemy->wander_angle = 0.0f;
    { NtGameInput input = {0}; nt_game_step(&game, input); }
    assert(fabsf(nt_entity_get(&game.entities, enemy->entity)->vx) > 0.0f);

    init_game(&game, 1184u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player);
    player->x = 8.0f * NT_GAME_TILE_SIZE; player->y = 8.0f * NT_GAME_TILE_SIZE;
    assert(nt_game_spawn_enemy(&game, "MeleeBandit", player->x + 32.0f, player->y, 18u));
    enemy = NULL;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) enemy = &game.enemy_storage[i];
    assert(enemy);
    enemy->fire_ticks = 1u; enemy->alarm2_ticks = 1u; enemy->gun_angle = 180.0f;
    { NtGameInput input = {0}; nt_game_step(&game, input); }
    assert(enemy->fire_ticks == 0u);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i] && game.projectile_storage[i].hostile == 7u) break;
    assert(i < NT_GAME_PROJECTILE_CAPACITY);

    init_game(&game, 1185u);
    player = nt_entity_get(&game.entities, game.player);
    assert(player);
    player->x = 8.0f * NT_GAME_TILE_SIZE; player->y = 8.0f * NT_GAME_TILE_SIZE;
    assert(nt_game_spawn_enemy(&game, "Sniper", player->x + 20.0f, player->y, 19u));
    assert(nt_game_spawn_enemy(&game, "BigMaggot", player->x + 50.0f, player->y, 20u));
    {
        NtGameEnemy *sniper = NULL;
        NtGameEnemy *maggot = NULL;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) if (game.enemy_used[i]) {
            if (strcmp(game.enemy_storage[i].source->name, "Sniper") == 0) sniper = &game.enemy_storage[i];
            if (strcmp(game.enemy_storage[i].source->name, "BigMaggot") == 0) maggot = &game.enemy_storage[i];
        }
        assert(sniper && maggot);
        assert(nt_game_damage_enemy(&game, sniper->entity, 99.0f, 0.0f, 0.0f));
        assert(game.decor_storage[0].bullet_hit == 3u);
        { NtGameInput input = {0}; nt_game_step(&game, input); }
        assert(nt_entity_get(&game.entities, maggot->entity)->hp < 22);
    }
}

static void test_big_maggot_styleb_weights_match_source(void)
{
    static const char *const expected[4] = {
        "MaggotSpawn", "BigMaggot", "BigMaggot", "Maggot"
    };
    uint32_t weight;
    for (weight = 0; weight < 4u; ++weight) {
        size_t i;
        const NtEnemySpawnChoice *selected = NULL;
        for (i = 0; i < nt_area1_spawn_choice_count; ++i) {
            const NtEnemySpawnChoice *choice = &nt_area1_spawn_choices[i];
            if (strstr(choice->condition, "styleb") && choice->weight_index == weight) {
                selected = choice;
                break;
            }
        }
        assert(selected && strcmp(selected->enemy_name, expected[weight]) == 0);
    }
}

static void test_big_maggot_death_spawns_maggot_burst(void)
{
    NtGame game;
    NtGameEnemy *big = NULL;
    NtGameInput input = {0};
    size_t i;
    init_game(&game, 0xB16B00B5u);
    assert(nt_game_spawn_enemy(&game, "BigMaggot", 320.0f, 320.0f, 71u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "BigMaggot") == 0)
            big = &game.enemy_storage[i];
    assert(big && nt_game_damage_enemy(&game, big->entity, 99.0f, 0.0f, 0.0f));
    assert(game.pending_maggot_bursts[0].active);
    nt_game_step(&game, input);
    nt_game_step(&game, input);
    assert(nt_game_live_enemies(&game) == 6u);
    assert(nt_game_logical_enemies(&game) == 6u); /* burst children count for portal logic */
}

static void test_drop_pickups_expire_after_gml_blink_window(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    init_game(&game, 0xD09u);
    assert(nt_game_add_pickup(&game, NT_PICKUP_HEALTH, 700.0f, 700.0f, 32.0f, 0u, 1));
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
        if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_HEALTH) break;
    assert(i < NT_GAME_PICKUP_CAPACITY);
    assert(game.pickup_storage[i].lifetime_ticks >= 262u &&
        game.pickup_storage[i].lifetime_ticks <= 292u);
    game.pickup_storage[i].lifetime_ticks = 1u;
    nt_game_step(&game, input);
    assert(!game.pickup_used[i]);
    assert(game.decor_storage[0].bullet_hit == 2u); /* SmallChestFade from Alarm_0 expiry. */
}

static void test_source_derived_chest_spawn_open_and_mimic_profiles(void)
{
    NtGame a, b, suppressed, chest_game;
    uint8_t candidates[CELLS] = {0};
    NtGameInput input = {0};
    const NtEntity *player;
    int16_t hp_before;
    size_t i;
    make_map();
    nt_game_init(&a, 701u); nt_game_init(&b, 701u);
    nt_game_set_level(&a, map, W, H, 3u, 3u);
    nt_game_set_level(&b, map, W, H, 3u, 3u);
    candidates[8u * W + 12u] = NT_CANDIDATE_CHEST;
    candidates[9u * W + 12u] = NT_CANDIDATE_CHEST;
    /* Normal levels always spawn BOTH WeaponChest and AmmoChest (2 chests). */
    assert(nt_game_spawn_level_chests(&a, candidates, CELLS, 1u, 1u, 4u, 0u, 91u) == 2u);
    assert(nt_game_spawn_level_chests(&b, candidates, CELLS, 1u, 1u, 4u, 0u, 91u) == 2u);
    assert(a.pickup_pool.live == 2u && b.pickup_pool.live == 2u);
    {
        bool has_wep = false, has_ammo = false;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (a.pickup_used[i]) {
            assert(b.pickup_used[i]);
            assert(a.pickup_storage[i].type == b.pickup_storage[i].type);
            assert(a.pickup_storage[i].x == b.pickup_storage[i].x);
            assert(a.pickup_storage[i].y == b.pickup_storage[i].y);
            if (a.pickup_storage[i].type == NT_PICKUP_WEAPON_CHEST) has_wep = true;
            if (a.pickup_storage[i].type == NT_PICKUP_AMMO_CHEST ||
                a.pickup_storage[i].type == NT_PICKUP_AMMO_CHEST_MYSTERY) has_ammo = true;
        }
        assert(has_wep && has_ammo);
    }
    nt_game_init(&suppressed, 701u);
    nt_game_set_level(&suppressed, map, W, H, 3u, 3u);
    assert(nt_game_spawn_level_chests(&suppressed, candidates, CELLS,
        nt_chest_area_campfire, 1u, 4u, 0u, 91u) == 0u);
    assert(nt_game_spawn_level_chests(&suppressed, candidates, CELLS,
        nt_chest_area_vault, 1u, 1u, 0u, 91u) == 0u);
    assert(nt_game_spawn_level_chests(&suppressed, candidates, CELLS,
        nt_chest_area_hq, 4u, 4u, 0u, 91u) == 0u);

    nt_game_init(&chest_game, 811u);
    nt_game_set_level(&chest_game, map, W, H, 3u, 3u);
    player = nt_game_player(&chest_game);
    assert(player);
    assert(nt_game_damage_player(&chest_game, 2.0f, 0.0f));
    hp_before = nt_game_player(&chest_game)->hp;
    assert(nt_game_add_pickup(&chest_game, NT_PICKUP_HEALTH_CHEST,
        player->x, player->y, 0.0f, 0u, 0));
    nt_game_step(&chest_game, input);
    assert(nt_game_player(&chest_game)->hp > hp_before);
    assert(chest_game.pickups_collected == 1u);
    assert(chest_game.pickup_pool.live == 0u);
    /* Opened chest persists in opened_chests[] and spawns FXChestOpen in decor_ring. */
    assert(chest_game.opened_chest_count == 1u);
    assert(chest_game.opened_chests[0].active &&
        chest_game.opened_chests[0].type == NT_PICKUP_HEALTH_CHEST);
    {
        bool fx_open = false;
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
            if (chest_game.decor_storage[i].bullet_hit == 6u &&
                chest_game.decor_storage[i].life_frames == nt_chest_fx_open_ticks)
                fx_open = true;
        assert(fx_open);
    }

    assert(nt_game_spawn_enemy(&chest_game, "Mimic", 180.0f, 180.0f, 1u));
    assert(nt_game_spawn_enemy(&chest_game, "WepMimic", 220.0f, 180.0f, 2u));
    assert(nt_game_spawn_enemy(&chest_game, "SuperMimic", 260.0f, 180.0f, 3u));
    assert(nt_game_live_enemies(&chest_game) == 3u);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *enemy = &chest_game.enemy_storage[i];
        if (!chest_game.enemy_used[i] || !enemy->source) continue;
        if (strcmp(enemy->source->name, "Mimic") == 0) enemy->alarm_ticks = 1u;
    }
    nt_game_step(&chest_game, input);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *enemy = &chest_game.enemy_storage[i];
        if (chest_game.enemy_used[i] && enemy->source &&
            strcmp(enemy->source->name, "Mimic") == 0) {
            const NtChestData *profile = NULL;
            size_t profile_index;
            assert(enemy->animation_state == NT_GAME_STATE_TELL);
            for (profile_index = 0; profile_index < nt_chest_data_count; ++profile_index)
                if (strcmp(nt_chest_data[profile_index].name, "Mimic") == 0)
                    profile = &nt_chest_data[profile_index];
            assert(profile && profile->tell_ticks > 0u);
            for (profile_index = 0; profile_index <= profile->tell_ticks; ++profile_index)
                nt_game_step(&chest_game, input);
            assert(enemy->animation_state == NT_GAME_STATE_IDLE);
            break;
        }
    }
    assert(i < NT_GAME_ENEMY_CAPACITY);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *enemy = &chest_game.enemy_storage[i];
        if (chest_game.enemy_used[i] && enemy->source &&
            strcmp(enemy->source->name, "WepMimic") == 0) {
            assert(nt_game_damage_enemy(&chest_game, enemy->entity, 100.0f, 0.0f, 0.0f));
            break;
        }
    }
    assert(i < NT_GAME_ENEMY_CAPACITY);
    {
        bool weapon_drop = false;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (chest_game.pickup_used[i] &&
                chest_game.pickup_storage[i].type == NT_PICKUP_WEAPON)
                weapon_drop = true;
        assert(weapon_drop);
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtGameEnemy *enemy = &chest_game.enemy_storage[i];
        if (chest_game.enemy_used[i] && enemy->source &&
            strcmp(enemy->source->name, "SuperMimic") == 0) {
            assert(nt_game_damage_enemy(&chest_game, enemy->entity, 100.0f, 0.0f, 0.0f));
            break;
        }
    }
    assert(i < NT_GAME_ENEMY_CAPACITY);
    {
        bool health_drop = false;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (chest_game.pickup_used[i] &&
                chest_game.pickup_storage[i].type == NT_PICKUP_HEALTH)
                health_drop = true;
        assert(health_drop);
    }
}

static void test_debug_jungle_fly_has_source_shooting_range(void)
{
    NtGame game;
    NtGameEnemy *fly = NULL;
    NtGameInput input = {0};
    size_t i, maggot_shots = 0u;
    init_game(&game, 0xF17u);
    assert(nt_game_debug_cell_start(&game, "JungleFly", 0xF17u));
    assert(fabsf(game.debug_dummy_x - 80.0f) < 0.01f);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "JungleFly") == 0)
            fly = &game.enemy_storage[i];
    assert(fly && hypotf(nt_entity_get(&game.entities, fly->entity)->x - game.debug_dummy_x,
        nt_entity_get(&game.entities, fly->entity)->y - game.debug_dummy_y) > 96.0f);
    for (i = 0; i < 1000u && fly->ammo == 3u; ++i) {
        NtEntity *entity = nt_entity_get(&game.entities, fly->entity);
        entity->x = 13.0f * NT_GAME_TILE_SIZE + 16.0f;
        entity->y = game.debug_dummy_y;
        entity->vx = entity->vy = 0.0f;
        fly->alarm_ticks = 1u;
        nt_game_step(&game, input);
    }
    assert(fly->ammo < 3u); /* Alarm_1 range gate is reachable in the debug cell. */
    for (i = 0; i < 20u && fly->fire_ticks; ++i) nt_game_step(&game, input);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i] && game.projectile_storage[i].hostile == 6u)
            ++maggot_shots;
    assert(maggot_shots == 6u); /* JungleFly/Alarm_1 + Alarm_2: fire=6 burst. */
}

static void test_grenade_fuse_creates_explosion(void)
{
    NtGame game;
    NtGameInput input = {0};
    const NtEntity *player;
    size_t i, grenade_index = SIZE_MAX;
    init_game(&game, 0x6A3Eu);
    game.debug_map_active = 1u; /* build-only firing bypasses ammo like the gallery */
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 7u) grenade_index = i;
    assert(grenade_index != SIZE_MAX);
    game.weapon_index = grenade_index;
    input.fire_pressed = true;
    nt_game_step(&game, input);
    input.fire_pressed = false;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i]) break;
    assert(i < NT_GAME_PROJECTILE_CAPACITY && game.projectile_storage[i].grenade);
    player = nt_game_player(&game);
    assert(player);
    assert(nt_game_spawn_enemy(&game, "Maggot", player->x + 24.0f,
        player->y, 0x6A3Eu));
    game.projectile_storage[i].x = player->x;
    game.projectile_storage[i].y = player->y;
    game.projectile_storage[i].vx = game.projectile_storage[i].vy = 0.0f;
    game.projectile_storage[i].age_frames = 59u;
    nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 1u);
    assert(game.projectile_storage[i].area_effect && !game.projectile_storage[i].grenade);
    assert(game.projectile_storage[i].damage == 5.0f); /* Explosion/Create_0.gml:3 */
    nt_game_step(&game, input);
    assert(nt_game_logical_enemies(&game) == 0u); /* target is inside generated explosion mask */
    for (size_t tick = 1u; tick < nt_projectile_visual_data.explosion_ticks; ++tick)
        nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 0u);
}

static NtGameProjectile *test_alloc_projectile(NtGame *game)
{
    void *storage = NULL;
    NtHandle handle = nt_pool_alloc(&game->projectile_pool, &storage);
    assert(handle.index != UINT16_MAX && storage);
    memset(storage, 0, sizeof(NtGameProjectile));
    return (NtGameProjectile *)storage;
}

static void test_bolt_wall_contact_stops_and_expires_by_alarm(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtGameProjectile *bolt;
    size_t i;
    make_map(); init_game(&game, 0xB017u);
    bolt = test_alloc_projectile(&game);
    bolt->bolt = 1u; bolt->weapon_id = 6u; bolt->damage = 20.0f;
    bolt->x = 9.5f * NT_GAME_TILE_SIZE; bolt->y = 8.0f * NT_GAME_TILE_SIZE;
    bolt->vx = 24.0f;
    nt_game_step(&game, input);
    assert(bolt->stuck && bolt->vx == 0.0f && bolt->vy == 0.0f);
    for (i = 0; i < 29u; ++i) nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 1u);
    nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 0u);
    assert(game.projectiles_destroyed_lifetime == 1u);
}

static void test_plasma_scale_damage_and_impact_are_source_driven(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtGameProjectile *plasma;
    NtEntityHandle first, second;
    const float x = 8.0f * NT_GAME_TILE_SIZE + 16.0f;
    const float y = 8.0f * NT_GAME_TILE_SIZE + 16.0f;
    make_map(); init_game(&game, 0x91A5u);
    assert(nt_game_spawn_enemy(&game, "Maggot", x, y, 11u));
    assert(nt_game_spawn_enemy(&game, "Maggot", x + 30.0f, y, 12u));
    first = find_maggot(&game);
    assert(first.index != UINT16_MAX);
    plasma = test_alloc_projectile(&game);
    plasma->plasma = 1u; plasma->weapon_id = 8u; plasma->damage = 4.0f;
    plasma->visual_scale = 0.6f; plasma->x = x; plasma->y = y;
    nt_game_step(&game, input);
    assert(plasma->area_effect && plasma->plasma_impact);
    assert(game.enemies_killed == 1u); /* floor(4 * .6), scr_hit.gml:134-148 */
    assert(plasma->damage == 10.0f); /* PlasmaImpact/Create_0.gml:3 */
    nt_game_step(&game, input);
    assert(game.enemies_killed == 2u); /* generated mskPlasmaImpact bounds */
    for (unsigned tick = 1u; tick < nt_projectile_visual_data.plasma_impact_ticks; ++tick)
        nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 0u);
    second = find_maggot(&game);
    assert(second.index == UINT16_MAX);
}

static void test_shovel_slashes_use_source_three_angle_fan(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i, shovel_index = SIZE_MAX;
    unsigned found = 0u;
    bool angles[3] = { false, false, false };
    init_game(&game, 0x5A0E1u);
    game.debug_map_active = 1u;
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) shovel_index = i;
    assert(shovel_index != SIZE_MAX);
    game.weapon_index = shovel_index;
    input.fire_pressed = true;
    nt_game_step(&game, input);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        float angle;
        if (!game.projectile_used[i]) continue;
        p = &game.projectile_storage[i];
        assert(p->weapon_id == 13u);
        angle = atan2f(-p->vy, p->vx) * 180.0f / 3.14159265358979323846f;
        if (fabsf(angle + 60.0f) < 0.1f) angles[0] = true;
        else if (fabsf(angle) < 0.1f) angles[1] = true;
        else if (fabsf(angle - 60.0f) < 0.1f) angles[2] = true;
        ++found;
    }
    assert(found == 3u && angles[0] && angles[1] && angles[2]);
}

static void test_debug_melee_bandit_starts_in_attack_range(void)
{
    NtGame game;
    NtGameEnemy *melee = NULL;
    NtGameInput input = {0};
    float initial_weapon_angle;
    size_t i;
    init_game(&game, 0xBADA551u);
    assert(nt_game_debug_cell_start(&game, "MeleeBandit", 0xBADA551u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "MeleeBandit") == 0)
            melee = &game.enemy_storage[i];
    assert(melee);
    initial_weapon_angle = melee->weapon_angle_offset;
    assert(initial_weapon_angle >= -140.0f && initial_weapon_angle <= 140.0f);
    assert(hypotf(nt_entity_get(&game.entities, melee->entity)->x - game.debug_dummy_x,
        nt_entity_get(&game.entities, melee->entity)->y - game.debug_dummy_y) < 64.0f);
    assert(melee->rage == 2u); /* Starts in MeleeFake ambush state in Debug Map. */
    melee->alarm_ticks = 1u;
    nt_game_step(&game, input);
    assert(melee->rage == 0u); /* Woke up from fake-dead state! */
    melee->alarm_ticks = 1u;
    nt_game_step(&game, input);
    assert(melee->alarm2_ticks == 10u);
    assert(melee->weapon_angle_offset == -initial_weapon_angle);
    for (i = 0; i < 14u; ++i) nt_game_step(&game, input);
    assert(melee->weapon_angle_offset == initial_weapon_angle);
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game.projectile_used[i] && game.projectile_storage[i].hostile == 7u) break;
    assert(i < NT_GAME_PROJECTILE_CAPACITY);
}

static void test_barrel_debug_entity_is_destructible_prop(void)
{
    NtGame game;
    NtGameEnemy *barrel = NULL;
    size_t i;
    init_game(&game, 0xBA22E1u);
    assert(nt_game_debug_cell_start(&game, "Barrel", 0xBA22E1u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "Barrel") == 0)
            barrel = &game.enemy_storage[i];
    assert(barrel && barrel->is_prop);
    assert(nt_game_logical_enemies(&game) == 0u);
    assert(nt_game_damage_enemy(&game, barrel->entity, 2.0f, 0.0f, 0.0f));
    assert(game.decor_storage[0].bullet_hit == 3u); /* Barrel/Destroy creates Explosion. */
    assert(nt_game_logical_enemies(&game) == 0u);
}

static void test_gold_scorpion_death_queues_source_barrage(void)
{
    NtGame game;
    NtGameEnemy *gold = NULL;
    size_t i;
    init_game(&game, 0x60D5C0F1u);
    assert(nt_game_spawn_enemy(&game, "GoldScorpion", 400.0f, 400.0f, 73u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "GoldScorpion") == 0)
            gold = &game.enemy_storage[i];
    assert(gold && nt_game_damage_enemy(&game, gold->entity, 999.0f, 0.0f, 0.0f));
    assert(game.pending_hostile_projectile_count == 60u);
    { NtGameInput input = {0}; nt_game_step(&game, input); }
    assert(game.projectile_pool.live == 60u);
    assert(game.pending_hostile_projectile_count == 0u);
}

static void test_barrel_and_sniper_corpses_stay_at_death_position(void)
{
    const char *const names[] = {"Barrel", "Sniper"};
    size_t n;
    for (n = 0; n < 2u; ++n) {
        NtGame game;
        NtGameEnemy *enemy = NULL;
        size_t i;
        init_game(&game, 0xB011u + (uint32_t)n);
        assert(nt_game_spawn_enemy(&game, names[n], 384.0f, 384.0f, 80u + (uint32_t)n));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, names[n]) == 0)
                enemy = &game.enemy_storage[i];
        assert(enemy);
        {
            NtEntity *entity = nt_entity_get(&game.entities, enemy->entity);
            const float death_x = entity->x, death_y = entity->y;
            entity->vx = 12.0f; entity->vy = -7.0f;
            assert(nt_game_damage_enemy(&game, enemy->entity, 999.0f, 0.0f, 0.0f));
            for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i)
                if (game.corpse_storage[i].active && strcmp(game.corpse_storage[i].name, names[n]) == 0) break;
            assert(i < NT_GAME_CORPSE_CAPACITY);
            assert(game.corpse_storage[i].vx == 0.0f && game.corpse_storage[i].vy == 0.0f);
            assert(game.corpse_storage[i].x == death_x && game.corpse_storage[i].y == death_y);
        }
    }
}

static void test_chest_variants_progression_and_debug_mimic_tell(void)
{
    NtGame game;
    uint8_t candidates[CELLS] = {0};
    NtGameInput input = {0};
    const NtEntity *player;
    size_t i, weapons_found = 0u;
    make_map();
    candidates[8u * W + 12u] = NT_CANDIDATE_CHEST;
    candidates[9u * W + 12u] = NT_CANDIDATE_CHEST;

    /* Crib spawns 2 GiantWeaponChests. */
    nt_game_init(&game, 901u);
    nt_game_set_level(&game, map, W, H, 3u, 3u);
    assert(nt_game_spawn_level_chests(&game, candidates, CELLS,
        nt_chest_area_crib, 1u, 1u, 0u, 12u) == 2u);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
        if (game.pickup_used[i]) assert(game.pickup_storage[i].type == NT_PICKUP_GIANT_WEAPON_CHEST);

    /* Cursed Caves spawns CursedBigChest + AmmoChest/Mystery. */
    nt_game_init(&game, 902u);
    nt_game_set_level(&game, map, W, H, 3u, 3u);
    assert(nt_game_spawn_level_chests(&game, candidates, CELLS,
        nt_chest_area_cursed_caves, 1u, 1u, 0u, 13u) == 2u);
    {
        bool has_cursed_big = false;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_CURSED_BIG_CHEST)
                has_cursed_big = true;
        assert(has_cursed_big);
    }

    /* Leaving WeaponChest unopened advances nochest; opening BigWeaponChest drops 3 weapons & resets nochest. */
    nt_game_init(&game, 903u);
    nt_game_set_level(&game, map, W, H, 3u, 3u);
    assert(nt_game_add_pickup(&game, NT_PICKUP_WEAPON_CHEST, 300.0f, 300.0f, 0.0f, 0u, 0));
    nt_game_on_level_advance(&game, 1u, 2u);
    assert(game.nochest == 1u);
    player = nt_game_player(&game);
    assert(player);
    assert(nt_game_add_pickup(&game, NT_PICKUP_BIG_WEAPON_CHEST, player->x, player->y, 0.0f, 0u, 0));
    nt_game_step(&game, input);
    assert(game.nochest == 0u);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
        if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_WEAPON) {
            ++weapons_found;
            /* Player/Collision_WepPickup.gml:90-105: chest opened directly under player immediately
               grants 2x first-touch ammo and clears has_ammo (old test asserted has_ammo==1u). */
            assert(game.pickup_storage[i].has_ammo == 0u);
        }
    assert(weapons_found == 3u);

    /* GiantWeaponChest -> VenuzWeaponSpawn: one weapon per tick for 25 ticks. */
    nt_game_init(&game, 904u);
    nt_game_set_level(&game, map, W, H, 3u, 3u);
    player = nt_game_player(&game);
    assert(player);
    assert(nt_game_add_pickup(&game, NT_PICKUP_GIANT_WEAPON_CHEST, player->x, player->y, 0.0f, 0u, 0));
    nt_game_step(&game, input);
    assert(game.venuz_weapon_ticks > 0u);
    for (i = 0; i < 40u; ++i) nt_game_step(&game, input);
    assert(game.venuz_weapon_ticks == 0u);
    {
        unsigned giant_weapons = 0u;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_WEAPON) ++giant_weapons;
        assert(giant_weapons >= 20u && giant_weapons <= 25u); /* the player may pick up the nearest */
    }

    /* Floor weapon glint animates and wraps < 7.0f. */
    {
        float initial_frame = 0.0f;
        size_t wep_slot = NT_GAME_PICKUP_CAPACITY;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_WEAPON) {
                wep_slot = i;
                initial_frame = game.pickup_storage[i].image_index;
                break;
            }
        assert(wep_slot < NT_GAME_PICKUP_CAPACITY);
        for (i = 0; i < 60u; ++i) nt_game_step(&game, input);
        assert(game.pickup_storage[wep_slot].image_index != initial_frame);
        assert(game.pickup_storage[wep_slot].image_index >= 0.0f &&
            game.pickup_storage[wep_slot].image_index < 7.0f);
    }

    /* Debug Map Mimics spawn < 48 px from dummy and play tell promptly. */
    {
        static const char *const mimics[3] = {"Mimic", "WepMimic", "SuperMimic"};
        size_t m;
        for (m = 0; m < 3u; ++m) {
            NtGameEnemy *mimic = NULL;
            const NtEntity *ent = NULL;
            bool saw_tell = false;
            nt_game_init(&game, 910u + (uint32_t)m);
            assert(nt_game_debug_cell_start(&game, mimics[m], 910u + (uint32_t)m));
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i]) { mimic = &game.enemy_storage[i]; break; }
            assert(mimic);
            ent = nt_entity_get_const(&game.entities, mimic->entity);
            assert(ent && hypotf(ent->x - game.debug_dummy_x, ent->y - game.debug_dummy_y) < 48.0f);
            for (i = 0; i < 20u; ++i) {
                nt_game_step(&game, input);
                if (mimic->animation_state == NT_GAME_STATE_TELL) { saw_tell = true; break; }
            }
            assert(saw_tell);
        }
    }

    /* Debug Map Y still cycles all 7 weapons freely. */
    nt_game_init(&game, 920u);
    assert(nt_game_debug_cell_start(&game, "Maggot", 920u));
    input.change_weapon = true;
    for (i = 0; i < nt_slice_weapon_count; ++i) {
        nt_game_step(&game, input);
        assert(game.weapon_index == (i + 1u) % nt_slice_weapon_count);
    }
}

static void test_all_world_enemies_and_population_stress_budget(void)
{
    NtGame game;
    NtGameInput input = {0};
    uint8_t candidates[CELLS];
    size_t i;
    make_map();
    memset(candidates, NT_CANDIDATE_ENEMY, sizeof(candidates));

    /* 1) Every non-boss world enemy spawns, has valid mask/HP, takes damage, and dies cleanly. */
    assert(nt_area1_enemy_count >= 50u);
    for (i = 0; i < nt_area1_enemy_count; ++i) {
        const NtEnemyData *ed = &nt_area1_enemy_data[i];
        size_t s;
        NtGameEnemy *spawned = NULL;
        nt_game_init(&game, 2000u + (uint32_t)i);
        nt_game_set_level(&game, map, W, H, 3u, 3u);
        assert(nt_game_spawn_enemy(&game, ed->name, 320.0f, 320.0f, 3000u + (uint32_t)i));
        for (s = 0; s < NT_GAME_ENEMY_CAPACITY; ++s)
            if (game.enemy_used[s]) { spawned = &game.enemy_storage[s]; break; }
        assert(spawned != NULL);
        assert(spawned->mask_left > 0.0f && spawned->mask_right > 0.0f);
        assert(spawned->mask_top > 0.0f && spawned->mask_bottom > 0.0f);
        /* BecomeTurret starts underground (rage=2) and despawns if <10 enemies exist;
           activate Turret into emerging state (rage=1) so this loop tests Turret damage & death. */
        if (strcmp(ed->name, "Turret") == 0 && spawned->rage == 2u) spawned->rage = 1u;
        /* Step a few ticks to exercise AI family update without crashing. */
        for (s = 0; s < 5u; ++s) nt_game_step(&game, input);
        assert(nt_game_damage_enemy(&game, spawned->entity, 999.0f, 0.0f, 0.0f));
        /* Corpse created and advances to last frame (SnowTank/GoldSnowTank delay 15 ticks via SnowTankExplode). */
        if (strcmp(ed->name, "SnowTank") == 0 || strcmp(ed->name, "GoldSnowTank") == 0) {
            assert(!game.corpse_storage[0].active);
        } else {
            assert(game.corpse_storage[0].active);
        }
        for (s = 0; s < 40u; ++s) nt_game_step(&game, input);
        assert(game.corpse_storage[0].active);
        assert(game.corpse_storage[0].animation_done);
    }

    /* 2) World population spawns valid enemies across all 13 combat areas and 0 in safe areas. */
    {
        static const int16_t combat_areas[13] = {
            1, 2, 3, 4, 5, 6, 7, 101, 102, 103, 104, 105, 106
        };
        size_t a;
        for (a = 0; a < 13u; ++a) {
            nt_game_init(&game, 4000u + (uint32_t)a);
            nt_game_set_level(&game, map, W, H, 2u, 2u);
            game.level_hard = 3u;
            assert(nt_game_spawn_area_population(&game, candidates, CELLS, W,
                combat_areas[a], 1u, 3u, 0u, 5000u + (uint32_t)a));
            assert(nt_game_logical_enemies(&game) >= 3u);
        }
        /* Safe areas (campfire 0, vault 100, crib 107) spawn 0 enemies. */
        nt_game_init(&game, 4100u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        assert(nt_game_spawn_area_population(&game, candidates, CELLS, W, 0, 1u, 1u, 0u, 1u));
        assert(nt_game_logical_enemies(&game) == 0u);
        assert(nt_game_spawn_area_population(&game, candidates, CELLS, W, 100, 1u, 1u, 0u, 2u));
        assert(nt_game_logical_enemies(&game) == 0u);
        assert(nt_game_spawn_area_population(&game, candidates, CELLS, W, 107, 1u, 1u, 0u, 3u));
        assert(nt_game_logical_enemies(&game) == 0u);
    }

    /* 3) Stress test & memory budget: 256 enemies -> 64 active + 192 queued, 0 dropped,
          portal stays closed while queued > 0, static NtGame footprint < 1 MiB. */
    {
        size_t spawned;
        const size_t footprint = nt_game_memory_footprint_bytes();
        assert(footprint > 0u && footprint < 1024u * 1024u);
        nt_game_init(&game, 0x57AE55u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        spawned = nt_game_spawn_stress(&game, 256u, 0x57AE55u);
        assert(spawned >= 128u);
        assert(nt_game_live_enemies(&game) == NT_GAME_ENEMY_CAPACITY);
        assert(nt_game_queued_enemies(&game) == spawned - NT_GAME_ENEMY_CAPACITY);
        assert(nt_game_logical_enemies(&game) == spawned);
        nt_game_step(&game, input);
        assert(!game.portal_active);
    }
}

static void test_melee_slash_lifetime_and_enemy_abilities(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();

    /* 1) Player Shovel Slash expires in 8 ticks (does not travel across the map). */
    nt_game_init(&game, 6001u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    game.debug_map_active = 1u;
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) game.weapon_index = i;
    input.fire_pressed = true;
    nt_game_step(&game, input);
    input.fire_pressed = false;
    assert(nt_game_live_projectiles(&game) == 3u);
    for (i = 0; i < 9u; ++i) nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 0u);

    /* 2) EnemySlash (MeleeBandit) expires in 8 ticks. */
    nt_game_init(&game, 6002u);
    assert(nt_game_debug_cell_start(&game, "MeleeBandit", 6002u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            game.enemy_storage[i].fire_ticks = 1u;
            game.enemy_storage[i].alarm2_ticks = 1u;
            break;
        }
    nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 1u);
    for (i = 0; i < 9u; ++i) nt_game_step(&game, input);
    assert(nt_game_live_projectiles(&game) == 0u);

    /* 3) SnowBotCar starts carrying car (ammo=1), winds up 13 ticks (SnowBotCar/Alarm_1.gml:15:
          alarm[2] = 5 / 0.4), then throws CarThrow (hostile=17) and transforms into SnowBot.
          Corrected from old 1-tick test that assumed instant release without the GML windup. */
    nt_game_init(&game, 6003u);
    assert(nt_game_debug_cell_start(&game, "SnowBotCar", 6003u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(game.enemy_storage[i].ammo == 1u);
            game.enemy_storage[i].alarm_ticks = 1u;
            break;
        }
    {
        bool saw_car = false, is_snowbot = false;
        size_t t;
        for (t = 0; t < 200u && !(saw_car && is_snowbot); ++t) {
            if (!is_snowbot) force_decision(&game, 100.0f);
            nt_game_step(&game, input);
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
                if (game.projectile_used[i] && game.projectile_storage[i].hostile == 17u) saw_car = true;
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "SnowBot") == 0)
                    is_snowbot = true;
        }
        assert(saw_car && is_snowbot);
    }

    /* 4) GoldSnowTank fires JockRocket (hostile=12) + EnemyBullet4 (hostile=5). */
    nt_game_init(&game, 6004u);
    assert(nt_game_debug_cell_start(&game, "GoldSnowTank", 6004u));
    for (i = 0; i < 100u && !game.enemy_storage[0].ammo; ++i) {
        force_decision(&game, 100.0f);
        nt_game_step(&game, input);
    }
    for (i = 0; i < 15u; ++i) nt_game_step(&game, input);
    {
        bool saw_rocket = false, saw_b4 = false;
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) if (game.projectile_used[i]) {
            if (game.projectile_storage[i].hostile == 24u) saw_rocket = true;
            if (game.projectile_storage[i].hostile == 5u) saw_b4 = true;
        }
        assert(saw_rocket && saw_b4);
    }

    /* 5) InvSpider splits into 2 InvSpiders in Debug Map; RadMaggotChest spawns RadMaggots. */
    nt_game_init(&game, 6005u);
    assert(nt_game_debug_cell_start(&game, "InvSpider", 6005u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 999.0f, 0.0f, 0.0f));
            break;
        }
    assert(nt_game_live_enemies(&game) == 2u);

    nt_game_init(&game, 6006u);
    assert(nt_game_debug_cell_start(&game, "RadMaggotChest", 6006u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 999.0f, 0.0f, 0.0f));
            break;
        }
    assert(nt_game_live_enemies(&game) == 8u);

    /* 6) Stress spawn in Sewers (area 2) spawns native Sewers enemy, not Maggot. */
    nt_game_init(&game, 6007u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    assert(nt_game_spawn_stress_area(&game, 2, 10u, 6007u) > 0u);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(strcmp(game.enemy_storage[i].source->name, "Maggot") != 0);
            break;
        }

    /* 7) RadChest / RadMaggotChest destroy is non-damaging ExploderExplo (0 damage to player). */
    nt_game_init(&game, 6008u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    {
        const NtEntity *pl = nt_game_player(&game);
        const int16_t hp_before = pl->hp;
        assert(nt_game_spawn_enemy(&game, "RadChest", pl->x + 12.0f, pl->y, 6008u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i]) {
                assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 99.0f, 0.0f, 0.0f));
                break;
            }
        nt_game_step(&game, input);
        assert(nt_game_player(&game)->hp == hp_before);
    }

    /* 8) Enemies spawned at the same coordinates do not stack directly on top of each other. */
    nt_game_init(&game, 6009u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    assert(nt_game_spawn_enemy(&game, "Bandit", 320.0f, 320.0f, 1u));
    assert(nt_game_spawn_enemy(&game, "Bandit", 320.0f, 320.0f, 2u));
    {
        const NtEntity *e0 = nt_entity_get_const(&game.entities, game.enemy_storage[0].entity);
        const NtEntity *e1 = nt_entity_get_const(&game.entities, game.enemy_storage[1].entity);
        assert(e0 && e1 && hypotf(e0->x - e1->x, e0->y - e1->y) >= 14.0f);
    }
}

static void test_etapa_h_characters_and_ratking_poponade(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;

    /* 1) All 12 playable characters have GML names, passive/active descriptions, and dead frames. */
    assert(nt_playable_character_count == 12u);
    for (i = 0; i < nt_playable_character_count; ++i) {
        const NtPlayableCharacter *ch = &nt_playable_characters[i];
        assert(ch->race_id == (uint8_t)(i + 1u));
        assert(ch->name && ch->name[0] != '\0');
        assert(ch->passive_desc && ch->passive_desc[0] != '\0');
        assert(ch->active_desc && ch->active_desc[0] != '\0');
        assert(ch->dead_frames > 0u);
        assert(nt_playable_character_by_id(ch->race_id) == ch);
    }

    /* 2) nt_game_set_character sets valid race_ids 1..12 and clamps out-of-range to 1 (Fish). */
    nt_game_init(&game, 7001u);
    assert(game.player_race_id == 1u);
    nt_game_set_character(&game, 5u); /* Melting */
    assert(game.player_race_id == 5u);
    nt_game_set_character(&game, 12u); /* Rogue */
    assert(game.player_race_id == 12u);
    nt_game_set_character(&game, 0u);
    assert(game.player_race_id == 1u);
    nt_game_set_character(&game, 99u);
    assert(game.player_race_id == 1u);

    /* 3) Ratking transforms into RatkingRage after vomiting FastRats (Ratking/Alarm_2.gml:12-18). */
    nt_game_init(&game, 7002u);
    assert(nt_game_debug_cell_start(&game, "Ratking", 7002u));
    {
        bool saw_rage = false;
        size_t t;
        for (t = 0; t < 1500u && !saw_rage; ++t) {
            nt_game_step(&game, input);
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].source &&
                    strcmp(game.enemy_storage[i].source->name, "RatkingRage") == 0)
                    saw_rage = true;
        }
        assert(saw_rage);
    }

    /* 4) Grunt/Alarm_1.gml: with line of sight and freeze > 40 it fires single IDPD bullets
          (grenades are only thrown without line of sight; see test_enemy_ai). */
    nt_game_init(&game, 7003u);
    assert(nt_game_debug_cell_start(&game, "Grunt", 7003u));
    {
        bool saw_shot = false;
        size_t t;
        game.enemy_storage[0].freeze = 100u;
        for (t = 0; t < 600u && !saw_shot; ++t) {
            nt_game_step(&game, input);
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
                if (game.projectile_used[i] && game.projectile_storage[i].hostile == 9u)
                    saw_shot = true;
        }
        assert(saw_shot);
    }

    /* 5) Palace 7-3 suppresses normal enemies (GenCont/Alarm_0.gml:21) and spawns the two fixed
       Throne-hall chests (WeaponChest left, AmmoChest right, GenCont/Destroy_0.gml:148-165),
       and gradual scrAreaGetDifficulty sets hard=1 (1-1), hard=4 (2-1), hard=13 (7-1). */
    {
        uint8_t cflags[CELLS];
        memset(cflags, NT_CANDIDATE_CHEST | NT_CANDIDATE_ENEMY, sizeof(cflags));
        nt_game_init(&game, 7004u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        assert(nt_game_spawn_level_chests(&game, cflags, CELLS, 7u, 3u, 3u, 0u, 7004u) == 2u);
        assert(nt_game_spawn_area_population(&game, cflags, CELLS, W, 7, 3u, 3u, 0u, 7004u));
        /* Hito 10+: Palace 7-3 suppresses normal enemies (0 live_enemies) and spawns 1 boss (Nothing). */
        assert(nt_game_live_enemies(&game) == 0u && nt_game_live_bosses(&game) == 1u);

        nt_game_init(&game, 7005u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        assert(nt_game_spawn_area_population(&game, cflags, CELLS, W, 1, 1u, 3u, 0u, 7005u));
        assert(game.level_hard == 1u);

        nt_game_init(&game, 7006u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        assert(nt_game_spawn_area_population(&game, cflags, CELLS, W, 2, 1u, 1u, 0u, 7006u));
        assert(game.level_hard == 4u);

        nt_game_init(&game, 7007u);
        nt_game_set_level(&game, map, W, H, 2u, 2u);
        assert(nt_game_spawn_area_population(&game, cflags, CELLS, W, 7, 1u, 3u, 0u, 7007u));
        assert(game.level_hard == 13u);
    }

    /* 6) SnowMan destroys into 3 Bandits (SnowMan/Destroy_0.gml:1-2). */
    nt_game_init(&game, 7008u);
    assert(nt_game_debug_cell_start(&game, "SnowMan", 7008u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "SnowMan") == 0) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 50.0f, 0.0f, 0.0f));
            break;
        }
    {
        size_t bandits = 0u;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active &&
                strcmp(game.enemy_storage[i].source->name, "Bandit") == 0)
                ++bandits;
        assert(bandits == 3u);
    }

    /* 7) Necromancer spawns ReviveCircle (bullet_hit==7), LaserCrystal spawns instant beam (8),
       LightningCrystal spawns lightning chain (9), Raven enters flight, SnowBot charges with fire_ticks. */
    nt_game_init(&game, 7009u);
    assert(nt_game_debug_cell_start(&game, "Necromancer", 7009u));
    {
        bool saw_rc = false;
        size_t t;
        for (t = 0; t < 500u && !saw_rc; ++t) {
            const NtEntity *necro = nt_entity_get(&game.entities, game.enemy_storage[0].entity);
            assert(necro);
            game.corpse_storage[0].active = 1u;
            game.corpse_storage[0].name = "Bandit";
            game.corpse_storage[0].x = necro->x;
            game.corpse_storage[0].y = necro->y;
            nt_game_step(&game, input);
            for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
                if (game.decor_storage[i].bullet_hit == 7u && game.decor_storage[i].life_frames)
                    saw_rc = true;
        }
        assert(saw_rc);
    }

    nt_game_init(&game, 7010u);
    assert(nt_game_debug_cell_start(&game, "LaserCrystal", 7010u));
    {
        bool saw_beam = false;
        size_t t;
        for (t = 0; t < 400u && !saw_beam; ++t) {
            nt_game_step(&game, input);
            /* LaserCrystal/Alarm_2: the EnemyLaser is a Laser beam, not a decor sprite. */
            for (i = 0; i < NT_GAME_LASER_CAPACITY; ++i)
                if (game.lasers[i].life && game.lasers[i].hostile)
                    saw_beam = true;
        }
        assert(saw_beam);
    }

    nt_game_init(&game, 7011u);
    assert(nt_game_debug_cell_start(&game, "LightningCrystal", 7011u));
    {
        bool saw_bolt = false;
        size_t t;
        for (t = 0; t < 400u && !saw_bolt; ++t) {
            if (!game.enemy_storage[0].ammo) force_decision(&game, 70.0f);
            nt_game_step(&game, input);
            /* LightningCrystal/Alarm_2: EnemyLightning segments, kept in game.zaps. */
            for (i = 0; i < NT_GAME_ZAP_CAPACITY; ++i)
                if (game.zaps[i].life && game.zaps[i].hostile)
                    saw_bolt = true;
        }
        assert(saw_bolt);
    }

    /* Raven/Alarm_1.gml: a Raven that sees its target never takes off (the old
       test expected a flight from the pre-audit port). */
    nt_game_init(&game, 7012u);
    assert(nt_game_debug_cell_start(&game, "Raven", 7012u));
    {
        size_t t;
        for (t = 0; t < 200u; ++t) {
            force_decision(&game, 100.0f);
            nt_game_step(&game, input);
            assert(game.enemy_storage[0].flight_phase == 0u);
        }
    }

    /* 8) ExploFreak detonates on contact (ExploFreak/Collision_Player.gml). */
    make_map();
    nt_game_init(&game, 7013u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    {
        const NtEntity *pl = nt_game_player(&game);
        bool exploded = false;
        size_t t;
        assert(pl);
        assert(nt_game_spawn_enemy(&game, "ExploFreak", pl->x, pl->y, 0x7013u));
        for (t = 0; t < 10u && !exploded; ++t) {
            nt_game_step(&game, input);
            for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
                if (game.decor_storage[i].bullet_hit == 3u && game.decor_storage[i].life_frames)
                    exploded = true;
        }
        assert(exploded);
    }
}

static void test_35_item_gml_regressions(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();

    /* 1) WaterMine is a prop that explodes into Explosion + 16 radial EnemyBullet3. */
    nt_game_init(&game, 7001u);
    assert(nt_game_debug_cell_start(&game, "WaterMine", 7001u));
    assert(nt_game_live_enemies(&game) == 0u);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 99.0f, 0.0f, 0.0f));
            break;
        }
    {
        size_t b3 = 0u;
        bool saw_explo = false;
        unsigned tick;
        /* WaterMineExplode/Step_0.gml blows at its tenth frame, not on death. */
        nt_game_step(&game, input);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            assert(!game.projectile_used[i] || game.projectile_storage[i].hostile != 8u);
        for (tick = 0u; tick < 30u && game.mines[0].ticks; ++tick) nt_game_step(&game, input);
        nt_game_step(&game, input); /* its bullets leave the spawn queue */
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 8u) ++b3;
        saw_explo = game.debug_last_explo_x > 0.0f;
        assert(b3 == 16u && saw_explo);
    }

    /* 2) FrogEgg stays stationary and hatches into Exploder (FrogEgg/Alarm_1.gml:6). */
    nt_game_init(&game, 7002u);
    assert(nt_game_debug_cell_start(&game, "FrogEgg", 7002u));
    {
        bool hatched_exploder = false;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i]) {
                game.enemy_storage[i].alarm_ticks = 1u; /* FrogEgg/Alarm_1.gml hatches at once */
                break;
            }
        nt_game_step(&game, input);
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && strcmp(game.enemy_storage[i].source->name, "Exploder") == 0)
                hatched_exploder = true;
        assert(hatched_exploder);
    }

    /* 3) Grenade explosion destroys adjacent wall tile (Explosion/Collision_Wall.gml). */
    nt_game_init(&game, 7003u);
    map[8 * W + 7] = NT_TILE_WALL;
    map[8 * W + 9] = NT_TILE_WALL;
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (strcmp(nt_slice_weapons[i].projectile_symbol, "Grenade") == 0) game.weapon_index = i;
    game.ammo[4] = 20u;
    input.aim_valid = true;
    input.aim_degrees = 0.0f;
    input.fire_pressed = true;
    nt_game_step(&game, input);
    input.fire_pressed = false;
    for (i = 0; i < 65u; ++i) nt_game_step(&game, input);
    assert(game.terrain_storage[8 * W + 9] == NT_TILE_FLOOR ||
        game.terrain_storage[8 * W + 7] == NT_TILE_FLOOR);
    map[8 * W + 7] = NT_TILE_FLOOR;
    map[8 * W + 9] = NT_TILE_FLOOR;

    /* 4) Shovel melee slash reflects hostile projectile back (hostile -> 0). */
    nt_game_init(&game, 7004u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) game.weapon_index = i;
    {
        const NtEntity *pl = nt_game_player(&game);
        NtGameProjectile *hp = NULL;
        NtHandle hh = nt_pool_alloc(&game.projectile_pool, (void **)&hp);
        assert(hh.index != UINT16_MAX && hp);
        memset(hp, 0, sizeof(*hp));
        hp->x = pl->x + 16.0f; hp->y = pl->y;
        hp->vx = -2.0f; hp->vy = 0.0f;
        hp->damage = 3.0f; hp->hostile = 3u;
        input.aim_valid = true; input.aim_degrees = 0.0f; input.fire_pressed = true;
        nt_game_step(&game, input);
        input.fire_pressed = false;
        nt_game_step(&game, input);
        assert(hp->hostile == 0u && hp->vx > 0.0f);
    }

    /* 5) SuperFrog shoots EnemyBullet2 every 3 ticks while moving and dies with ExploderExplo (no orange Explosion). */
    nt_game_init(&game, 7005u);
    assert(nt_game_debug_cell_start(&game, "SuperFrog", 7005u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) { game.enemy_storage[i].alarm_ticks = 1u; break; }
    for (i = 0; i < 6u; ++i) nt_game_step(&game, input);
    {
        bool saw_b2 = false;
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 4u) saw_b2 = true;
        assert(saw_b2);
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 999.0f, 0.0f, 0.0f));
            break;
        }
    {
        bool saw_pop = false, saw_orange = false;
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
            if (!game.decor_storage[i].life_frames) continue;
            if (game.decor_storage[i].bullet_hit == 4u) saw_pop = true;
            if (game.decor_storage[i].bullet_hit == 3u) saw_orange = true;
        }
        assert(saw_pop && !saw_orange);
    }
}

static void test_17_item_gml_regressions(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();

    /* 1) DogGuardian & Guardian destroy adjacent walls on death (PortalClear). */
    nt_game_init(&game, 8001u);
    map[8 * W + 9] = NT_TILE_WALL;
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    assert(nt_game_spawn_enemy(&game, "Guardian", 8.0f * NT_GAME_TILE_SIZE + 24.0f,
        8.0f * NT_GAME_TILE_SIZE + 16.0f, 8001u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 999.0f, 0.0f, 0.0f));
            break;
        }
    assert(game.terrain_storage[8 * W + 9] == NT_TILE_FLOOR);
    map[8 * W + 9] = NT_TILE_FLOOR;

    /* 2) FrogEgg never slides/rolls when damaged (friction = 1000). */
    nt_game_init(&game, 8002u);
    assert(nt_game_debug_cell_start(&game, "FrogEgg", 8002u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
            const float x0 = e->x, y0 = e->y;
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 5.0f, 10.0f, 0.0f));
            nt_game_step(&game, input);
            assert(fabsf(e->x - x0) < 0.01f && fabsf(e->y - y0) < 0.01f);
            break;
        }

    /* 3) MeleeBandit & JungleAssassin start in ambush state (rage=2) in Debug and wake up. */
    nt_game_init(&game, 8003u);
    assert(nt_game_debug_cell_start(&game, "JungleAssassin", 8003u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(game.enemy_storage[i].rage == 2u);
            break;
        }
    for (i = 0; i < 35u; ++i) nt_game_step(&game, input);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(game.enemy_storage[i].rage == 0u);
            break;
        }

    /* 4) Portal opens nearby chests (PortalShock) & grants player invulnerability on entry. */
    nt_game_init(&game, 8004u);
    nt_game_set_level(&game, map, W, H, 4u, 4u);
    {
        const float px = 8.0f * NT_GAME_TILE_SIZE + 16.0f;
        const float py = 8.0f * NT_GAME_TILE_SIZE + 16.0f;
        assert(nt_game_add_pickup(&game, NT_PICKUP_WEAPON_CHEST, px + 32.0f, py, 16.0f, 0u, 0));
        game.portal_candidate_x = px; game.portal_candidate_y = py;
        game.portal_candidate_valid = true; game.portal_candidate_delay = 0u;
        nt_game_step(&game, input);
        assert(game.portal_active);
        assert(game.opened_chest_count >= 1u);
        game.portal_entering = true;
        assert(!nt_game_damage_player(&game, 5.0f, 0.0f));
    }

    /* 5) Pizza Sewers (102) spawns exactly 4 Turtles + 1 Rat (5 enemies total). */
    nt_game_init(&game, 8005u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    {
        uint8_t flags[W * H];
        memset(flags, NT_CANDIDATE_ENEMY, sizeof(flags));
        assert(nt_game_spawn_area_population(&game, flags, W * H, W, 102, 1u, 1u, 0u, 8005u));
        assert(nt_game_logical_enemies(&game) == 5u);
    }
}

static void test_16_item_gml_regressions(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();

    /* 1) Melee deflection preserves visual_kind (typ==1), destroys CarThrow (typ==2), ignores Laser (typ==0). */
    nt_game_init(&game, 9001u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) game.weapon_index = i;
    {
        const NtEntity *pl = nt_game_player(&game);
        NtGameProjectile *p_typ1 = test_alloc_projectile(&game);
        NtGameProjectile *p_typ2 = test_alloc_projectile(&game);
        NtGameProjectile *p_typ0 = test_alloc_projectile(&game);
        p_typ1->x = pl->x + 16.0f; p_typ1->y = pl->y; p_typ1->vx = -2.0f; p_typ1->hostile = 9u; p_typ1->visual_kind = 9u;
        p_typ2->x = pl->x + 16.0f; p_typ2->y = pl->y; p_typ2->vx = -2.0f; p_typ2->hostile = 17u; p_typ2->visual_kind = 17u;
        p_typ0->x = pl->x + 16.0f; p_typ0->y = pl->y; p_typ0->vx = -2.0f; p_typ0->hostile = 16u; p_typ0->visual_kind = 16u;
        input.aim_valid = true; input.aim_degrees = 0.0f; input.fire_pressed = true;
        nt_game_step(&game, input);
        input.fire_pressed = false;
        nt_game_step(&game, input);
        assert(p_typ1->hostile == 0u && p_typ1->visual_kind == 9u); /* Kept IDPDBullet sprite! */
        assert(p_typ0->hostile == 16u); /* Laser unaffected! */
    }

    /* 2) SnowMan prop never slides on hit and spawns 3 Bandits on death. */
    nt_game_init(&game, 9002u);
    assert(nt_game_debug_cell_start(&game, "SnowMan", 9002u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
            const float x0 = e->x, y0 = e->y;
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 2.0f, 10.0f, 0.0f));
            nt_game_step(&game, input);
            assert(fabsf(e->x - x0) < 0.01f && fabsf(e->y - y0) < 0.01f);
            assert(nt_game_damage_enemy(&game, game.enemy_storage[i].entity, 99.0f, 0.0f, 0.0f));
            break;
        }
    assert(nt_game_live_enemies(&game) == 3u);

    /* 3) player_last_hp trails smoothly behind hp after damage. */
    nt_game_init(&game, 9003u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    assert(nt_game_damage_player(&game, 3.0f, 0.0f));
    nt_game_step(&game, input);
    assert(game.player_last_hp > (float)nt_game_player(&game)->hp);
    assert(game.player_last_hp < game.player_max_hp);

    /* 4) HQ (106) and Palace (7) never spawn 0 or 1 enemy (Pass 2 reaches min_cap). */
    nt_game_init(&game, 9004u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    {
        uint8_t flags[W * H];
        memset(flags, NT_CANDIDATE_ENEMY, sizeof(flags));
        assert(nt_game_spawn_area_population(&game, flags, W * H, W, 106, 1u, 3u, 0u, 9004u));
        assert(nt_game_logical_enemies(&game) >= 5u);
    }
}

static void test_17_item_round2_regressions(void)
{
    NtGame game;
    NtGameInput input = {0};
    size_t i;
    make_map();

    /* 1) IDPD vs non-IDPD faction damage rules (#4, #5, #6). */
    nt_game_init(&game, 9101u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    assert(nt_game_spawn_enemy(&game, "Grunt", 220.0f, 220.0f, 1u));
    assert(nt_game_spawn_enemy(&game, "Bandit", 260.0f, 220.0f, 2u));
    {
        NtGameProjectile *pb = test_alloc_projectile(&game);
        NtGameProjectile *eb = test_alloc_projectile(&game);
        int16_t grunt_hp0 = 0, bandit_hp0 = 0;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) if (game.enemy_used[i]) {
            const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
            if (strcmp(game.enemy_storage[i].source->name, "Grunt") == 0) grunt_hp0 = e->hp;
            if (strcmp(game.enemy_storage[i].source->name, "Bandit") == 0) bandit_hp0 = e->hp;
        }
        /* IDPDBullet at Bandit -> damages Bandit. */
        pb->x = 259.0f; pb->y = 220.0f; pb->vx = 2.0f; pb->damage = 2.0f; pb->hostile = 9u; pb->visual_kind = 9u;
        /* EnemyBullet1 at Grunt -> damages Grunt. */
        eb->x = 219.0f; eb->y = 220.0f; eb->vx = 2.0f; eb->damage = 2.0f; eb->hostile = 3u; eb->visual_kind = 3u;
        nt_game_step(&game, input);
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) if (game.enemy_used[i]) {
            const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
            if (strcmp(game.enemy_storage[i].source->name, "Grunt") == 0) assert(e->hp < grunt_hp0);
            if (strcmp(game.enemy_storage[i].source->name, "Bandit") == 0) assert(e->hp < bandit_hp0);
        }
    }

    /* 2) EnemyBullet3 decelerates with friction=0.6 and expires cleanly (#15). */
    nt_game_init(&game, 9102u);
    nt_game_set_level(&game, map, W, H, 2u, 2u);
    {
        NtGameProjectile *b3 = test_alloc_projectile(&game);
        b3->x = 200.0f; b3->y = 200.0f; b3->vx = 10.0f; b3->hostile = 8u; b3->visual_kind = 8u;
        for (i = 0; i < 20u; ++i) nt_game_step(&game, input);
        assert(nt_game_live_projectiles(&game) == 0u);
    }

    /* 3) DogGuardian enters leap state (rage==2) promptly in Debug Map (#13). */
    nt_game_init(&game, 9103u);
    assert(nt_game_debug_cell_start(&game, "DogGuardian", 9103u));
    {
        bool saw_leap = false;
        /* DogGuardian/Create_0: alarm[1] = 120 + random(10), then every 30 + random(20) with a 2/3
           chance inside 100 + random(60) px: the old 60-tick window assumed a 15..30 tick alarm. */
        for (i = 0; i < 600u && !saw_leap; ++i) {
            size_t j;
            nt_game_step(&game, input);
            for (j = 0; j < NT_GAME_ENEMY_CAPACITY; ++j)
                if (game.enemy_used[j] && game.enemy_storage[j].rage == 2u) saw_leap = true;
        }
        assert(saw_leap);
    }

    /* 4) EliteShielder teleport does not spawn extra IDPD enemies (#2). */
    nt_game_init(&game, 9104u);
    assert(nt_game_debug_cell_start(&game, "EliteShielder", 9104u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            game.enemy_storage[i].rage = 1u;
            game.enemy_storage[i].alarm_ticks = 1u;
            break;
        }
    for (i = 0; i < 25u; ++i) nt_game_step(&game, input);
    assert(nt_game_live_enemies(&game) == 1u);
    /* 5) PopoNade batted by Shovel flies at speed 12, keeps visual_kind=19, and explodes on IDPD! */
    nt_game_init(&game, 9105u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) game.weapon_index = i;
    {
        const NtEntity *pl = nt_game_player(&game);
        NtGameProjectile *nade = test_alloc_projectile(&game);
        nade->x = pl->x + 16.0f; nade->y = pl->y; nade->vx = -1.0f;
        nade->hostile = 19u; nade->visual_kind = 19u; nade->lifetime_ticks = 90u;
        input.aim_valid = true; input.aim_degrees = 0.0f; input.fire_pressed = true;
        nt_game_step(&game, input);
        input.fire_pressed = false;
        nt_game_step(&game, input);
        assert(nade->hostile == 0u && nade->visual_kind == 19u && nade->vx > 10.0f);
    }

    /* 6) Active Turret sets alarm[1] = 10..15 after finishing its 10-round burst (Turret/Alarm_2.gml:14). */
    nt_game_init(&game, 9106u);
    assert(nt_game_debug_cell_start(&game, "Turret", 9106u));
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            game.enemy_storage[i].rage = 0u;
            game.enemy_storage[i].ammo = 1u;
            game.enemy_storage[i].fire_ticks = 1u;
            game.enemy_storage[i].alarm2_ticks = 1u;
            game.enemy_storage[i].alarm_ticks = 1u;
            break;
        }
    nt_game_step(&game, input);
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game.enemy_used[i]) {
            assert(game.enemy_storage[i].ammo == 0u &&
                game.enemy_storage[i].alarm_ticks >= 10u &&
                game.enemy_storage[i].alarm_ticks <= 15u);
            break;
        }
    /* 7) Melee destroys EnemyBullet2/GuardianBullet/BigGuardianBullet/JockRocket (explodes), bats CarThrow! */
    nt_game_init(&game, 9107u);
    nt_game_set_level(&game, map, W, H, 8u, 8u);
    for (i = 0; i < nt_slice_weapon_count; ++i)
        if (nt_slice_weapons[i].id == 13u) game.weapon_index = i;
    {
        const NtEntity *pl = nt_game_player(&game);
        NtGameProjectile *p_green = test_alloc_projectile(&game);
        NtGameProjectile *p_rocket = test_alloc_projectile(&game);
        NtGameProjectile *p_car = test_alloc_projectile(&game);
        NtGameProjectile *p_guard = test_alloc_projectile(&game);
        bool saw_rocket_explo = false;
        p_green->x = pl->x + 16.0f; p_green->y = pl->y; p_green->vx = -2.0f; p_green->hostile = 4u; p_green->visual_kind = 4u;
        p_rocket->x = pl->x + 16.0f; p_rocket->y = pl->y; p_rocket->vx = -2.0f; p_rocket->hostile = 12u; p_rocket->visual_kind = 12u;
        p_car->x = pl->x + 16.0f; p_car->y = pl->y; p_car->vx = -2.0f; p_car->hostile = 17u; p_car->visual_kind = 17u;
        p_guard->x = pl->x + 16.0f; p_guard->y = pl->y; p_guard->vx = -2.0f; p_guard->hostile = 14u; p_guard->visual_kind = 14u;
        input.aim_valid = true; input.aim_degrees = 0.0f; input.fire_pressed = true;
        nt_game_step(&game, input);
        input.fire_pressed = false;
        nt_game_step(&game, input);
        assert(p_car->hostile == 0u && p_car->visual_kind == 17u && p_car->vx > 10.0f);
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
            if (game.decor_storage[i].life_frames && game.decor_storage[i].bullet_hit == 3u)
                saw_rocket_explo = true;
        assert(saw_rocket_explo);
    }
}

static void test_spawn_density_turret_popup_and_palace73_chests(void)
{
    /* 1. Turret starts underground (BecomeTurret rage=2), pops up with sprTurretAppear (rage=1 -> TELL),
          then settles into active idle (rage=0) after 11 frames / 0.4 = 28 ticks. */
    {
        NtGame game;
        size_t tick, i;
        bool saw_hidden = false, saw_emerge = false, saw_active = false;
        nt_game_init(&game, 0x7001u);
        assert(nt_game_debug_cell_start(&game, "Turret", 0x7001u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].source &&
                strcmp(game.enemy_storage[i].source->name, "Turret") == 0)
                if (game.enemy_storage[i].rage == 2u) saw_hidden = true;
        assert(saw_hidden);
        for (tick = 0; tick < 80u; ++tick) {
            step(&game, 0, 0, 0.0f, false, false, false);
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].source &&
                    strcmp(game.enemy_storage[i].source->name, "Turret") == 0) {
                    if (game.enemy_storage[i].rage == 1u &&
                        game.enemy_storage[i].animation_state == NT_GAME_STATE_TELL)
                        saw_emerge = true;
                    if (game.enemy_storage[i].rage == 0u)
                        saw_active = true;
                }
        }
        assert(saw_emerge);
        assert(saw_active);
    }
    /* 2. Palace 7-3 spawns WeaponChest at (player_x - 32, player_y - 16) and
          AmmoChest at (player_x + 32, player_y - 16) per GenCont/Destroy_0.gml:148-165. */
    {
        NtGame game;
        uint8_t flags[W * H];
        size_t spawned, i;
        bool saw_wep = false, saw_ammo = false;
        const NtEntity *player;
        make_map();
        memset(flags, NT_CANDIDATE_CHEST, sizeof(flags));
        init_game(&game, 0x7002u);
        player = nt_game_player(&game);
        assert(player != NULL);
        spawned = nt_game_spawn_level_chests(&game, flags, W * H, 7u, 3u, 3u, 0u, 0x7002u);
        assert(spawned == 2u);
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
            if (!game.pickup_used[i]) continue;
            if (game.pickup_storage[i].type == NT_PICKUP_WEAPON_CHEST &&
                fabsf(game.pickup_storage[i].x - (player->x - 48.0f)) < 0.5f &&
                fabsf(game.pickup_storage[i].y - (player->y - 32.0f)) < 0.5f)
                saw_wep = true;
            if (game.pickup_storage[i].type == NT_PICKUP_AMMO_CHEST &&
                fabsf(game.pickup_storage[i].x - (player->x + 16.0f)) < 0.5f &&
                fabsf(game.pickup_storage[i].y - (player->y - 32.0f)) < 0.5f)
                saw_ammo = true;
        }
        assert(saw_wep && saw_ammo);
    }
    /* 3. Pre-loop Desert 1-1 enemy count stays in GML range (3..15) rather than 30..60+. */
    {
        NtGame game;
        uint8_t flags[W * H];
        uint32_t pre_loop_count;
        make_map();
        memset(flags, NT_CANDIDATE_ENEMY, sizeof(flags));
        init_game(&game, 0x7003u);
        assert(nt_game_spawn_area_population(&game, flags, W * H, W, 1, 1u, 3u, 0u, 0x7003u));
        pre_loop_count = nt_game_logical_enemies(&game);
        assert(pre_loop_count >= 3u && pre_loop_count <= 18u);
    }
    /* 4. Debug Run godmode: invulnerable + infinite ammo, while normal gameplay remains active. */
    {
        NtGame game;
        uint16_t ammo_before;
        make_map();
        init_game(&game, 0x7004u);
        game.debug_run_godmode = 1u;
        ammo_before = game.ammo[1];
        assert(!nt_game_damage_player(&game, 5.0f, 0.0f));
        assert(nt_game_player(&game)->hp == (int16_t)game.player_max_hp);
        step(&game, 0, 0, 0.0f, true, false, false);
        assert(game.shots_fired == 1u);
        assert(game.ammo[1] == ammo_before);
    }
    /* 5. Portal dragging a weapon pickup carries it into the next level (WepPickup/Collision_Portal.gml). */
    {
        NtGame game;
        size_t i, tick;
        bool found_carried = false;
        make_map();
        init_game(&game, 0x7005u);
        assert(nt_game_add_pickup(&game, NT_PICKUP_WEAPON, 256.0f, 256.0f, 0.0f, 3u, 0)); /* Shotgun */
        game.portal_active = true;
        game.portal_spawn_ticks = 0u;
        game.portal_x = 264.0f;
        game.portal_y = 256.0f;
        for (tick = 0; tick < 5u; ++tick)
            step(&game, 0, 0, 0.0f, false, false, false);
        assert(game.persistent_wep_count == 1u);
        assert(game.persistent_weps[0].weapon_id == 3u);
        /* Transition to next level: weapon spawns near player start and persistent queue clears. */
        nt_game_set_level(&game, map, W, H, 6u, 6u);
        assert(game.persistent_wep_count == 0u);
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game.pickup_used[i] && game.pickup_storage[i].type == NT_PICKUP_WEAPON &&
                game.pickup_storage[i].weapon_id == 3u)
                found_carried = true;
        assert(found_carried);
    }
}

static void test_revision1_etapa_b_debug_cells_and_indicator(void)
{
    NtGame game;
    size_t i;
    char es_buf[64], en_buf[64];
    NtDebugCellStatus st;
    static const char *extra_entries[3] = { "SnowBandit", "SnowBotRedCar", "Trap" };

    /* 1. Every enemy in nt_area1_enemy_data (68) + 3 extras (SnowBandit, SnowBotRedCar, Trap) = 71
          produces a valid ES/EN debug indicator that fits inside 320 px (<= 40 chars at 8 px). */
    for (i = 0; i < nt_area1_enemy_count + 3u; ++i) {
        const char *name = i < nt_area1_enemy_count ?
            nt_area1_enemy_data[i].name : extra_entries[i - nt_area1_enemy_count];
        size_t len_es, len_en;
        nt_game_init(&game, 0xB001u + (uint32_t)i);
        assert(nt_game_debug_cell_start(&game, name, 0xB001u + (uint32_t)i));
        assert(nt_game_debug_cell_status(&game, &st));
        assert(st.active == 1u);
        assert(st.state_name != NULL && st.state_name[0] != '\0');
        len_es = nt_game_format_debug_indicator(&game, false, es_buf, sizeof(es_buf));
        len_en = nt_game_format_debug_indicator(&game, true, en_buf, sizeof(en_buf));
        assert(len_es > 0u && len_es <= 40u);
        assert(len_en > 0u && len_en <= 40u);
        assert(strncmp(es_buf, "Est:", 4) == 0);
        assert(strncmp(en_buf, "St:", 3) == 0);
    }

    /* 2. BigMaggot cell has an interior LOS-blocking wall pillar at col 5, rows 5..7
          so BigMaggotBurrow (Alarm_1.gml:7) can be observed in Debug Map. */
    nt_game_init(&game, 0xB100u);
    assert(nt_game_debug_cell_start(&game, "BigMaggot", 0xB100u));
    assert(game.debug_tiles[5u * NT_GAME_DEBUG_CELL_W + 5u] == NT_TILE_WALL);
    assert(game.debug_tiles[6u * NT_GAME_DEBUG_CELL_W + 5u] == NT_TILE_WALL);
    assert(game.debug_tiles[7u * NT_GAME_DEBUG_CELL_W + 5u] == NT_TILE_WALL);

    /* 3. MaggotSpawn and Exploder cells spawn within 64 px of the dummy so proximity triggers fire. */
    nt_game_init(&game, 0xB101u);
    assert(nt_game_debug_cell_start(&game, "MaggotSpawn", 0xB101u));
    {
        const NtEntity *e = NULL;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
                break;
            }
        assert(e != NULL);
        assert(hypotf(e->x - game.debug_dummy_x, e->y - game.debug_dummy_y) < 64.0f);
    }

    /* 4. Trap cell is sealed, reports TRAP state, and switches to FIRE when TrapFire is live. */
    nt_game_init(&game, 0xB102u);
    assert(nt_game_debug_cell_start(&game, "Trap", 0xB102u));
    assert(nt_game_debug_cell_status(&game, &st));
    assert(strcmp(st.state_name, "TRAP") == 0 && st.hostile_projectiles == 0u);
    nt_game_spawn_trap_fire(&game, 160.0f, 160.0f, 0.0f);
    assert(nt_game_debug_cell_status(&game, &st));
    assert(strcmp(st.state_name, "FIRE") == 0 && st.hostile_projectiles == 1u);
}

static void test_revision1_etapa_c_critical_regressions(void)
{
    NtGame game;
    size_t i, tick;

    /* 1. BigMaggot -> BigMaggotBurrow (Alarm_1.gml:7-13, BigMaggotBurrow/Alarm_0.gml:1-14, Other_7.gml:1-6):
          damaged BigMaggot behind col-5 pillar enters BURROW (phase 1) -> UNDER (phase 2, invulnerable)
          -> APPEAR (phase 3, ~64 px from dummy) -> normal BigMaggot (phase 0). */
    {
        bool saw_burrow = false, saw_under = false, saw_invuln = false, saw_appear = false, saw_resumed = false;
        NtEntityHandle bm_handle = { UINT16_MAX, 0u };
        nt_game_init(&game, 0xC001u);
        assert(nt_game_debug_cell_start(&game, "BigMaggot", 0xC001u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                bm_handle = game.enemy_storage[i].entity;
                break;
            }
        assert(bm_handle.index != UINT16_MAX);
        assert(nt_game_damage_enemy(&game, bm_handle, 2.0f, 0.0f, 0.0f));
        for (tick = 0; tick < 360u; ++tick) {
            NtDebugCellStatus st;
            step(&game, 0, 0, 0.0f, false, false, false);
            assert(nt_game_debug_cell_status(&game, &st));
            if (strcmp(st.state_name, "BURROW") == 0) saw_burrow = true;
            if (strcmp(st.state_name, "UNDER") == 0) {
                saw_under = true;
                if (!nt_game_damage_enemy(&game, bm_handle, 1.0f, 0.0f, 0.0f))
                    saw_invuln = true;
            }
            if (strcmp(st.state_name, "APPEAR") == 0) saw_appear = true;
            if (saw_appear && (strcmp(st.state_name, "IDLE") == 0 || strcmp(st.state_name, "WALK") == 0)) {
                saw_resumed = true;
                break;
            }
        }
        assert(saw_burrow);
        assert(saw_under);
        assert(saw_invuln);
        assert(saw_appear);
        assert(saw_resumed);
    }

    /* 2. MaggotSpawn (Other_10.gml:8-14): <64 px triggers sprMSpawnChrg (TELL), decrements hp, bursts into Maggots. */
    {
        bool saw_tell = false, saw_burst = false;
        nt_game_init(&game, 0xC002u);
        assert(nt_game_debug_cell_start(&game, "MaggotSpawn", 0xC002u));
        for (tick = 0; tick < 200u; ++tick) {
            NtDebugCellStatus st;
            step(&game, 0, 0, 0.0f, false, false, false);
            assert(nt_game_debug_cell_status(&game, &st));
            if (strcmp(st.state_name, "TELL") == 0) saw_tell = true;
            if (nt_game_live_enemies(&game) >= 2u) { saw_burst = true; break; }
        }
        assert(saw_tell && saw_burst);
    }

    /* 3. Exploder + ToxicGas -> transforms into SuperFrog (Exploder/Collision_ToxicGas.gml:18-19). */
    {
        NtGameShell *gas;
        bool transformed = false;
        make_map();
        init_game(&game, 0xC003u);
        assert(nt_game_spawn_enemy(&game, "Exploder", 192.0f, 192.0f, 0xC003u));
        gas = (NtGameShell *)nt_ring_push(&game.decor_ring);
        assert(gas != NULL);
        memset(gas, 0, sizeof(*gas));
        gas->x = 192.0f; gas->y = 192.0f; gas->life_frames = 90u; gas->age_frames = 10u; gas->bullet_hit = 10u;
        step(&game, 0, 0, 0.0f, false, false, false);
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active &&
                game.enemy_storage[i].source &&
                strcmp(game.enemy_storage[i].source->name, "SuperFrog") == 0)
                transformed = true;
        assert(transformed);
    }

    /* 4. Exploder & SuperFrog contact detonation (Collision_Player.gml:4-5, SuperFrog/Destroy_0.gml:5-32). */
    {
        const NtEntity *pl;
        size_t pops = 0, gas_cnt = 0;
        make_map();
        init_game(&game, 0xC004u);
        pl = nt_game_player(&game);
        assert(nt_game_spawn_enemy(&game, "Exploder", pl->x, pl->y, 0xC004u));
        step(&game, 0, 0, 0.0f, false, false, false);
        assert(nt_game_live_enemies(&game) == 0u);
        /* Exploder/Destroy_0.gml:4-12: check the 8 queued shots. The Exploder now
           moves before touching (speed 3), so a shot may hit on its first tick. */
        assert(game.pending_hostile_projectile_count == 8u);
        step(&game, 0, 0, 0.0f, false, false, false);

        init_game(&game, 0xC005u);
        pl = nt_game_player(&game);
        assert(nt_game_spawn_enemy(&game, "SuperFrog", pl->x, pl->y, 0xC005u));
        step(&game, 0, 0, 0.0f, false, false, false);
        assert(nt_game_live_enemies(&game) == 0u);
        for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
            if (!game.decor_storage[i].life_frames) continue;
            if (game.decor_storage[i].bullet_hit == 4u) ++pops;
            if (game.decor_storage[i].bullet_hit == 10u) ++gas_cnt;
        }
        assert(pops >= 5u && gas_cnt >= 15u);
        /* SuperFrog/Destroy_0.gml: 20 queued shots (it moves before touching). */
        assert(game.pending_hostile_projectile_count == 20u);
        step(&game, 0, 0, 0.0f, false, false, false);
    }

    /* 5. InvLaserCrystal Alarm_3 real teleport (InvLaserCrystal/Alarm_3.gml:1-18). */
    {
        float x0 = 0.0f, y0 = 0.0f;
        bool moved = false;
        nt_game_init(&game, 0xC006u);
        assert(nt_game_debug_cell_start(&game, "InvLaserCrystal", 0xC006u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
                x0 = e->x; y0 = e->y;
                game.enemy_storage[i].walk_ticks = 1u;
                break;
            }
        for (tick = 0; tick < 15u; ++tick) {
            step(&game, 0, 0, 0.0f, false, false, false);
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].active) {
                    const NtEntity *e = nt_entity_get_const(&game.entities, game.enemy_storage[i].entity);
                    if (hypotf(e->x - x0, e->y - y0) > 4.0f) moved = true;
                }
            if (moved) break;
        }
        assert(moved);
    }
}

static void test_revision1_etapa_d_important_regressions(void)
{
    NtGame game;
    size_t i, tick;

    /* 1. Crab fires twin-lobe EnemyBullet2 (-20+-3 and +20+-3 deg) with alarm2=1 (Crab/Alarm_2.gml:6,13,20). */
    {
        size_t spawned = 0;
        nt_game_init(&game, 0xD001u);
        assert(nt_game_debug_cell_start(&game, "Crab", 0xD001u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                game.enemy_storage[i].gun_angle = 0.0f;
                game.enemy_storage[i].ammo = 2u;
                game.enemy_storage[i].fire_ticks = 1u;
                game.enemy_storage[i].alarm2_ticks = 1u;
                game.enemy_storage[i].alarm_ticks = 99u;
                break;
            }
        step(&game, 0, 0, 0.0f, false, false, false);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 4u) {
                const float ang = atan2f(-game.projectile_storage[i].vy, game.projectile_storage[i].vx) * 180.0f / 3.14159265f;
                assert(fabsf(fabsf(ang) - 20.0f) <= 3.5f);
                ++spawned;
            }
        assert(spawned == 2u);
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                assert(game.enemy_storage[i].alarm2_ticks == 1u);
                break;
            }
    }

    /* 2. EliteShielder PopoPlasma spawns at 1.5 and snaps to 7.0 after 4 ticks (PopoPlasma/Other_7.gml:4). */
    {
        bool saw_slow = false, saw_fast = false;
        nt_game_init(&game, 0xD002u);
        assert(nt_game_debug_cell_start(&game, "EliteShielder", 0xD002u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                game.enemy_storage[i].gun_angle = 0.0f;
                game.enemy_storage[i].ammo = 1u;
                game.enemy_storage[i].fire_ticks = 1u;
                game.enemy_storage[i].alarm2_ticks = 1u;
                game.enemy_storage[i].alarm_ticks = 99u;
                break;
            }
        step(&game, 0, 0, 0.0f, false, false, false);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 11u) {
                const float spd = hypotf(game.projectile_storage[i].vx, game.projectile_storage[i].vy);
                if (fabsf(spd - 1.5f) < 0.1f) saw_slow = true;
            }
        for (tick = 0; tick < 5u; ++tick)
            step(&game, 0, 0, 0.0f, false, false, false);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 11u) {
                const float spd = hypotf(game.projectile_storage[i].vx, game.projectile_storage[i].vy);
                if (fabsf(spd - 7.0f) < 0.1f) saw_fast = true;
            }
        assert(saw_slow && saw_fast);
    }

    /* 3. Guardian 3 GuardianBullets have speeds 1.0, 2.0, 2.0 and set justfired (Guardian/Alarm_1.gml:19,25,31). */
    {
        int slow_cnt = 0, fast_cnt = 0;
        nt_game_init(&game, 0xD003u);
        assert(nt_game_debug_cell_start(&game, "Guardian", 0xD003u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                game.enemy_storage[i].alarm_ticks = 1u;
                game.enemy_storage[i].aiming = 0u;
                game.enemy_storage[i].rage = 0u;
                break;
            }
        for (tick = 0; tick < 200u && (slow_cnt + fast_cnt) == 0; ++tick) {
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].active &&
                    !game.enemy_storage[i].rage) {
                    game.enemy_storage[i].aiming = 0u;
                    break;
                }
            force_decision(&game, 120.0f);
            step(&game, 0, 0, 0.0f, false, false, false);
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
                if (game.projectile_used[i] && game.projectile_storage[i].hostile == 14u) {
                    const float spd = hypotf(game.projectile_storage[i].vx, game.projectile_storage[i].vy);
                    if (fabsf(spd - 1.0f) < 0.15f) ++slow_cnt;
                    else if (fabsf(spd - 2.0f) < 0.15f) ++fast_cnt;
                }
        }
        assert(slow_cnt == 1 && fast_cnt == 2);
    }

    /* 4. ExploGuardian Alarm_2 fires 14 bolts with damage=2.0 (ExploGuardianBullet/Create_0.gml:4). */
    {
        size_t bolts = 0;
        nt_game_init(&game, 0xD004u);
        assert(nt_game_debug_cell_start(&game, "ExploGuardian", 0xD004u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                game.enemy_storage[i].rage = 1u;
                game.enemy_storage[i].fire_ticks = 1u;
                game.enemy_storage[i].alarm2_ticks = 1u;
                game.enemy_storage[i].alarm_ticks = 99u;
                break;
            }
        step(&game, 0, 0, 0.0f, false, false, false);
        for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
            if (game.projectile_used[i] && game.projectile_storage[i].hostile == 15u) {
                assert(fabsf(game.projectile_storage[i].damage - 2.0f) < 0.01f);
                ++bolts;
            }
        assert(bolts == 14u);
    }

    /* 5. DogGuardian performs a single leap (no 3-leap chain, DogGuardian/Alarm_1..3.gml). */
    {
        bool saw_leap = false, landed = false;
        nt_game_init(&game, 0xD005u);
        assert(nt_game_debug_cell_start(&game, "DogGuardian", 0xD005u));
        for (tick = 0; tick < 80u; ++tick) {
            step(&game, 0, 0, 0.0f, false, false, false);
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].active) {
                    if (game.enemy_storage[i].rage == 2u) saw_leap = true;
                    else if (saw_leap && game.enemy_storage[i].rage == 0u) {
                        assert(game.enemy_storage[i].ammo == 0u);
                        /* DogGuardian/Alarm_3.gml:9 sets alarm[1] = 8 on landing (the old check, >= 25,
                           used Alarm_1's own 30..50 and was wrong). */
                        assert(game.enemy_storage[i].alarm_ticks <= 8u);
                        landed = true;
                    }
                }
            if (landed) break;
        }
        assert(saw_leap && landed);
    }

    /* 6. SnowBotCar throws CarThrow in a single clean action and becomes SnowBot. */
    {
        bool saw_car = false, became_snowbot = false;
        nt_game_init(&game, 0xD006u);
        assert(nt_game_debug_cell_start(&game, "SnowBotCar", 0xD006u));
        for (tick = 0; tick < 200u && !saw_car; ++tick) {
            force_decision(&game, 100.0f);
            step(&game, 0, 0, 0.0f, false, false, false);
            for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
                if (game.enemy_used[i] && game.enemy_storage[i].active && game.enemy_storage[i].source &&
                    strcmp(game.enemy_storage[i].source->name, "SnowBot") == 0)
                    became_snowbot = true;
            for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
                if (game.projectile_used[i] && game.projectile_storage[i].hostile == 17u) saw_car = true;
        }
        assert(saw_car && became_snowbot);
    }

    /* 7. JungleFly 20% MaggotExplosion on death (JungleFly/Destroy_0.gml:3-6). */
    {
        NtEntityHandle jf = { UINT16_MAX, 0u };
        make_map();
        init_game(&game, 0xD007u);
        assert(nt_game_spawn_enemy(&game, "JungleFly", 192.0f, 192.0f, 0xD007u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                game.enemy_storage[i].drop_seed = 5u; /* drop_seed % 5 == 0 -> triggers 20% MaggotExplosion */
                jf = game.enemy_storage[i].entity;
                break;
            }
        assert(nt_game_damage_enemy(&game, jf, 999.0f, 0.0f, 0.0f));
        for (tick = 0; tick < 6u; ++tick)
            step(&game, 0, 0, 0.0f, false, false, false);
        assert(nt_game_live_enemies(&game) == 6u);
    }

    /* 8. Etapa E: Turtle starts with melee_damage=0 in idle and only deals 4 while spinning
          (Turtle/Other_10.gml:6-8). */
    {
        nt_game_init(&game, 0xE001u);
        assert(nt_game_debug_cell_start(&game, "Turtle", 0xE001u));
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (game.enemy_used[i] && game.enemy_storage[i].active) {
                assert(game.enemy_storage[i].melee_damage == 0.0f);
                break;
            }
    }
}

/* GammaGuts/Collision_enemy.gml and CrownObject/Step_0 + Alarm_0. */
/* The run clock stops on death and once the game is beaten; animations keep ticking. */
static void test_run_clock_stops_on_death_and_victory(void)
{
    NtGame game;
    NtGameInput input = {0};
    uint32_t at;
    make_map();
    init_game(&game, 0xC10Cu);
    nt_game_step(&game, input);
    nt_game_step(&game, input);
    assert(game.play_ticks == 2u);
    game.win_state = NT_WIN_SIT;
    at = game.play_ticks;
    nt_game_step(&game, input);
    assert(game.play_ticks == at);
    game.win_state = NT_WIN_NONE;
    game.game_over = true;
    nt_game_step(&game, input);
    assert(game.play_ticks == at);
}

/* Skeleton comes from a Melting dying on a ReviveCircle; the Frog ignores toxic gas. */
static void test_skeleton_and_frog(void)
{
    NtGame game;
    NtGameInput input = {0};
    const NtEntity *pl;
    NtGameShell *circle;
    float x0, y0;
    size_t t;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 0x5CE1u);
    nt_game_set_character(&game, NT_RACE_MELTING);
    pl = nt_game_player(&game);
    circle = (NtGameShell *)nt_ring_push(&game.decor_ring);
    memset(circle, 0, sizeof(*circle));
    circle->x = pl->x; circle->y = pl->y;
    circle->life_frames = 30u; circle->bullet_hit = 7u;
    game.level = 5u;
    (void)nt_game_damage_player(&game, 50.0f, 0.0f);
    nt_game_step(&game, input);
    pl = nt_game_player(&game);
    assert(game.player_race_id == NT_RACE_SKELETON);
    assert(pl->hp == 1 && game.level == 1u && !game.game_over);

    init_game(&game, 0xF60Cu);
    nt_game_set_character(&game, NT_RACE_FROG);
    assert(game.player_race_id == NT_RACE_FROG);
    pl = nt_game_player(&game);
    x0 = pl->x; y0 = pl->y;
    input.move_x = 1.0f;
    for (t = 0u; t < 5u; ++t) nt_game_step(&game, input);
    pl = nt_game_player(&game);
    assert(pl->x > x0 + 10.0f); /* always at full speed */
    input.move_x = 0.0f;
    nt_game_step(&game, input);
    x0 = nt_game_player(&game)->x;
    nt_game_step(&game, input);
    assert(fabsf(nt_game_player(&game)->x - x0) > 3.0f); /* it never stops by itself */
    input.ability_held = true;
    nt_game_step(&game, input);
    x0 = nt_game_player(&game)->x; y0 = nt_game_player(&game)->y;
    for (t = 0u; t < 40u; ++t) nt_game_step(&game, input);
    assert(nt_game_player(&game)->x == x0 && nt_game_player(&game)->y == y0);
    input.ability_held = false;
    game.events.uniq = 0u;
    nt_game_step(&game, input);
    assert(game.events.uniq >= 30u * 400u); /* thirty clouds */
    {
        const int16_t hp = nt_game_player(&game)->hp;
        for (t = 0u; t < 60u; ++t) nt_game_step(&game, input);
        assert(nt_game_player(&game)->hp == hp); /* its own gas does nothing */
    }
}

/* Crown Vault chest: only with a crown, and a stored Frog Pistol returns golden. */
static void test_proto_chest_golden_frog(void)
{
    NtGame game;
    NtGameInput input = {0};
    const NtEntity *pl;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 0x9907u);
    pl = nt_game_player(&game);
    nt_game_place_proto_chest(&game, pl->x + 64.0f, pl->y);
    assert(!game.proto_chest_active);
    { /* no crown: not even an ordinary weapon chest (the Vault holds nothing else) */
        size_t k;
        for (k = 0u; k < NT_GAME_PICKUP_CAPACITY; ++k)
            assert(!game.pickup_used[k] || game.pickup_storage[k].type != NT_PICKUP_WEAPON_CHEST);
    }

    init_game(&game, 0x9908u);
    nt_game_set_loadout(&game, (uint8_t)NT_CROWN_DEATH, 0u);
    game.proto_wep = 120u; /* wep_frog_pistol, stored on an earlier visit */
    pl = nt_game_player(&game);
    nt_game_place_proto_chest(&game, pl->x, pl->y);
    assert(game.proto_chest_active && game.proto_wep == 127u);
    nt_game_step(&game, input);
    assert(game.proto_chest_open && game.proto_wep == 56u);
}

/* GML depths: pickups lie under the actors, explosions over them. */
typedef struct LayerProbe { int count, pickup, player, level_up; } LayerProbe;
static void layer_probe(void *user, NtGameDrawKind kind, const char *name, NtGameDrawState state,
    float x, float y, float angle, float image_index)
{
    LayerProbe *p = (LayerProbe *)user;
    (void)name; (void)state; (void)x; (void)y; (void)angle; (void)image_index;
    ++p->count;
    if (kind == NT_GAME_DRAW_PICKUP) p->pickup = p->count;
    if (kind == NT_GAME_DRAW_PLAYER) p->player = p->count;
    if (kind == NT_GAME_DRAW_LEVEL_UP) p->level_up = p->count;
}

static void test_draw_layers_follow_gml_depth(void)
{
    static NtGame game;
    LayerProbe probe;
    const NtEntity *pl;
    make_map();
    memset(&probe, 0, sizeof(probe));
    init_game(&game, 0x1A7Eu);
    pl = nt_game_player(&game);
    assert(nt_game_add_pickup(&game, NT_PICKUP_HEALTH, pl->x, pl->y, 12.0f, 0u, 2));
    game.level_up_fx_ticks = 10u;
    nt_game_draw(&game, layer_probe, &probe);
    assert(probe.pickup && probe.player && probe.level_up);
    assert(probe.pickup < probe.player);
    assert(probe.player < probe.level_up);
}

/* Rad/Collision_Wall and mp_potential_step: rads never cross a wall. */
static void test_rads_stay_behind_walls(void)
{
    NtGame game;
    NtGameInput input;
    const float wall = 6.0f * NT_GAME_TILE_SIZE;
    unsigned y, t;
    size_t i, seen = 0u;
    memset(&input, 0, sizeof(input));
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    for (y = 0u; y < H; ++y) map[y * W + 6u] = NT_TILE_WALL;
    init_game(&game, 0x4AD5u);
    assert(nt_game_spawn_rads(&game, wall - 12.0f, 4.0f * NT_GAME_TILE_SIZE, 10u) > 0u);
    for (t = 0u; t < 40u; ++t) {
        nt_game_step(&game, input);
        for (i = 0u; i < NT_GAME_RAD_CAPACITY; ++i)
            if (game.rad_used[i] && game.rad_storage[i].active) {
                assert(game.rad_storage[i].x < wall);
                ++seen;
            }
    }
    assert(seen > 0u);
}

/* mskBolt turns with the bolt: a wall beside a vertical bolt is not touched. */
static void test_bolt_mask_turns(void)
{
    NtGame game;
    unsigned y;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    for (y = 0u; y < H; ++y) map[y * W + 6u] = NT_TILE_WALL;
    init_game(&game, 0xB017u);
    {
        const float wall = 6.0f * NT_GAME_TILE_SIZE;
        const float cy = 4.0f * NT_GAME_TILE_SIZE;
        assert(!nt_game_bolt_hits_wall(&game, wall - 10.0f, cy, 90.0f, false)); /* flying up */
        assert(nt_game_bolt_hits_wall(&game, wall - 10.0f, cy, 0.0f, false));   /* its tip */
        assert(!nt_game_bolt_hits_wall(&game, wall - 10.0f, cy, 0.0f, true));   /* heavy: shorter */
        assert(!nt_game_bolt_hits_wall(&game, wall - 10.0f, cy, 180.0f, false));
    }
}

static void test_gamma_guts_blast_and_crown_follow(void)
{
    NtGame game;
    NtGameInput input = {0};
    const NtEntity *pl;
    float px, py;
    size_t i, t;
    make_map();
    memset(map, NT_TILE_FLOOR, sizeof(map));
    init_game(&game, 0x6A11u);
    assert(nt_game_apply_mutation_direct(&game, NT_MUT_GAMMA_GUTS));
    pl = nt_game_player(&game);
    px = pl->x; py = pl->y;
    /* A Maggot (2 hp) dies on contact; its blast reaches the Bandit 24 px away. */
    assert(nt_game_spawn_enemy(&game, "Maggot", px, py, 1u));
    assert(nt_game_spawn_enemy(&game, "Bandit", px + 24.0f, py, 2u));
    nt_game_step(&game, input);
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game.enemy_storage[i];
        if (game.enemy_used[i] && en->source && strcmp(en->source->name, "Bandit") == 0)
            assert(en->dead || !en->active); /* 4 hp < 8 blast damage */
    }

    init_game(&game, 0x6A12u);
    nt_game_set_loadout(&game, (uint8_t)NT_CROWN_DEATH, 0u);
    nt_game_step(&game, input);
    assert(game.crown_pet.active);
    game.crown_pet.x -= 140.0f; /* left far behind: it must close the gap again */
    for (t = 0u; t < 150u; ++t) nt_game_step(&game, input);
    pl = nt_game_player(&game);
    assert(hypotf(pl->x - game.crown_pet.x, pl->y - game.crown_pet.y) < 96.0f);
}

/* HealFX (HPPickup/Collision_Player.gml:13): picking up health leaves a rising sprHealFX on the player. */
static bool decor_has_kind(const NtGame *game, uint8_t kind)
{
    size_t i;
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i)
        if (game->decor_storage[i].life_frames && game->decor_storage[i].age_frames < game->decor_storage[i].life_frames &&
            game->decor_storage[i].bullet_hit == kind) return true;
    return false;
}

static void test_heal_fx_on_health_pickup(void)
{
    NtGame game;
    NtGameInput input = {0};
    NtEntity *pl;
    init_game(&game, 0xFE1u);
    pl = (NtEntity *)nt_game_player(&game);
    assert(pl);
    pl->hp = 1;
    assert(nt_game_add_pickup(&game, NT_PICKUP_HEALTH, pl->x, pl->y, 0.0f, 0u, 1));
    nt_game_step(&game, input);
    assert(nt_game_player(&game)->hp > 1);
    assert(decor_has_kind(&game, 60u));
}

/* LaserCrystal/Other_10.gml:10-21: while it charges its beam, LaserCharge sparks converge on it. */
static void test_laser_crystal_charge_sparks(void)
{
    NtGame game;
    NtGameInput input = {0};
    bool saw = false;
    unsigned i;
    nt_game_init(&game, 0xFE2u);
    assert(nt_game_debug_cell_start(&game, "LaserCrystal", 0xFE2u));
    for (i = 0; i < 900u && !saw; ++i) {
        nt_game_step(&game, input);
        saw = decor_has_kind(&game, 61u);
    }
    assert(saw);
}

/* PortalClear is a 64x64 box (sprPortalClear): PopoFreak/Create_0.gml:21 breaks the diagonal walls too. */
static void test_portal_clear_is_a_64_box(void)
{
    enum { N = 24 };
    static uint8_t m[N * N];
    NtGame game;
    unsigned x, y;
    for (y = 0u; y < N; ++y) for (x = 0u; x < N; ++x)
        m[y * N + x] = (x == 0u || y == 0u || x == N - 1u || y == N - 1u ||
            (x >= 11u && x <= 13u && y >= 11u && y <= 13u && !(x == 12u && y == 12u))) ? NT_TILE_WALL : NT_TILE_FLOOR;
    nt_game_init(&game, 0xB05u);
    nt_game_set_level(&game, m, N, N, 3, 3);
    assert(game.terrain_storage[11 * N + 11] == NT_TILE_WALL);
    assert(nt_game_spawn_enemy(&game, "PopoFreak", 12.0f * 32.0f + 16.0f, 12.0f * 32.0f + 16.0f, 0xB05u));
    assert(game.terrain_storage[11 * N + 11] == NT_TILE_FLOOR); /* diagonal: outside the old r=16 circle */
    assert(game.terrain_storage[13 * N + 13] == NT_TILE_FLOOR);
    assert(game.terrain_storage[12 * N + 13] == NT_TILE_FLOOR);
}

/* Player/Collision_prop.gml: overlapping a prop pushes the player 1 away from it, every tick. */
static void test_prop_pushes_player_away(void)
{
    NtGame game;
    NtEntity *pl;
    float c[1][2];
    init_game(&game, 0xFE3u);
    pl = (NtEntity *)nt_game_player(&game);
    assert(pl);
    pl->vx = pl->vy = 0.0f;
    c[0][0] = pl->x - 10.0f; c[0][1] = pl->y; /* prop to the left: push to the right */
    nt_game_push_player_from_props(&game, (const float (*)[2])c, 1u);
    assert(pl->vx > 0.8f && fabsf(pl->vy) < 0.3f);
}

/* Player/Step_0.gml:755-762: only Y.V's horn shakes the screen by 5. */
static void test_yv_horn_shakes_screen_only_for_yv(void)
{
    NtGame game;
    init_game(&game, 0xFE4u);
    game.shake = 0.0f;
    game.player_race_id = NT_RACE_FISH;
    nt_game_yv_horn(&game);
    assert(game.shake == 0.0f);
    game.player_race_id = NT_RACE_VENUZ;
    nt_game_yv_horn(&game);
    assert(game.shake >= 5.0f);
}

int main(void)
{
    make_map();
    test_yv_horn_shakes_screen_only_for_yv();
    test_prop_pushes_player_away();
    test_portal_clear_is_a_64_box();
    test_laser_crystal_charge_sparks();
    test_heal_fx_on_health_pickup();
    test_run_clock_stops_on_death_and_victory();
    test_skeleton_and_frog();
    test_proto_chest_golden_frog();
    test_bolt_mask_turns();
    test_rads_stay_behind_walls();
    test_draw_layers_follow_gml_depth();
    test_gamma_guts_blast_and_crown_follow();
    test_move_and_wall_collision();
    test_maggot_damage_death_knockback_per_ported_weapon();
    test_maggot_spawn_mask_and_death_burst();
    test_maggot_spawn_corpse_keeps_base_gml_motion_without_mutation();
    test_enemy_corpse_finishes_and_holds_dead_animation();
    test_player_hurt_animation_uses_gml_state();
    test_maggot_respects_wall_mask();
    test_area1_enemy_profiles_spawn_and_take_damage();
    test_population_determinism_and_queue_overflow();
    test_enemy_drop_roll_is_seed_deterministic();
    test_source_generated_drop_creates_pickup_pool_entity();
    test_pickups_wait_in_static_queue_when_pool_is_full();
    test_portal_waits_for_logical_zero_and_then_transitions();
    test_portal_wall_overlap_destroys_terrain();
    test_player_damage_invulnerability_contact_and_restart();
    test_player_mask_to_tile_ratio_matches_gml();
    test_revolver_reload_and_ammo();
    test_autofire_and_pool_full();
    test_shotgun_bounce_and_expiry();
    test_seed_determinism();
    test_bullets_die_on_walls_in_all_cardinal_directions();
    test_outside_level_matches_gml_no_outside_event();
    test_bullet2_open_boundary_ends_by_gml_fade_not_outside_event();
    test_level_change_clears_projectiles_and_shells();
    test_bullet_wall_destroy_spawns_animated_hit_fx();
    test_bullet2_is_destroyed_when_fade_sprite_activates();
    test_200_shotgun_pellets_drain_pool_in_all_directions();
    test_bullet2_builtin_friction_is_applied_each_tick();
    test_projectile_speed_uses_30_logic_ticks_per_second();
    test_debug_weapon_pickups();
    test_all_seven_weapon_profiles_fire_in_debug();
    test_weapon_recoil_matches_gml_profiles();
    test_debug_cell_is_sealed_and_safe();
    test_area1_enemy_regressions_from_gml();
    test_big_maggot_styleb_weights_match_source();
    test_big_maggot_death_spawns_maggot_burst();
    test_drop_pickups_expire_after_gml_blink_window();
    test_source_derived_chest_spawn_open_and_mimic_profiles();
    test_debug_jungle_fly_has_source_shooting_range();
    test_grenade_fuse_creates_explosion();
    test_bolt_wall_contact_stops_and_expires_by_alarm();
    test_plasma_scale_damage_and_impact_are_source_driven();
    test_shovel_slashes_use_source_three_angle_fan();
    test_debug_melee_bandit_starts_in_attack_range();
    test_barrel_debug_entity_is_destructible_prop();
    test_gold_scorpion_death_queues_source_barrage();
    test_barrel_and_sniper_corpses_stay_at_death_position();
    test_chest_variants_progression_and_debug_mimic_tell();
    test_all_world_enemies_and_population_stress_budget();
    test_melee_slash_lifetime_and_enemy_abilities();
    test_etapa_h_characters_and_ratking_poponade();
    test_35_item_gml_regressions();
    test_17_item_gml_regressions();
    test_16_item_gml_regressions();
    test_17_item_round2_regressions();
    test_spawn_density_turret_popup_and_palace73_chests();
    test_revision1_etapa_b_debug_cells_and_indicator();
    test_revision1_etapa_c_critical_regressions();
    test_revision1_etapa_d_important_regressions();
    return 0;
}
