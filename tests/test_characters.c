#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nt_character_data.h"
#include "nt_gameplay.h"
#include "nt_input.h"
#include "nt_levelgen.h"

static NtGame g_game;
static uint8_t g_tiles[16u * 16u];

static void setup_flat_room(void)
{
    unsigned x, y;
    memset(g_tiles, NT_TILE_FLOOR, sizeof(g_tiles));
    for (y = 0; y < 16u; ++y) {
        for (x = 0; x < 16u; ++x) {
            if (x == 0u || y == 0u || x == 15u || y == 15u)
                g_tiles[y * 16u + x] = NT_TILE_WALL;
        }
    }
    nt_game_init(&g_game, 0x80801234u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
}

static void test_12_characters_stats_and_starters(void)
{
    size_t i;
    assert(nt_playable_character_count == 12u);
    assert(NT_MAX_PLAYERS == 2u);
    setup_flat_room();
    for (i = 0; i < nt_playable_character_count; ++i) {
        const NtPlayableCharacter *ch = &nt_playable_characters[i];
        const NtPlayerState *ps0;
        const NtPlayerState *ps1;
        const NtWeaponData *wep;
        const NtEntity *pl;
        char hud_es[64], hud_en[64];
        nt_game_set_character(&g_game, ch->race_id);
        assert(g_game.active_player_count == 1u);
        ps0 = nt_game_player_state(&g_game, 0u);
        ps1 = nt_game_player_state(&g_game, 1u);
        assert(ps0 && ps0->active == 1u && ps0->race_id == ch->race_id);
        assert(ps1 && ps1->active == 0u);
        pl = nt_game_player(&g_game);
        assert(pl != NULL && pl->hp == (int16_t)ch->max_hp);
        wep = nt_game_current_weapon(&g_game);
        assert(wep != NULL && wep->id == ch->starter_weapon_id);
        assert(g_game.secondary_weapon_id == ch->starter_bwep_id);
        /* Verify HUD visual indicator ES/EN fits comfortably within 320 px (<= 32 chars). */
        assert(nt_game_format_ability_hud(&g_game, false, hud_es, sizeof(hud_es)) > 0u);
        assert(nt_game_format_ability_hud(&g_game, true, hud_en, sizeof(hud_en)) > 0u);
        assert(strlen(hud_es) <= 32u && strlen(hud_en) <= 32u);
    }
    /* Specific GML values (scrPlayerCreate.gml:42-90, scrRaces.gml:228-239) */
    nt_game_set_character(&g_game, NT_RACE_CRYSTAL);
    assert(nt_game_player(&g_game)->hp == 10);
    nt_game_set_character(&g_game, NT_RACE_MELTING);
    assert(nt_game_player(&g_game)->hp == 2);
    nt_game_set_character(&g_game, NT_RACE_PLANT);
    assert(fabsf(nt_game_player_state(&g_game, 0u)->max_speed - 4.5f) < 0.01f);
    nt_game_set_character(&g_game, NT_RACE_VENUZ);
    assert(nt_game_current_weapon(&g_game)->id == 39u); /* wep_golden_revolver */
    assert(strcmp(nt_game_current_weapon(&g_game)->symbol, "wep_golden_revolver") == 0);
    assert(fabsf(nt_game_player_state(&g_game, 0u)->reload_scale - 1.2f) < 0.01f);
    nt_game_set_character(&g_game, NT_RACE_STEROIDS);
    assert(nt_game_current_weapon(&g_game)->id == 1u);
    assert(g_game.secondary_weapon_id == 1u);
    assert(fabsf(nt_game_player_state(&g_game, 0u)->accuracy - 1.8f) < 0.01f);
    nt_game_set_character(&g_game, NT_RACE_CHICKEN);
    assert(nt_game_current_weapon(&g_game)->id == 46u); /* wep_chicken_sword */
    assert(strcmp(nt_game_current_weapon(&g_game)->sprite_symbol, "sprSword") == 0);
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    assert(nt_game_current_weapon(&g_game)->id == 81u); /* wep_rogue_rifle */
    assert(nt_game_player_state(&g_game, 0u)->rogue_ammo == 1u);
    assert(nt_game_player_state(&g_game, 0u)->rogue_ammo_max == 3u);
}

static void test_ability_state_machine_tap_and_hold(void)
{
    NtGameInput in;
    memset(&in, 0, sizeof(in));
    setup_flat_room();
    /* Tap ability (Fish Roll) */
    nt_game_set_character(&g_game, NT_RACE_FISH);
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->ability_state == NT_ABILITY_ACTIVE);
    assert(nt_game_player_state(&g_game, 0u)->ability_uses == 1u);
    in.ability_pressed = false;
    {
        unsigned t;
        for (t = 0; t < 14u; ++t) nt_game_step(&g_game, in);
    }
    assert(nt_game_player_state(&g_game, 0u)->ability_state == NT_ABILITY_READY);
    /* Hold ability (Eyes Telekinesis) */
    nt_game_set_character(&g_game, NT_RACE_EYES);
    in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->ability_state == NT_ABILITY_ACTIVE);
    assert(nt_game_player_state(&g_game, 0u)->ability_uses == 1u);
    in.ability_held = false;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->ability_state == NT_ABILITY_READY);
}

static void test_meat_explosion_resolves_immediately_under_ring_saturation(void)
{
    /* Condition 2: MeatExplosion resolves enemy damage and hostile projectile clearing
       in the creation tick even when NtRing (96 slots) is saturated by 120 explosions. */
    size_t k, live_hostile_after = 0u;
    NtEntityHandle eh = { UINT16_MAX, 0u };
    const NtEntity *ee;
    int16_t hp_before;
    setup_flat_room();
    assert(nt_game_spawn_enemy(&g_game, "Bandit", 8.0f * 32.0f + 48.0f, 8.0f * 32.0f, 11u));
    for (k = 0; k < NT_GAME_ENEMY_CAPACITY; ++k) {
        if (g_game.enemy_used[k] && g_game.enemy_storage[k].active) {
            eh = g_game.enemy_storage[k].entity;
            break;
        }
    }
    assert(eh.index != UINT16_MAX);
    ee = nt_entity_get_const(&g_game.entities, eh);
    assert(ee != NULL);
    hp_before = ee->hp;
    /* Place a hostile projectile right at the explosion site. */
    {
        void *slot = NULL;
        NtHandle ph = nt_pool_alloc(&g_game.projectile_pool, &slot);
        NtGameProjectile *p = (NtGameProjectile *)slot;
        assert(ph.index != UINT16_MAX && p != NULL);
        memset(p, 0, sizeof(*p));
        p->x = 8.0f * 32.0f + 48.0f;
        p->y = 8.0f * 32.0f;
        p->hostile = 3u;
        p->damage = 3.0f;
    }
    /* Saturate NtRing (96) with 120 simultaneous MeatExplosions in the same tick. */
    for (k = 0; k < 120u; ++k) {
        nt_game_spawn_explosion_typed(&g_game,
            (k == 0u) ? (8.0f * 32.0f + 48.0f) : (2.0f * 32.0f + (float)(k % 6u) * 8.0f),
            8.0f * 32.0f, NT_EXPLO_MEAT);
    }
    /* Ring capped cleanly at NT_GAME_DECOR_CAPACITY, yet damage + proj clearing happened immediately! */
    assert(g_game.decor_ring.count <= NT_GAME_DECOR_CAPACITY);
    ee = nt_entity_get_const(&g_game.entities, eh);
    assert(!ee || ee->hp < hp_before);
    for (k = 0; k < NT_GAME_PROJECTILE_CAPACITY; ++k) {
        if (g_game.projectile_used[k] && g_game.projectile_storage[k].hostile) ++live_hostile_after;
    }
    assert(live_hostile_after == 0u);
}

static void test_select_pause_only_on_release_without_combo(void)
{
    /* Condition 3: SELECT pauses ONLY on release when no other key (R/L/Y/A/X) was pressed. */
    bool was_held = false, combo = false;
    /* Clean tap SELECT -> no pause while held, pause on release. */
    assert(!nt_input_select_pause_step(true, false, &was_held, &combo));
    assert(!nt_input_select_pause_step(true, false, &was_held, &combo));
    assert(nt_input_select_pause_step(false, false, &was_held, &combo));
    assert(!was_held && !combo);
    /* Combo SELECT+R (Area) -> never pauses on release. */
    assert(!nt_input_select_pause_step(true, false, &was_held, &combo));
    assert(!nt_input_select_pause_step(true, true, &was_held, &combo));
    assert(!nt_input_select_pause_step(true, false, &was_held, &combo));
    assert(!nt_input_select_pause_step(false, false, &was_held, &combo));
    assert(!was_held && !combo);
    /* Same-frame combo SELECT+L / SELECT+Y -> never pauses on release. */
    assert(!nt_input_select_pause_step(true, true, &was_held, &combo));
    assert(!nt_input_select_pause_step(false, false, &was_held, &combo));
    /* Next clean tap works again. */
    assert(!nt_input_select_pause_step(true, false, &was_held, &combo));
    assert(nt_input_select_pause_step(false, false, &was_held, &combo));
}

static void test_etapa_c_passives(void)
{
    /* 1. Fish vs non-Fish ammo (scrAmmoInit.gml:105-128) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_FISH);
    assert(nt_game_ammo_pickup_amount(&g_game, 1u) == 40u && nt_game_ammo_pickup_amount(&g_game, 2u) == 10u);
    assert(g_game.ammo[1] == 120u);
    nt_game_set_character(&g_game, NT_RACE_CRYSTAL);
    assert(nt_game_ammo_pickup_amount(&g_game, 1u) == 32u && nt_game_ammo_pickup_amount(&g_game, 2u) == 8u);
    assert(g_game.ammo[1] == 96u);

    /* 2. Horror offers 5 mutations instead of 4 (LevCont/Create_0.gml:71-75) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_FISH);
    nt_game_debug_level_up(&g_game);
    assert(g_game.mutation_offer_count == 4u);
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_HORROR);
    nt_game_debug_level_up(&g_game);
    assert(g_game.mutation_offer_count == 5u);

    /* 3. Rebel portal heal (Player/Other_4.gml:54-55) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_REBEL);
    nt_entity_get(&g_game.entities, g_game.player)->hp = 2;
    nt_game_on_level_advance(&g_game, 2u, 1u);
    assert(nt_game_player(&g_game)->hp == 5); /* 2 + floor((8-2)/2) = 5 */

    /* 4. Chicken headless survival (Player/Step_0.gml:205-286) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_CHICKEN);
    assert(nt_game_damage_player(&g_game, 10.0f, 0.0f));
    assert(nt_game_player_state(&g_game, 0u)->headless == 1u);
    assert(nt_game_player_state(&g_game, 0u)->headloses == 2u);
    assert(nt_game_player_state(&g_game, 0u)->max_hp == 6u);
    assert(g_game.player_deaths == 0u);

    /* 5. Rogue Blast Armor + RogueChest canister (NO RadChest!) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    assert(nt_game_spawn_enemy(&g_game, "Bandit", 8.0f * 32.0f + 16.0f, 8.0f * 32.0f, 9u));
    {
        int16_t ehp0 = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity)->hp;
        assert(nt_game_damage_player(&g_game, 1.0f, 0.0f)); /* Triggers Blast Armor PopoExplosion! */
        {
            const NtEntity *ee = nt_entity_get_const(&g_game.entities, g_game.enemy_storage[0].entity);
            assert(!ee || ee->hp < ehp0);
        }
    }
    /* RogueChest spawns instead of RadChest when playing Rogue */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    (void)nt_game_spawn_level_chests(&g_game, g_tiles, 16u * 16u, 1u, 1u, 3u, 0u, 0x777u);
    {
        size_t i, rogue_chests = 0u, rad_chests = 0u;
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (g_game.pickup_used[i] && g_game.pickup_storage[i].type == NT_PICKUP_ROGUE_CHEST) ++rogue_chests;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i)
            if (g_game.enemy_used[i] && g_game.enemy_storage[i].source &&
                strstr(g_game.enemy_storage[i].source->name, "RadChest") != NULL) ++rad_chests;
        assert(rogue_chests >= 1u && rad_chests == 0u);
    }
}

static void test_etapa_d_actives(void)
{
    NtGameInput in;
    /* 1. Fish Roll moves at 6.0 for 14 ticks */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_FISH);
    memset(&in, 0, sizeof(in));
    in.move_x = 1.0f; in.ability_pressed = true;
    {
        float x0 = nt_game_player(&g_game)->x;
        nt_game_step(&g_game, in);
        assert(nt_game_player_state(&g_game, 0u)->roll_ticks == 13u);
        assert(nt_game_player(&g_game)->x > x0 + 5.0f);
    }

    /* 2. Crystal Shield starts ONLY on fresh press, stops projectiles only, and does NOT re-trigger while held! */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_CRYSTAL);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true; in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->shield_active == 1u);
    {
        void *slot = NULL;
        NtHandle ph = nt_pool_alloc(&g_game.projectile_pool, &slot);
        NtGameProjectile *p = (NtGameProjectile *)slot;
        assert(ph.index != UINT16_MAX && p != NULL);
        memset(p, 0, sizeof(*p));
        p->x = nt_game_player(&g_game)->x + 12.0f;
        p->y = nt_game_player(&g_game)->y;
        p->vx = -4.0f;
        p->hostile = 3u;
        p->damage = 3.0f;
        nt_game_step(&g_game, in);
        assert(nt_game_player(&g_game)->hp == 10);
        assert(p->hostile == 0u && p->vx > 0.0f && p->damage == 3.0f);
    }
    /* Contact and explosions are not projectiles: they still hurt (no invulnerability in GML). */
    assert(nt_game_damage_player(&g_game, 1.0f, 0.0f));
    /* Hold past max duration (60+ ticks) without releasing -> must expire and NOT auto-restart! */
    in.ability_pressed = false;
    {
        unsigned t;
        for (t = 0; t < 75u; ++t) nt_game_step(&g_game, in);
    }
    assert(nt_game_player_state(&g_game, 0u)->shield_active == 0u);
    assert(nt_game_player_state(&g_game, 0u)->ability_uses == 1u);

    /* 3. Eyes Telekinesis pulls pickups closer */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_EYES);
    assert(nt_game_add_pickup(&g_game, NT_PICKUP_HEALTH, 8.0f * 32.0f + 64.0f, 8.0f * 32.0f, 12.0f, 0u, 2));
    {
        float px0 = g_game.pickup_storage[0].x;
        memset(&in, 0, sizeof(in));
        in.ability_held = true;
        nt_game_step(&g_game, in);
        assert(g_game.pickup_storage[0].x < px0);
    }

    /* 4. Y.V. Pop-Pop fires 2x and doubles reload */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_VENUZ);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(g_game.shots_fired >= 2u);
    assert(g_game.reload_frames > nt_game_current_weapon(&g_game)->reload_frames);

    /* 5. Steroids Dual Wield fires secondary weapon on L */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_STEROIDS);
    memset(&in, 0, sizeof(in));
    in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(g_game.shots_fired >= 1u && g_game.secondary_reload_frames > 0u);
    assert(g_game.weapon_recoil == 0.0f); /* the second gun has its own kick */

    /* 6. Robot Eat Weapon consumes primary, promotes secondary, drops pickup */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROBOT);
    g_game.secondary_weapon_id = 5u; /* Shotgun */
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(nt_game_current_weapon(&g_game)->id == 5u);
    assert(g_game.secondary_weapon_id == 0u);
    assert(g_game.pickup_pool.live >= 1u);
}

static void test_etapa_e_f_actives_and_bugfixes(void)
{
    NtGameInput in;
    unsigned t;
    /* 1. Regression: Rogue Blast Armor does NOT self-damage Rogue! */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    assert(nt_game_damage_player(&g_game, 1.0f, 0.0f));
    assert(nt_game_player(&g_game)->hp == 7); /* Lost ONLY 1 HP, NOT killed by Blast Armor! */
    assert(!g_game.game_over);

    /* 2. Regression: Chicken headless survives 0 HP without triggering game_over! */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_CHICKEN);
    assert(nt_game_damage_player(&g_game, 10.0f, 0.0f));
    memset(&in, 0, sizeof(in));
    for (t = 0; t < 20u; ++t) nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->headless == 1u);
    assert(!g_game.game_over);
    /* Healing restores head */
    nt_entity_get(&g_game.entities, g_game.player)->hp = 2;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->headless == 0u);

    /* 3. Plant Snare launches TangleSeed and blooms into Tangle */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_PLANT);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(g_game.snares[0].active == 1u);
    in.ability_pressed = false;
    for (t = 0; t < 30u; ++t) nt_game_step(&g_game, in);
    assert(g_game.snares[0].active == 1u && g_game.snares[0].bloomed == 1u);

    /* 4. Chicken Throw Weapon spawns thrown WepPickup and leaves Chicken unarmed when no secondary */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_CHICKEN);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(g_game.pickup_pool.live >= 1u);
    assert(nt_game_player_state(&g_game, 0u)->unarmed == 1u);

    /* 5. Rebel Spawn Ally costs 1 HP then 2 HP, heals live allies, bursts 14 bullets on death */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_REBEL);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(nt_game_player(&g_game)->hp == 7 && g_game.allies[0].active == 1u);
    g_game.allies[0].hp = 3;
    nt_game_step(&g_game, in);
    assert(nt_game_player(&g_game)->hp == 5 && g_game.allies[0].hp == g_game.allies[0].max_hp);
    assert(g_game.allies[1].active == 1u);
    /* Force ally death via bleed -> 14 radial AllyBullets + 5 Rads + AllyDead corpse */
    g_game.allies[0].appear_ticks = 0u;
    g_game.allies[0].hp = 1;
    g_game.allies[0].decay_ticks = 0u;
    in.ability_pressed = false;
    nt_game_step(&g_game, in);
    assert(g_game.allies[0].active == 0u && g_game.projectile_pool.live >= 14u);

    /* 6. Horror Rad Beam consumes rad and spawns HorrorBullet (special_kind=25) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_HORROR);
    g_game.rad = 10u;
    memset(&in, 0, sizeof(in));
    in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(g_game.rad < 10u && g_game.projectile_pool.live >= 1u);

    /* 7. Rogue Portal Strike: HOLD L spawns fixed ahead of Rogue (does NOT move with Rogue),
          rotates orientation with aim, RELEASE L detonates 5 explosions! */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    memset(&in, 0, sizeof(in));
    in.aim_valid = true; in.aim_degrees = 0.0f; in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(g_game.strikes[0].active == 1u && g_game.strikes[0].aiming == 1u);
    assert(nt_game_player_state(&g_game, 0u)->rogue_ammo == 1u);
    {
        const float sx0 = g_game.strikes[0].x, sy0 = g_game.strikes[0].y;
        in.move_x = -1.0f; in.aim_degrees = 90.0f;
        nt_game_step(&g_game, in);
        assert(fabsf(g_game.strikes[0].x - sx0) < 0.01f && fabsf(g_game.strikes[0].y - sy0) < 0.01f);
        assert(fabsf(g_game.strikes[0].dir_deg - 90.0f) < 0.01f);
    }
    in.move_x = 0.0f; in.ability_held = false;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->rogue_ammo == 0u);
    assert(g_game.strikes[0].aiming == 0u);
    for (t = 0; t < 25u; ++t) nt_game_step(&g_game, in);
    assert(g_game.strikes[0].active == 0u);

    /* 8. Room transition clears non-persistent ability entities (persistent:false) */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_REBEL);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(g_game.allies[0].active == 1u);
    nt_game_set_level(&g_game, g_tiles, 16u, 16u, 8u, 8u);
    assert(g_game.allies[0].active == 0u);
}

/* Character select loadout: crown equipped, golden weapon with its own ammo. */
static void test_loadout_crown_and_golden_weapon(void)
{
    static NtGame game;
    nt_game_init(&game, 7u);
    nt_game_set_character(&game, 1u);
    nt_game_set_loadout(&game, NT_CROWN_NONE, 0u);
    assert(nt_game_current_weapon(&game)->id ==
        nt_playable_character_by_id(1u)->starter_weapon_id);
    nt_game_set_loadout(&game, NT_CROWN_LIFE, 42u); /* golden shotgun */
    assert(nt_game_has_crown(&game, NT_CROWN_LIFE));
    assert(nt_game_current_weapon(&game)->id == 42u && game.ammo[2] > 0u);
    nt_game_set_loadout(&game, NT_CROWN_NONE, 4u); /* not golden: ignored */
    assert(nt_game_current_weapon(&game)->id == 42u);
}

/* sleep() of the original: adds up, is capped and is paid one whole tick at a time. */
static void test_freeze_frames(void)
{
    static NtGame game;
    nt_game_init(&game, 3u);
    assert(!nt_game_take_freeze_tick(&game, 33u));
    nt_game_add_freeze(&game, 20u);
    assert(!nt_game_take_freeze_tick(&game, 33u));
    nt_game_add_freeze(&game, 20u);
    assert(nt_game_take_freeze_tick(&game, 33u) && !nt_game_take_freeze_tick(&game, 33u));
    nt_game_add_freeze(&game, 5000u);
    assert(game.freeze_ms == NT_GAME_FREEZE_MAX_MS);
}

/* Revision 6 regressions, values from the GML. */
static void test_revision6_character_fixes(void)
{
    NtGameInput in;
    unsigned t, ticks;
    /* C2/C3: roll 14 ticks, shield 38 ticks. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_CRYSTAL);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true; in.ability_held = true;
    nt_game_step(&g_game, in);
    in.ability_pressed = false;
    for (ticks = 1u; nt_game_player_state(&g_game, 0u)->shield_active && ticks < 80u; ++ticks)
        nt_game_step(&g_game, in);
    assert(ticks >= 38u && ticks <= 40u);
    /* C5: the Horror beam grows: after 100 ticks it costs 4 rads and fires 4 bullets per tick. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_HORROR);
    g_game.rad = 1000u;
    memset(&in, 0, sizeof(in));
    in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(g_game.rad == 999u);
    for (t = 1u; t < 100u; ++t) nt_game_step(&g_game, in);
    {
        const unsigned before = (unsigned)g_game.rad;
        nt_game_step(&g_game, in);
        assert(before - (unsigned)g_game.rad == 4u);
    }
    assert(g_game.projectile_pool.live + 64u <= NT_GAME_PROJECTILE_CAPACITY);
    /* C6/I23: five explosions, marker 64 px ahead. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_ROGUE);
    memset(&in, 0, sizeof(in));
    in.aim_valid = true; in.aim_degrees = 0.0f; in.ability_held = true;
    nt_game_step(&g_game, in);
    assert(fabsf(g_game.strikes[0].x - nt_game_player(&g_game)->x - 64.0f) < 0.5f);
    assert(g_game.strikes[0].remaining == 5u);
    /* I13: Y.V. needs ammo for both shots. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_VENUZ);
    g_game.ammo[1] = 1u;
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->ability_uses == 0u);
    /* I6: a second press does nothing while the seed is in flight. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_PLANT);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    nt_game_step(&g_game, in);
    assert(nt_game_player_state(&g_game, 0u)->ability_uses == 1u);
    /* I18: spawning again restarts the decay of live allies. */
    setup_flat_room();
    nt_game_set_character(&g_game, NT_RACE_REBEL);
    memset(&in, 0, sizeof(in));
    in.ability_pressed = true;
    nt_game_step(&g_game, in);
    g_game.allies[0].decay_ticks = 5u;
    nt_game_step(&g_game, in);
    assert(g_game.allies[0].decay_ticks > 100u);
}

/* Etapa B: the room has something to observe for every ability and the indicator fits. */
static void test_ability_room(void)
{
    uint8_t race;
    setup_flat_room();
    for (race = 1u; race <= 12u; ++race) {
        char es[48], en[48];
        size_t i, corpses = 0u;
        nt_game_set_character(&g_game, race);
        nt_game_setup_ability_test_scene(&g_game);
        assert(g_game.ability_test_active == 1u && g_game.secondary_weapon_id == 5u);
        for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i)
            if (g_game.corpse_storage[i].active) ++corpses;
        assert(corpses == 4u && g_game.pickup_pool.live >= 2u);
        assert(nt_game_format_ability_debug(&g_game, false, es, sizeof(es)) > 0u);
        assert(nt_game_format_ability_debug(&g_game, true, en, sizeof(en)) > 0u);
        assert(strlen(es) <= 40u && strlen(en) <= 40u);
    }
}

int main(void)
{
    test_ability_room();
    test_revision6_character_fixes();
    test_loadout_crown_and_golden_weapon();
    test_freeze_frames();
    test_12_characters_stats_and_starters();
    test_ability_state_machine_tap_and_hold();
    test_meat_explosion_resolves_immediately_under_ring_saturation();
    test_select_pause_only_on_release_without_combo();
    test_etapa_c_passives();
    test_etapa_d_actives();
    test_etapa_e_f_actives_and_bugfixes();
    return 0;
}
