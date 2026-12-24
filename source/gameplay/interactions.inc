/* Secret areas, props and vault interactions.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* =========================================================================
 * Secret-Route 1:1 Structures (ProtoStatue, PizzaEntrance, CarVenus, IceFlower, Vault)
 * ========================================================================= */
static void kill_all_enemies_for_secret_portal(NtGame *game)
{
    size_t ei;
    if (!game) return;
    for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
        (void)nt_game_damage_enemy(game, en->entity, 9999.0f, 0.0f, 0.0f);
    }
}

static void release_exit_portals(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        NtGamePortal *p = &game->portal_storage[i];
        if (!game->portal_used[i] || (p->kind != NT_PORTAL_EXIT_NORMAL &&
            p->kind != NT_PORTAL_EXIT_IDPD && p->kind != NT_PORTAL_EXIT_PROTO)) continue;
        p->active = 0u;
        (void)nt_pool_release(&game->portal_pool, p->slot);
    }
}

bool nt_game_damage_proto_statue(NtGame *game, float x, float y, float radius, float damage)
{
    if (!game || !game->proto_statue_active || damage <= 0.0f) return false;
    if (hypotf(game->proto_statue_x - x, game->proto_statue_y - y) > radius + 16.0f) return false;
    game->proto_statue_hurt = 6u;
    game->proto_statue_hp = (int16_t)(game->proto_statue_hp - (int16_t)ceilf(damage));
    if (!game->proto_statue_opened && game->proto_statue_hp > 0 &&
        (float)game->proto_statue_hp < (float)game->proto_statue_max_hp * 0.7f) {
        /* ProtoStatue/Step_0.gml:14-21: switches to sprPStat2Idle + spawns 2 IDPDSpawn! */
        game->proto_statue_opened = 1u;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x - 20.0f, game->proto_statue_y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x + 20.0f, game->proto_statue_y, false);
    }
    if (game->proto_statue_hp <= 0) {
        const float px = game->proto_statue_x, py = game->proto_statue_y;
        game->proto_statue_active = 0u;
        game->proto_statue_dead = 1u;
        if (game->proto_statue_rad > 24u || game->proto_statue_charged) {
            /* ProtoStatue/Destroy_0.gml:14-23: green ProtoPortal -> 100 Vault! */
            game->secret_portal_area = 100;
            release_exit_portals(game);
            (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, px, py, false);
            game->portal_active = true;
            game->portal_entering = false;
            game->portal_spawn_ticks = 8u;
            game->portal_animation_ticks = 0u;
            game->portal_x = px;
            game->portal_y = py;
            portal_clear_overlapping_walls(game);
        } else if (game->proto_statue_rad > 0u) {
            (void)nt_game_spawn_rads(game, px, py, game->proto_statue_rad);
        }
    }
    return true;
}

bool nt_game_trigger_pizza_grate(NtGame *game, float x, float y, float radius)
{
    size_t bi;
    if (!game || !game->pizza_grate_active || game->pizza_grate_open) return false;
    if (hypotf(game->pizza_grate_x - x, game->pizza_grate_y - y) > radius + 16.0f) return false;
    /* PizzaEntrance/Collision_Explosion.gml:1: blocked if FrogQueen is alive! */
    for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
        if (game->boss_used[bi] && game->boss_storage[bi].active && !game->boss_storage[bi].dead &&
            game->boss_storage[bi].boss_id == NT_BOSS_FROG_QUEEN)
            return false;
    }
    game->pizza_grate_open = 1u;
    kill_all_enemies_for_secret_portal(game);
    game->secret_portal_area = 102;
    (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, game->pizza_grate_x, game->pizza_grate_y, false);
    game->portal_active = true;
    game->portal_x = game->pizza_grate_x;
    game->portal_y = game->pizza_grate_y;
    return true;
}

uint8_t nt_game_vault_statue_count(const NtGame *game)
{
    unsigned visit;
    if (!game) return 0u;
    visit = (unsigned)game->crown_visits + 1u; /* crown_visits counts the visits already left */
    if (visit >= 3u) return 4u;
    return (visit > 1u || (game->players[0].active &&
        game->players[0].crown_id > (uint8_t)NT_CROWN_NONE)) ? 2u : 0u;
}

void nt_game_release_vault_guardian(NtGame *game, float x, float y)
{
    if (game) (void)nt_game_spawn_enemy(game, "CrownGuardian", x, y, nt_rng_next(&game->rng));
}

void nt_game_place_pizza_grate(NtGame *game, const uint8_t *floor_meta, size_t cells, uint32_t seed)
{
    const NtEntity *pl;
    NtRng rng;
    float tx, ty, best = -1.0f, bx = 0.0f, by = 0.0f;
    size_t i, limit;
    if (!game || !floor_meta || !game->pizza_grate_active || !game->tiles || !game->map_width) return;
    pl = nt_game_player(game);
    if (!pl) return;
    nt_rng_seed(&rng, seed ^ 0x9122A000u);
    /* 10016 + orandom(120) in the original, whose start is at 10016. */
    tx = pl->x + (float)((int)nt_rng_bounded(&rng, 241u) - 120);
    ty = pl->y + (float)((int)nt_rng_bounded(&rng, 241u) - 120);
    limit = (size_t)game->map_width * (size_t)game->map_height;
    if (cells < limit) limit = cells;
    for (i = 0u; i < limit; ++i) {
        const float px = (float)(i % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float py = (float)(i / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const uint8_t frame = floor_meta[i] & NT_FLOOR_META_FRAME_MASK;
        float d;
        if (game->tiles[i] != NT_TILE_FLOOR || (floor_meta[i] & NT_FLOOR_META_STYLEB_BIT) ||
            (frame != 1u && frame != 5u)) continue;
        d = hypotf(px - tx, py - ty);
        if (best < 0.0f || d < best) { best = d; bx = px; by = py; }
    }
    if (best >= 0.0f) { game->pizza_grate_x = bx; game->pizza_grate_y = by; }
}

bool nt_game_current_weapon_can_fix(const NtGame *game)
{
    const NtWeaponData *w = game ? nt_game_current_weapon(game) : NULL;
    /* The Jackhammer's SawBurst is a Shank with canfix = false (SawBurst/Other_11.gml:15). */
    return w && w->id != 37u && w->projectile_symbol &&
        strstr(w->projectile_symbol, "Shank") != NULL;
}

bool nt_game_repair_venus_car(NtGame *game, float x, float y, float radius)
{
    if (!game || !game->venus_car_active || game->venus_car_repaired) return false;
    if (hypotf(game->venus_car_x - x, game->venus_car_y - y) > radius + 18.0f) return false;
    /* CarVenus/Collision_Shank.gml:7-8: repairs into CarVenusFixed (sprVenusCarFix -> sprVenusCarFixed) */
    game->venus_car_repaired = 1u;
    game->venus_car_anim = 0.0f;
    emit_sfx(game, NT_SND_sndCarLoop, NT_SFX_LOOP); /* CarVenus/Collision_Shank.gml:5 */
    return true;
}

bool nt_game_interact_secret_prop(NtGame *game)
{
    const NtEntity *pl;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    /* 1. Repaired CarVenusFixed in 3-1 -> kills all enemies & opens portal to 103 Y.V.'s Mansion! */
    if (game->venus_car_active && game->venus_car_repaired &&
        hypotf(pl->x - game->venus_car_x, pl->y - game->venus_car_y) <= 44.0f) {
        game->venus_car_active = 0u;
        emit_sfx(game, NT_SND_sndCarLoop, NT_SFX_STOP); /* Player/Collision_CarVenusFixed.gml:21 */
        kill_all_enemies_for_secret_portal(game);
        game->secret_portal_area = 103;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, game->venus_car_x, game->venus_car_y, false);
        game->portal_active = true;
        game->portal_x = game->venus_car_x;
        game->portal_y = game->venus_car_y;
        return true;
    }
    /* 2. IceFlower in 5-1 (with Last Wish): feed 4 times -> kills all enemies, removes Last Wish, +1 skillpoint, opens 105 Jungle! */
    if (game->ice_flower_active == 1u &&
        hypotf(pl->x - game->ice_flower_x, pl->y - game->ice_flower_y) <= 30.0f) {
        NtEntity *pl_m = nt_entity_get(&game->entities, game->player);
        ++game->ice_flower_feed;
        game->ice_flower_hurt = 6u;
        /* Player/Collision_IceFlower.gml: scr_hit_self(1) can kill; it ignores i-frames and does not push. */
        if (pl_m) {
            const float vx = pl_m->vx, vy = pl_m->vy;
            game->player_invulnerability_ticks = 0u;
            nt_game_set_death_cause(game, "ICE FLOWER");
            game->damage_source = "IceFlower";
            if (nt_game_damage_player(game, 1.0f, 0.0f)) {
                pl_m->vx = vx; pl_m->vy = vy;
                spawn_blood_streaks(game, pl_m->x, pl_m->y, rng_range(&game->rng, 0.0f, 360.0f));
            }
            game->damage_source = NULL;
        }
        if (game->ice_flower_feed >= 4u) {
            const float fx = game->ice_flower_x, fy = game->ice_flower_y;
            game->ice_flower_active = 0u;
            kill_all_enemies_for_secret_portal(game);
            nt_game_trigger_secret_event(game, NT_SEVENT_ICE_FLOWER, fx, fy);
        }
        return true;
    }
    return false;
}

void nt_game_on_throne_generator_destroyed_at(NtGame *game, float x, float y)
{
    /* BigGenerator/Destroy_0: 3 explosions, two drops, 6 ground flames and 35 rads. */
    unsigned k;
    if (!game) return;
    for (k = 0u; k < 3u; ++k) nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_NORMAL);
    if (nt_game_has_crown(game, NT_CROWN_GUNS)) { /* scrDrop(0, 60) */
        if (nt_rng_bounded(&game->rng, 100u) < 60u)
            (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 0), true, false, true);
    } else {
        for (k = 0u; k < 2u; ++k)
            (void)nt_game_spawn_enemy_drop(game, "Bandit", x, y, nt_rng_next(&game->rng));
    }
    spawn_ground_flames(game, x, y, 6u);
    (void)nt_game_spawn_rads_ex(game, x, y, 35u, 0.0f, 0.0f, false, false, 0u);
    emit_sfx(game, NT_SND_sndBigGeneratorBreak, NT_SFX_PLAY);
    if (game->throne_generators_broken == 3u) emit_sfx(game, NT_SND_sndNothingGenerators, NT_SFX_PLAY);
    nt_game_on_throne_generator_destroyed(game);
}

void nt_game_on_throne_generator_destroyed(NtGame *game)
{
    size_t i;
    if (!game) return;
    ++game->throne_generators_broken;
    if (game->throne_generators_broken == 4u && game->want_boss_loops == 0u) {
        for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
            NtGameBoss *b = &game->boss_storage[i];
            if (game->boss_used[i] && b->active && !b->dead && b->boss_id == NT_BOSS_NOTHING) {
                b->hp = b->hp > 2 ? (b->hp / 2) : 1; /* BigGenerator/Destroy_0.gml: halves Throne HP! */
            }
        }
    }
}

/* =========================================================================
 * Revisión 7 Etapa B: Boss Room Debug Controls & HUD Indicator (<= 320 px)
 * ========================================================================= */
void nt_game_debug_boss_toggle_freeze(NtGame *game)
{
    if (!game) return;
    game->debug_boss_frozen = (uint8_t)(!game->debug_boss_frozen);
}

void nt_game_debug_boss_force_attack(NtGame *game, uint8_t attack_slot)
{
    size_t i;
    if (!game) return;
    game->debug_boss_forced_attack = (uint8_t)(attack_slot % 4u);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        b->attack_mode = (uint8_t)(1u + (attack_slot % 3u));
        b->alarm1 = 1u;
        b->sleeping = 0u;
    }
}

void nt_game_debug_boss_toggle_hitboxes(NtGame *game)
{
    if (!game) return;
    game->debug_boss_show_hitboxes = (uint8_t)(!game->debug_boss_show_hitboxes);
}

size_t nt_game_format_boss_debug_hud(const NtGame *game, bool english, char *out, size_t out_size)
{
    const NtGameBoss *b;
    const NtBossData *bd;
    int w;
    if (!game || !out || !out_size) return 0u;
    b = nt_game_active_boss(game);
    bd = b ? nt_boss_by_id(b->boss_id) : NULL;
    if (!b || !bd) {
        w = snprintf(out, out_size, "%s", english ? "BOSS: NONE" : "JEFE: NINGUNO");
        return w > 0 ? (size_t)w : 0u;
    }
    w = snprintf(out, out_size, "%s P%u A1:%u PRJ:%u %s",
        english ? bd->name_en : bd->name_es,
        (unsigned)b->phase,
        (unsigned)b->alarm1,
        (unsigned)nt_game_live_projectiles(game),
        game->debug_boss_frozen ? (english ? "[FRZ]" : "[CONG]") : "");
    return w > 0 ? (size_t)w : 0u;
}
