/* Level transients, spawning and area population.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static void clear_level_transients(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i)
        if (game->projectile_used[i]) release_projectile(game, i, PROJECTILE_DESTROY_LEVEL);
    game->clearing_enemies = true;
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        NtEntity *entity = &game->entities.entities[i];
        NtEntityHandle h = { (uint16_t)i, entity->generation };
        if (entity->state == NT_ENTITY_ALIVE &&
            entity->type == NT_GAME_ENTITY_TYPE_MAGGOT)
            (void)nt_entity_destroy(&game->entities, h, game);
    }
    game->clearing_enemies = false;
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    memset(game->corpse_storage, 0, sizeof(game->corpse_storage));
    memset(game->pending_maggot_bursts, 0, sizeof(game->pending_maggot_bursts));
    game->corpse_ring.next = game->corpse_ring.count = 0;
    for (i = 0; i < NT_GAME_BOSS_CAPACITY; ++i) {
        if (game->boss_used[i]) {
            NtHandle bh = { (uint16_t)i, game->boss_generations[i] };
            game->boss_storage[i].active = 0u;
            (void)nt_pool_release(&game->boss_pool, bh);
        }
    }
    game->debug_boss_room_active = 0u;
    game->debug_event_room_active = 0u;
    game->debug_event_triggered = 0u;
    game->throne_active = 0u;
    game->can_oasis = 0u;
    game->secret_portal_area = 0;
    game->van_can_board = 0u;
    game->van_boarded = 0u;
    game->cuz_active = 0u;
    if (game->cuz_crying) emit_sfx(game, NT_SND_sndCuzCryNew, NT_SFX_STOP); /* YungCuz/Other_5.gml */
    game->cuz_crying = 0u;
    game->desk_pending = 0u;
    game->popo_waiting = 0u;
    game->want_boss_active = 0u;
    game->lil_hunter_wait = 0u;
    game->want_van_active = 0u;
    game->want_boss_count = 0u;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        NtHandle h = { (uint16_t)i, game->pickup_generations[i] };
        if (nt_pool_release(&game->pickup_pool, h)) ++game->pickups_cleared_on_level;
    }
    memset(game->decor_storage, 0, sizeof(game->decor_storage));
    memset(game->zaps, 0, sizeof(game->zaps));
    game->crown_pet.active = 0u; /* Player/Other_4.gml: respawns beside the player */
    memset(game->lasers, 0, sizeof(game->lasers));
    memset(game->blasts, 0, sizeof(game->blasts));
    game->cannon_charge = game->cannon_shots = 0u;
    game->decor_ring.next = 0;
    game->decor_ring.count = 0;
    memset(game->pending_pickup_storage, 0, sizeof(game->pending_pickup_storage));
    game->pending_pickup_head = game->pending_pickup_count = 0;
    /* All ability room entities have persistent:false in GML .yy -> cleared on area/level change. */
    memset(game->allies, 0, sizeof(game->allies));
    memset(game->mines, 0, sizeof(game->mines));
    memset(game->snares, 0, sizeof(game->snares));
    memset(game->strikes, 0, sizeof(game->strikes));
    memset(game->opened_chests, 0, sizeof(game->opened_chests));
    game->opened_chest_count = 0u;
    game->portal_active = game->portal_entering = game->portal_transition_ready = false;
    game->portal_spawn_ticks = game->portal_entry_ticks = 0;
    game->portal_disappear_ticks = 0;
    game->portal_animation_ticks = 0;
    game->portal_entry_rotation = 0.0f;
    game->portal_candidate_delay = 0;
    game->portal_candidate_valid = false;
    game->portal_terrain_tiles_destroyed = 0u;
    game->portal_player_hidden = false;
    game->portal_sucking = false;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) if (game->portal_used[i]) {
        NtHandle h = { (uint16_t)i, game->portal_generations[i] };
        (void)nt_pool_release(&game->portal_pool, h);
    }
    memset(game->portal_storage, 0, sizeof(game->portal_storage));
    memset(game->weapon_bursts, 0, sizeof(game->weapon_bursts));
}

static void restart_simple_level(NtGame *game)
{
    size_t i;
    NtEntity *player;
    if (!game) return;
    game->restarting_level = true;
    clear_level_transients(game);
    player = nt_entity_get(&game->entities, game->player);
    if (player) {
        player->x = game->level_start_x; player->y = game->level_start_y;
        player->vx = player->vy = 0.0f;
        player->hp = (int16_t)game->player_max_hp;
    }
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->player_image_index = 0.0f;
    game->player_invulnerability_ticks = 0;
    game->player_death_animation_ticks = 0;
    game->game_over = false;
    game->weapon_index = 0u;
    game->secondary_weapon_id = 0u;
    game->reload_frames = 0u;
    game->secondary_reload_frames = 0u;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    game->nochest = 0u;
    game->noradch = 0u;
    game->horror_spawned = 0u;
    game->popo_level = 0.0f;
    game->same_weapons_for = 0u;
    game->level_hard = 0u;
    game->last_weapon_sig_a = 0u;
    game->last_weapon_sig_b = 0u;
    nt_game_reset_progression(game, game->rng.state ^ 0x51A7BEEFu);
    nt_game_set_character(game, game->player_race_id);
    if (player) player->hp = (int16_t)game->player_max_hp;
    game->player_last_hp = game->player_max_hp;
    memset(game->ammo, 0, sizeof(game->ammo));
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    for (i = 0; i < game->initial_enemy_spawn_count; ++i) {
        const NtGameEnemySpawn spawn = game->initial_enemy_spawns[i];
        (void)spawn_enemy_with_flags(game, spawn.name ? spawn.name : "Maggot",
            spawn.x, spawn.y, spawn.seed, spawn.flags);
    }
    game->restarting_level = false;
    ++game->level_restarts;
}

static bool damage_player_impl(NtGame *game, float damage, float knockback_direction)
{
    NtEntity *player;
    if (!game || game->debug_map_active || game->debug_run_godmode ||
        game->portal_entering || damage <= 0.0f ||
        game->player_invulnerability_ticks) return false;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return false;
    player->hp = (int16_t)((float)player->hp - damage);
    /* Rogue Blast Armor (scrPlayerProcTakeDamage.gml:31-39): PopoExplosion on damage (hurts_player=0!).
       Super Blast Armor (Ultra B) triggers 4 extra ring blasts! */
    if (game->player_race_id == NT_RACE_ROGUE) {
        nt_game_spawn_explosion_typed(game, player->x, player->y, NT_EXPLO_ROGUE_BLAST);
        if (nt_game_has_ultra(game, NT_RACE_ROGUE, 2u)) {
            /* Three more, all at one random point 32 px away (+-2 px each). */
            const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            unsigned n;
            for (n = 0u; n < 3u; ++n)
                nt_game_spawn_explosion_typed(game,
                    player->x + cosf(a) * 32.0f + rng_range(&game->rng, -2.0f, 2.0f),
                    player->y - sinf(a) * 32.0f + rng_range(&game->rng, -2.0f, 2.0f),
                    NT_EXPLO_ROGUE_BLAST);
        }
    }
    /* Strong Spirit (Player/Step_0.gml:44,56): prevent lethal damage once per level! */
    if (player->hp <= 0 && game->strong_spirit_ready) {
        player->hp = 1;
        game->strong_spirit_ready = 0u;
        game->strong_spirit_can_refill = 0u;
        game->strong_spirit_index = 0.0f;
        game->player_invulnerability_ticks = 30u;
        emit_sfx(game, nt_game_mutant_sound(game->player_race_id, NT_MUTANT_LOWH), NT_SFX_PLAY);
    } else {
        game->player_invulnerability_ticks = 6u; /* scr_hit.gml:15-20 */
    }
    game->player_animation_state = NT_GAME_STATE_HURT;
    game->player_image_index = 0.0f; /* scr_hit/scr_hit.gml:24-25 */
    emit_sfx(game, race_sfx(game->player_race_id, false), NT_SFX_HIT);
    player->vx += cosf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    player->vy -= sinf(knockback_direction * NT_PI / 180.0f) * 4.0f;
    /* Sharp Teeth (scrPlayerProcTakeDamage.gml:6): deal 2x damage taken to all enemies on screen! */
    if (nt_game_has_mutation(game, NT_MUT_SHARP_TEETH)) {
        size_t ei;
        spawn_player_fx(game, NT_PFX_SHARP_TEETH, true, player->x, player->y, 7u);
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            NtGameEnemy *en = &game->enemy_storage[ei];
            NtEntity *te;
            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
            te = nt_entity_get(&game->entities, en->entity);
            if (te && te->state == NT_ENTITY_ALIVE && hypotf(te->x - player->x, te->y - player->y) <= 240.0f) {
                (void)nt_game_damage_enemy(game, en->entity, damage * 2.0f, 2.0f, 0.0f);
            }
        }
    }
    if (player->hp <= 0) {
        NtPlayerState *ps = &game->players[0];
        game->death_source = game->damage_source;
        if (!game->death_source) game->death_cause[0] = '\0'; /* never an earlier attacker's name */
        if (game->player_race_id != NT_RACE_FISH && game->player_race_id != NT_RACE_ROBOT)
            spawn_bubble_pop(game, player->x, player->y); /* Player/Destroy_0.gml:119-121 */
        if (game->player_race_id == NT_RACE_CHICKEN && ps->active && ps->bleed_ticks < 150u) {
            /* Chicken Hard to Kill (Player/Step_0.gml:232-276): headless bleed 0..150, -2 max_hp into headloses! */
            if (!ps->headless) {
                uint8_t loss = ps->max_hp >= 2u ? 2u : ps->max_hp;
                ps->headless = 1u;
                ps->bleed_ticks = 1u;
                nt_game_add_freeze(game, 60u); /* Player/Step_0.gml:275 */
                ps->headloses = (uint8_t)(ps->headloses + loss);
                ps->max_hp = (uint8_t)(ps->max_hp - loss);
                game->player_max_hp = (float)ps->max_hp +
                    (nt_game_has_mutation(game, NT_MUT_RHINO_SKIN) ? 4.0f : 0.0f);
                spawn_blood_streaks(game, player->x, player->y, 0.0f);
                emit_sfx(game, NT_SND_sndChickenLoseHead, NT_SFX_PLAY);
                emit_sfx(game, NT_SND_sndChickenHeadlessLoop, NT_SFX_LOOP);
            }
            player->hp = 0;
        } else if (game->player_race_id == NT_RACE_MELTING &&
                   on_revive_circle(game, player->x, player->y)) {
            turn_into_skeleton(game, player);
        } else {
            const NtPlayableCharacter *ch = nt_playable_character_by_id(game->player_race_id);
            game->player_death_animation_ticks = ch ? ch->dead_ticks : nt_base_character.death_animation_ticks;
            ++game->player_deaths;
            if (game->player_race_id == NT_RACE_FROG) frog_burst(game, player->x, player->y);
            if (nt_game_has_crown(game, NT_CROWN_DEATH)) {
                unsigned n;
                const float px = player->x, py = player->y;
                emit_sfx(game, NT_SND_sndExplosionXL, NT_SFX_HIT_BIG);
                for (n = 0u; n < 20u; ++n)
                    nt_game_spawn_explosion_typed(game, px + rng_range(&game->rng, -1.0f, 1.0f),
                        py + rng_range(&game->rng, -1.0f, 1.0f), NT_EXPLO_NORMAL);
            }
        }
    }
    return true;
}

bool nt_game_damage_player(NtGame *game, float damage, float knockback_direction)
{
    static NtPlayerSlot saved;
    bool result;
    /* Co-op: an enemy, shot or blast that picked the partner as its target hurts the partner. */
    if (game && game->active_player_count > 1u && game->ai_ref_valid && !game->partner_in_turn &&
        nt_game_player(game) == nt_entity_get_const(&game->entities, game->partner.player)) {
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
        game->ai_ref_valid = 0u; /* now the partner is the player in turn */
        result = damage_player_impl(game, damage, knockback_direction);
        game->partner_in_turn = 0u;
        nt_player_slot_save(game, &game->partner);
        nt_player_slot_load(game, &saved);
        game->ai_ref_valid = 1u;
        game->damage_source = NULL;
        return result;
    }
    result = damage_player_impl(game, damage, knockback_direction);
    /* A name lasts for its own hit, landed or refused: a Big Dog charge soaked by
       invulnerability used to be blamed for whatever killed you next. */
    if (game) game->damage_source = NULL;
    return result;
}

static void resolve_enemy_player_contacts(NtGame *game)
{
    uint8_t visited[NT_GAME_ENEMY_CAPACITY] = {0};
    int cx, cy, ox, oy;
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    if (!player || !game->map_width || !game->map_height) return;
    if (game->debug_map_active) {
        /* In Debug Map, Exploder & SuperFrog still detonate on contact with the dummy
           (Exploder/Collision_Player.gml:4-5, SuperFrog/Collision_Player.gml:1-2). */
        size_t i;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            NtGameEnemy *enemy = &game->enemy_storage[i];
            NtEntity *entity;
            if (!game->enemy_used[i] || !enemy->active || enemy->dead || !enemy->source) continue;
            if (strcmp(enemy->source->name, "Exploder") != 0 &&
                strcmp(enemy->source->name, "SuperFrog") != 0) continue;
            entity = nt_entity_get(&game->entities, enemy->entity);
            if (!entity) continue;
            if (entity->x + enemy->mask_right >= game->debug_dummy_x - nt_player_mask_extents[0] &&
                entity->x - enemy->mask_left <= game->debug_dummy_x + nt_player_mask_extents[1] &&
                entity->y + enemy->mask_bottom >= game->debug_dummy_y - nt_player_mask_extents[2] &&
                entity->y - enemy->mask_top <= game->debug_dummy_y + nt_player_mask_extents[3]) {
                (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
            }
        }
        return;
    }
    cx = (int)floorf(player->x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(player->y / NT_GAME_TILE_SIZE);
    for (oy = -1; oy <= 1; ++oy) for (ox = -1; ox <= 1; ++ox) {
      const int tx = cx + ox, ty = cy + oy;
      int16_t slot;
      if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
      slot = game->enemy_grid_heads[(size_t)ty * game->map_width + (size_t)tx];
      while (slot >= 0) {
        const size_t i = (size_t)slot;
        NtHandle pool_handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        bool overlap;
        slot = game->enemy_grid_next[i];
        if (visited[i] || !game->enemy_used[i]) continue;
        visited[i] = 1u;
        pool_handle.index = (uint16_t)i;
        pool_handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, pool_handle);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!enemy || !entity) continue;
        overlap = entity->x + enemy->mask_right >= player->x - nt_player_mask_extents[0] &&
            entity->x - enemy->mask_left <= player->x + nt_player_mask_extents[1] &&
            entity->y + enemy->mask_bottom >= player->y - nt_player_mask_extents[2] &&
            entity->y - enemy->mask_top <= player->y + nt_player_mask_extents[3];
        if (!overlap) continue;
        /* GammaGuts/Collision_enemy.gml: 6 damage; a kill blasts 8 damage within 32 px. */
        if (nt_game_has_mutation(game, NT_MUT_GAMMA_GUTS) && !enemy->is_prop) {
            (void)nt_game_damage_enemy(game, enemy->entity, 6.0f, 3.0f, 0.0f);
            if (enemy->dead || entity->hp <= 0) {
                size_t j;
                for (j = 0u; j < NT_GAME_ENEMY_CAPACITY; ++j) {
                    NtGameEnemy *o = &game->enemy_storage[j];
                    const NtEntity *oe;
                    if (!game->enemy_used[j] || !o->active || o->dead || o->is_prop) continue;
                    oe = nt_entity_get_const(&game->entities, o->entity);
                    if (oe && hypotf(oe->x - player->x, oe->y - player->y) <= 32.0f)
                        (void)nt_game_damage_enemy(game, o->entity, 8.0f, 0.0f, 0.0f);
                }
                spawn_player_fx(game, NT_PFX_GAMMA_BLAST, false, player->x, player->y, 3u);
                emit_sfx(game, NT_SND_sndGammaGutsKill, NT_SFX_PLAY);
                continue;
            }
        }
        if (enemy->source && (strcmp(enemy->source->name, "Exploder") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0 ||
            strcmp(enemy->source->name, "ExploFreak") == 0 ||
            strcmp(enemy->source->name, "RadMaggot") == 0)) {
            /* Exploder/Collision_Player.gml:4-5 & SuperFrog/Collision_Player.gml:1-2:
               event_inherited() contact damage, then hp = 0 (instant detonation!). */
            if (enemy->melee_damage > 0.0f && enemy->can_melee &&
                !game->player_invulnerability_ticks) {
                const float angle = atan2f(entity->y - player->y,
                    entity->x - player->x) * 180.0f / NT_PI;
                game->damage_source = enemy->source ? enemy->source->name : NULL;
                (void)nt_game_damage_player(game, enemy->melee_damage, angle);
            }
            (void)nt_game_damage_enemy(game, enemy->entity, 999.0f, 0.0f, 0.0f);
            if (player->hp <= 0) return;
            continue;
        }
        if (enemy->melee_damage > 0.0f && enemy->can_melee &&
            !game->player_invulnerability_ticks) {
            const float angle = atan2f(entity->y - player->y,
                entity->x - player->x) * 180.0f / NT_PI;
            game->damage_source = enemy->source ? enemy->source->name : NULL;
            if (!nt_game_damage_player(game, enemy->melee_damage, angle)) return;
            enemy->can_melee = 0u;
            enemy->melee_cooldown_ticks = 30u; /* enemy/Collision_Player.gml:12-13 */
            entity->vx += cosf(angle * NT_PI / 180.0f); /* size<=2 push, same event */
            entity->vy -= sinf(angle * NT_PI / 180.0f);
            if (player->hp <= 0) return;
        }
        if (enemy->melee_damage > 0.0f && !game->player_invulnerability_ticks &&
            player->hp <= 0) return;
      }
    }
}

static bool spawn_enemy_with_flags(NtGame *game, const char *name, float x,
    float y, uint32_t seed, uint16_t flags)
{
    NtGameEnemy *enemy = NULL;
    const NtEnemyData *data;
    NtHandle pool_handle;
    NtEntityHandle entity_handle;
    NtEntity *entity;
    NtEntityOps ops;
    NtRng local_rng;
    if (game && name && !game->debug_map_active && strcmp(name, "Gator") == 0) {
        nt_rng_seed(&local_rng, seed ^ 0xB0FF6A70u);
        if (nt_rng_bounded(&local_rng, 30u) < game->level_hard)
            name = "BuffGator"; /* Gator/Create_0.gml */
    }
    /* Scorpion/Create_0.gml:25-29, SnowTank/Create_0.gml:30-36: gold variant past sub-area 1. */
    if (game && name && game->current_subarea > 1u) {
        const bool scorpion = strcmp(name, "Scorpion") == 0;
        if (scorpion || strcmp(name, "SnowTank") == 0) {
            float range = scorpion ? 30.0f : 40.0f;
            if (nt_game_has_crown(game, NT_CROWN_BLOOD)) range *= 0.7f;
            if (rng_range(&game->rng, 0.0f, range) < 1.0f + (float)game->want_boss_loops * 5.0f)
                name = scorpion ? "GoldScorpion" : "GoldSnowTank";
        }
    }
    data = enemy_data_named(name);
    if (!game || !data || (!data->enemy_object && !(flags & NT_SPAWN_FLAG_PROP))) return false;
    pool_handle = nt_pool_alloc(&game->enemy_pool, (void **)&enemy);
    if (pool_handle.index == UINT16_MAX || !enemy) {
        size_t index;
        NtSpawnRequest request;
        if (game->servicing_enemy_queue) return false;
        for (index = 0; index < nt_area1_enemy_count; ++index)
            if (&nt_area1_enemy_data[index] == data) break;
        if (index >= nt_area1_enemy_count || x > INT16_MAX || y > INT16_MAX ||
            x < INT16_MIN || y < INT16_MIN) return false;
        request.kind = (uint16_t)index; request.flags = flags;
        request.x = (int16_t)x; request.y = (int16_t)y; request.seed = seed;
        if (!nt_spawn_queue_push(&game->enemy_spawn_queue, request)) {
            ++game->enemy_spawn_failures;
            return false;
        }
        if (flags & NT_SPAWN_FLAG_PROP)
            nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
        return true;
    }
    ops.update = enemy_update; ops.draw = enemy_draw; ops.destroy = enemy_destroy;
    if (!nt_entity_register_type(&game->entities, NT_GAME_ENTITY_TYPE_MAGGOT, ops)) {
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
        return false;
    }
    entity_handle = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_MAGGOT);
    entity = nt_entity_get(&game->entities, entity_handle);
    if (!entity) {
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
        return false;
    }
    memset(enemy, 0, sizeof(*enemy));
    enemy->entity = entity_handle;
    enemy->source = data;
    enemy->drop_seed = seed;
    enemy->max_hp = data->max_hp;
    if (!(flags & NT_SPAWN_FLAG_PROP) && game->want_boss_loops) /* enemy/Create_0.gml:7 */
        enemy->max_hp = ceilf(enemy->max_hp * (1.0f + (float)game->want_boss_loops / 20.0f));
    if (!(flags & NT_SPAWN_FLAG_PROP) && nt_game_has_mutation(game, NT_MUT_SCARIER_FACE)) {
        /* scrEnemyApplyCreationEffects.gml:18: Scarier Face reduces enemy HP by 20%! */
        const float sf = ceilf(enemy->max_hp * 0.8f);
        enemy->max_hp = sf < 1.0f ? 1.0f : sf;
    }
    /* scrEnemyApplyCreationEffects.gml:34 (bosses are exempt). */
    if (!(flags & NT_SPAWN_FLAG_PROP) && nt_game_has_crown(game, NT_CROWN_LUCK) &&
        nt_rng_bounded(&game->rng, 10u) == 0u)
        enemy->max_hp = 1.0f;
    enemy->melee_damage = data->melee_damage;
    enemy->mask_left = data->mask_left; enemy->mask_right = data->mask_right;
    enemy->mask_top = data->mask_top; enemy->mask_bottom = data->mask_bottom;
    enemy->active = 1u;
    enemy->animation_state = NT_GAME_STATE_IDLE;
    enemy->can_melee = 1u;
    enemy->give_kill = (flags & NT_SPAWN_FLAG_NO_KILL_CREDIT) ? 0u : 1u;
    enemy->is_prop = (flags & NT_SPAWN_FLAG_PROP) ? 1u : 0u;
    memcpy(entity->user.bytes, &pool_handle.index, sizeof(pool_handle.index));
    memcpy(entity->user.bytes + sizeof(pool_handle.index), &pool_handle.generation,
        sizeof(pool_handle.generation));
    entity->x = x; entity->y = y;
    entity->hp = (int16_t)enemy->max_hp; /* generated Create_0.gml value (+ Scarier Face if active) */
    /* Prevent enemies from spawning directly stacked on top of each other. */
    if (!game->debug_map_active && game->tiles) {
        size_t e_i;
        bool overlaps = false;
        for (e_i = 0; e_i < NT_GAME_ENEMY_CAPACITY; ++e_i) {
            const NtGameEnemy *other = &game->enemy_storage[e_i];
            const NtEntity *oe;
            if (!game->enemy_used[e_i] || other == enemy || !other->active) continue;
            oe = nt_entity_get_const(&game->entities, other->entity);
            if (oe && hypotf(oe->x - entity->x, oe->y - entity->y) < 14.0f) {
                overlaps = true;
                break;
            }
        }
        if (overlaps) {
            static const float radii[2] = { 16.0f, 24.0f };
            size_t r_i, a_i;
            bool placed_free = false;
            for (r_i = 0; r_i < 2u && !placed_free; ++r_i) {
                for (a_i = 0; a_i < 8u && !placed_free; ++a_i) {
                    const float ang = (float)a_i * (NT_PI * 0.25f);
                    const float tx = x + cosf(ang) * radii[r_i];
                    const float ty = y - sinf(ang) * radii[r_i];
                    bool taken = false;
                    if (enemy_blocked(game, enemy, tx, ty)) continue;
                    for (e_i = 0; e_i < NT_GAME_ENEMY_CAPACITY; ++e_i) {
                        const NtGameEnemy *other = &game->enemy_storage[e_i];
                        const NtEntity *oe;
                        if (!game->enemy_used[e_i] || other == enemy || !other->active) continue;
                        oe = nt_entity_get_const(&game->entities, other->entity);
                        if (oe && hypotf(oe->x - tx, oe->y - ty) < 14.0f) { taken = true; break; }
                    }
                    if (!taken) { entity->x = tx; entity->y = ty; placed_free = true; }
                }
            }
        }
    }
    nt_rng_seed(&local_rng, seed);
    enemy->facing = nt_rng_bounded(&local_rng, 2u) ? 1 : -1;
    enemy->weapon_flip = data->weapon_flip ? data->weapon_flip : 1;
    if (data->weapon_angle_min != 0.0f || data->weapon_angle_max != 0.0f)
        enemy->weapon_angle_offset = rng_range(&local_rng, data->weapon_angle_min,
            data->weapon_angle_max);
    if (flags & NT_SPAWN_FLAG_MAGGOT_BURST) {
        const uint32_t child_index = (uint32_t)((flags >> 8) & 7u);
        const uint32_t parent_seed = seed - child_index * 0x9E3779B9u;
        NtRng burst_rng;
        float angle;
        nt_rng_seed(&burst_rng, parent_seed ^ 0xC001D00Du);
        angle = (float)nt_rng_bounded(&burst_rng, 36000u) / 100.0f +
            (float)child_index * 60.0f;
        entity->vx = cosf(angle * NT_PI / 180.0f) * 4.0f;
        entity->vy = -sinf(angle * NT_PI / 180.0f) * 4.0f;
    }
    enemy->alarm_ticks = (uint16_t)(nt_rng_next(&local_rng) % 90u + 90u);
    enemy->wander_angle = (float)(nt_rng_next(&local_rng) % 360u);
    if (strcmp(name, "Maggot") == 0) enemy->alarm_ticks = (uint16_t)(30u + nt_rng_next(&local_rng) % 21u);
    if (strcmp(name, "BigMaggot") == 0) enemy->alarm_ticks = (uint16_t)(45u + nt_rng_next(&local_rng) % 10u); /* BigMaggot/Create_0.gml:19 */
    if (strcmp(name, "JungleFly") == 0) enemy->alarm_ticks = (uint16_t)(50u + nt_rng_next(&local_rng) % 10u); /* Create_0.gml:24 */
    if (strcmp(name, "Mimic") == 0 || strcmp(name, "WepMimic") == 0 ||
        strcmp(name, "SuperMimic") == 0) {
        size_t profile;
        for (profile = 0; profile < nt_chest_data_count; ++profile) {
            if (strcmp(nt_chest_data[profile].name, name) == 0) {
                const uint16_t span = nt_chest_data[profile].reveal_max -
                    nt_chest_data[profile].reveal_min;
                enemy->alarm_ticks = (uint16_t)(nt_chest_data[profile].reveal_min +
                    (span ? nt_rng_bounded(&local_rng, (uint32_t)span + 1u) : 0u));
                break;
            }
        }
    }
    strict_ai_spawn(&local_rng, enemy, name);
    if (strcmp(name, "SuperFrog") == 0) {
        enemy->alarm2_ticks = 5u;
        spawn_toxic_gas(game, x, y, 10u); /* SuperFrog/Create_0.gml */
    }
    if (strcmp(name, "Bandit") == 0) enemy->alarm_ticks = (uint16_t)(30u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:24 */
    if (strcmp(name, "Sniper") == 0) enemy->alarm_ticks = (uint16_t)(60u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:19 */
    if (strcmp(name, "MeleeBandit") == 0) {
        enemy->alarm_ticks = game->debug_map_active ? 60u : (uint16_t)(90u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:19 */
        if (game->debug_map_active || (nt_rng_next(&local_rng) % 5u != 0u)) enemy->rage = 2u; /* MeleeFake ambush (80% in levels, 100% in Debug) */
    }
    if (strcmp(name, "JungleAssassin") == 0) {
        enemy->alarm_ticks = game->debug_map_active ? 30u : 60u;
        enemy->rage = 2u; /* JungleAssassinHide ambush */
    }
    if (strcmp(name, "Turret") == 0) {
        /* BecomeTurret starts underground (rage=2), pops up with sprTurretAppear (rage=1) -> active (rage=0). */
        enemy->rage = 2u;
        enemy->alarm_ticks = game->debug_map_active ? 15u : (uint16_t)(60u + nt_rng_next(&local_rng) % 60u);
    }
    if (strcmp(name, "HostileHorror") == 0) { /* HostileHorror/Create_0 */
        enemy->alarm_ticks = (uint16_t)(60u + nt_rng_next(&local_rng) % 10u);
        enemy->extra_raddrop = 90u;
        clear_walls_box(game, entity->x, entity->y, 32.0f);
    }
    if (strcmp(name, "Ratking") == 0) enemy->alarm_ticks = (uint16_t)(1u + nt_rng_next(&local_rng) % 90u); /* Create_0.gml:22 */
    {
        const bool f = (enemy->drop_seed & 1u) != 0u;
        uint16_t enter = NT_SND_NONE;
        if (strcmp(name, "Grunt") == 0) enter = f ? NT_SND_sndGruntEnterF : NT_SND_sndGruntEnterM;
        else if (strcmp(name, "Inspector") == 0) enter = f ? NT_SND_sndInspectorEnterF : NT_SND_sndInspectorEnterM;
        else if (strcmp(name, "Shielder") == 0) enter = f ? NT_SND_sndShielderEnterF : NT_SND_sndShielderEnterM;
        else if (strcmp(name, "EliteGrunt") == 0) enter = NT_SND_sndEliteGruntEnter;
        else if (strcmp(name, "EliteInspector") == 0) enter = NT_SND_sndEliteInspectorEnter;
        else if (strcmp(name, "EliteShielder") == 0) enter = NT_SND_sndEliteShielderEnter;
        else if (strcmp(name, "PopoFreak") == 0) enter = NT_SND_sndFreakPopoEnter;
        else if (strcmp(name, "FastRat") == 0) enter = NT_SND_sndFastRatSpawn;
        emit_sfx(game, enter, NT_SFX_PLAY);
    }
    if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0) enemy->ammo = 10u;
    if (strcmp(name, "Scorpion") == 0 || strcmp(name, "GoldScorpion") == 0 ||
        strcmp(name, "Turtle") == 0) /* Create_0.gml: alarm[1] = 30 + random(90) */
        enemy->alarm_ticks = (uint16_t)(30u + nt_rng_next(&local_rng) % 90u);
    if (strcmp(name, "Crab") == 0) /* Crab/Create_0.gml: alarm[1] = 50 + random(90) */
        enemy->alarm_ticks = (uint16_t)(50u + nt_rng_next(&local_rng) % 90u);
    if (strcmp(name, "JungleFly") == 0) enemy->ammo = 3u; /* JungleFly/Create_0.gml: ammo=3 */
    if (strcmp(name, "SnowBotCar") == 0) enemy->ammo = 1u; /* Starts carrying car */
    if (strcmp(name, "Jock") == 0) enemy->ammo = 5u; /* Jock/Create_0.gml:22 */
    if (strcmp(name, "Turtle") == 0) enemy->melee_damage = 0.0f; /* Turtle/Other_10.gml:6-8: 4 only while spinning */
    if (strcmp(name, "PopoFreak") == 0 && !game->debug_map_active)
        clear_walls_box(game, entity->x, entity->y, 32.0f); /* PopoFreak/Create_0.gml:21: PortalClear */
    if (strcmp(name, "Salamander") == 0) enemy->weapon_angle_offset = rng_range(&game->rng, 0.0f, 6.2f); /* Salamander/Create_0.gml:5 */
    if (!(flags & NT_SPAWN_FLAG_NO_KILL_CREDIT) && !game->restarting_level &&
        game->initial_enemy_spawn_count < NT_GAME_INITIAL_ENEMY_CAPACITY) {
        NtGameEnemySpawn *spawn = &game->initial_enemy_spawns[game->initial_enemy_spawn_count++];
        spawn->name = data->name; spawn->x = x; spawn->y = y; spawn->seed = seed;
        spawn->flags = flags;
    }
    if (!game->servicing_enemy_queue && !enemy->is_prop &&
        !(strcmp(name, "Turret") == 0 && enemy->rage == 2u))
        nt_spawn_queue_enemy_added(&game->enemy_spawn_queue);
    return true;
}
bool nt_game_spawn_enemy(NtGame *game, const char *name, float x, float y,
    uint32_t seed)
{
    /* Barrel, GoldBarrel, RadChest, RadMaggotChest are destructible props/canisters. */
    const bool is_prop = name && (strcmp(name, "Barrel") == 0 ||
        strcmp(name, "GoldBarrel") == 0 || strcmp(name, "ToxicBarrel") == 0 ||
        strcmp(name, "RadChest") == 0 || strcmp(name, "RadChestBig") == 0 ||
        strcmp(name, "RadMaggotChest") == 0 ||
        strcmp(name, "SnowMan") == 0 || strcmp(name, "WaterMine") == 0 ||
        strcmp(name, "TutorialTarget") == 0);
    const uint16_t flags = is_prop ? NT_SPAWN_FLAG_PROP : 0u;
    return spawn_enemy_with_flags(game, name, x, y, seed, flags);
}

bool nt_game_spawn_maggot(NtGame *game, float x, float y, uint32_t seed)
{
    return nt_game_spawn_enemy(game, "Maggot", x, y, seed);
}

size_t nt_game_live_enemies(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        if (game->enemy_used[i] && game->enemy_storage[i].active &&
            !game->enemy_storage[i].dead && !game->enemy_storage[i].is_prop)
            ++count;
    }
    return count;
}

uint32_t nt_game_logical_enemies(const NtGame *game)
{
    uint32_t vans = 0u;
    size_t i;
    if (!game) return 0u;
    /* scr_check_enemies subtracts instance_number(Van): the van never holds the level open. */
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (game->boss_used[i] && game->boss_storage[i].active && !game->boss_storage[i].dead &&
            game->boss_storage[i].boss_id == NT_BOSS_VAN)
            ++vans;
    return game->enemy_spawn_queue.logical_enemies +
        (uint32_t)nt_game_live_bosses(game) - vans +
        ((game->want_boss_active && game->current_subarea == 3u) ? (uint32_t)game->want_boss_count : 0u);
}

size_t nt_game_queued_enemies(const NtGame *game)
{
    return game ? game->enemy_spawn_queue.count : 0u;
}

static void service_enemy_queue(NtGame *game)
{
    NtSpawnRequest request;
    if (!game || !game->enemy_spawn_queue.count ||
        game->enemy_pool.live >= NT_GAME_ENEMY_CAPACITY) return;
    if (!nt_spawn_queue_pop(&game->enemy_spawn_queue, &request)) return;
    if (request.kind >= nt_area1_enemy_count) {
        nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
        ++game->enemy_spawn_failures;
        return;
    }
    game->servicing_enemy_queue = true;
    if (!spawn_enemy_with_flags(game, nt_area1_enemy_data[request.kind].name,
            request.x, request.y, request.seed, request.flags)) {
        /* Restore the request without changing the logical total. */
        game->enemy_spawn_queue.head = (game->enemy_spawn_queue.head +
            game->enemy_spawn_queue.capacity - 1u) % game->enemy_spawn_queue.capacity;
        game->enemy_spawn_queue.entries[game->enemy_spawn_queue.head] = request;
        ++game->enemy_spawn_queue.count;
        ++game->enemy_spawn_failures;
    }
    game->servicing_enemy_queue = false;
}

static void service_maggot_bursts(NtGame *game)
{
    size_t i;
    if (!game) return;
    for (i = 0; i < NT_GAME_SPAWN_QUEUE_CAPACITY; ++i) {
        NtGamePendingMaggotBurst *burst = &game->pending_maggot_bursts[i];
        unsigned child;
        if (!burst->active) continue;
        if (burst->ticks) --burst->ticks;
        if (burst->ticks) continue;
        { /* MaggotExplosion/Create_0: six smoke puffs and three blood streaks */
            unsigned s;
            for (s = 0u; s < 6u; ++s)
                spawn_weapon_fx(game, 19u, burst->x, burst->y, cosf((float)s * 1.0471976f) * 4.5f,
                    sinf((float)s * 1.0471976f) * 4.5f, 0.0f, 10u);
            spawn_blood_streaks(game, burst->x, burst->y, rng_range(&game->rng, 0.0f, 360.0f));
        }
        /* MaggotExplosion/Alarm_0.gml:1-12 creates six, +60 degrees each. */
        for (child = 0; child < 6u; ++child)
            (void)spawn_enemy_with_flags(game, "Maggot", burst->x, burst->y,
                burst->seed + child * 0x9E3779B9u,
                NT_SPAWN_FLAG_NO_KILL_CREDIT | NT_SPAWN_FLAG_MAGGOT_BURST |
                (uint16_t)(child << 8));
        burst->active = 0u;
    }
}

bool nt_game_spawn_area1_population(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t width, uint16_t subarea, uint16_t loops,
    uint32_t seed)
{
    size_t placed = 0, used_count = 0, used[8];
    NtRng rng;
    /* hard=0: floor is tested while enemy_count < 3 in scrPopulate:183-190.
       A single scrPopEnemies branch can request three Bandits, so the per-floor
       burst can take the population above that threshold, as in the source. */
    const unsigned cap = 3u;
    unsigned floor_calls = 0;
    if (!game || !flags || !width || !count || subarea < 1u || subarea > 3u)
        return false;
    nt_rng_seed(&rng, seed);
    game->current_subarea = (uint8_t)subarea;
    while (floor_calls < cap && nt_game_logical_enemies(game) < cap) {
        size_t i, valid_count = 0, rank, cell = count;
        int x, y;
        uint32_t branch_roll;
        bool spawn_barrel = false;
        size_t choice_index;
        const NtEnemySpawnChoice *choice = NULL;
        const NtEntity *player = nt_game_player(game);
        for (i = 0; i < count; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t j;
            bool used_cell = false;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || i >= (size_t)game->map_width * game->map_height ||
                game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            for (j = 0; j < used_count; ++j) if (used[j] == i) used_cell = true;
            if (!used_cell) ++valid_count;
        }
        if (!valid_count) break;
        rank = nt_rng_bounded(&rng, (uint32_t)valid_count);
        for (i = 0; i < count; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t j;
            bool used_cell = false;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || i >= (size_t)game->map_width * game->map_height ||
                game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            for (j = 0; j < used_count; ++j) if (used[j] == i) used_cell = true;
            if (used_cell) continue;
            if (!rank--) { cell = i; break; }
        }
        if (cell == count) break;
        if (used_count < sizeof(used) / sizeof(used[0])) used[used_count++] = cell;
        ++floor_calls;
        i = cell;
        x = (int)(i % width); y = (int)(i / width);
        /* GML styleb = !rng_float(...,6), and rng_next_float divides by
           rng_m-1 (2147483647): true only when the generation RNG returns 0.
           C uses an independent RNG and per-candidate sampling because the
           generated map does not retain FloorMaker ownership. */
        if (nt_rng_bounded(&rng, 2147483647u) == 0u) {
            const uint32_t styleb_weight = nt_rng_bounded(&rng, 4u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (strstr(nt_area1_spawn_choices[choice_index].condition, "styleb") &&
                    nt_area1_spawn_choices[choice_index].weight_index == styleb_weight) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else if (loops && nt_rng_bounded(&rng, 1000u) <
                (loops <= 2u ? loops * 250u :
                    (unsigned)(((uint32_t)(loops - 1u) * 1000u) / loops))) {
            const uint32_t loop_weight = nt_rng_bounded(&rng, 9u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (nt_area1_spawn_choices[choice_index].branch == 0u &&
                    nt_area1_spawn_choices[choice_index].weight_index == loop_weight) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else if ((branch_roll = nt_rng_bounded(&rng, 7u)) == 0u) {
            /* GML random(7)<1 branch: MaggotSpawn/Scorpion. */
            {
              uint32_t weighted = nt_rng_bounded(&rng, 2u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index) {
                const NtEnemySpawnChoice *candidate = &nt_area1_spawn_choices[choice_index];
                if (strstr(candidate->condition, "random(7)") &&
                    candidate->weight_index == weighted) {
                    choice = candidate; break;
                }
            }
            }
        } else if (nt_rng_bounded(&rng, 30u) == 0u) {
            /* scrPopEnemies.gml:30-35 creates one Barrel and three Bandits. */
            spawn_barrel = true;
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index)
                if (strcmp(nt_area1_spawn_choices[choice_index].enemy_name, "Bandit") == 0 &&
                    strstr(nt_area1_spawn_choices[choice_index].condition, "random(30)")) {
                    choice = &nt_area1_spawn_choices[choice_index]; break;
                }
        } else {
            /* Default weighted list is generated from scrPopEnemies.gml. */
            const uint32_t weighted = nt_rng_bounded(&rng, 8u);
            for (choice_index = 0; choice_index < nt_area1_spawn_choice_count; ++choice_index) {
                const NtEnemySpawnChoice *candidate = &nt_area1_spawn_choices[choice_index];
                if (strcmp(candidate->condition, "else") == 0 &&
                    candidate->weight_index == weighted) { choice = candidate; break; }
            }
        }
        if (!choice || choice->subarea_min > subarea || choice->subarea_max < subarea)
            continue;
        {
            unsigned repeats = choice->calls_per_floor;
            if (spawn_barrel)
                (void)spawn_enemy_with_flags(game, "Barrel",
                    (float)x * NT_GAME_TILE_SIZE + 16.0f,
                    (float)y * NT_GAME_TILE_SIZE + 16.0f,
                    nt_rng_next(&rng), NT_SPAWN_FLAG_PROP | NT_SPAWN_FLAG_NO_KILL_CREDIT);
            while (repeats-- && placed < NT_GAME_INITIAL_ENEMY_CAPACITY) {
                const char *enemy_name = choice->enemy_name;
            const float px = (float)x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
            const float py = (float)y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                /* __spawn uses bbox_center + orandom(2); xorshift is a documented
                   deterministic approximation, not GameMaker's RNG sequence. */
                if (nt_game_spawn_enemy(game, enemy_name,
                        px + ((int)nt_rng_bounded(&rng, 5u) - 2),
                        py + ((int)nt_rng_bounded(&rng, 5u) - 2),
                        nt_rng_next(&rng) ^ (uint32_t)i)) ++placed;
            }
        }
    }
    return true;
}

static bool chest_near(const NtGame *game, float x, float y, float radius)
{
    size_t i;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
        if (game->pickup_used[i] && is_chest_pickup(game->pickup_storage[i].type) &&
            hypotf(game->pickup_storage[i].x - x, game->pickup_storage[i].y - y) < radius) return true;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        const NtEntity *ent;
        if (!game->enemy_used[i] || !e->active || !e->source || !strstr(e->source->name, "Chest")) continue;
        ent = nt_entity_get_const(&game->entities, e->entity);
        if (ent && hypotf(ent->x - x, ent->y - y) < radius) return true;
    }
    return false;
}

static bool spawn_world_branch_at(NtGame *game, int16_t area_id,
    uint16_t subarea, uint16_t max_subarea, uint16_t loops,
    float px, float py, bool floor_styleb, NtRng *rng)
{
    /* Select one matching branch from nt_world_spawn_choices (scrPopEnemies.gml). */
    const bool is_last = (subarea >= max_subarea);
    const bool use_loop = loops > 0u && nt_rng_bounded(rng, 1000u) <
        (loops <= 2u ? (unsigned)loops * 250u :
            (unsigned)(((uint32_t)(loops - 1u) * 1000u) / loops));
    const bool use_styleb = floor_styleb; /* scrPopEnemies.gml reads the Floor's styleb */
    uint16_t branches[16];
    uint16_t branch_weights[16];
    size_t branch_count = 0, i;
    int16_t chosen_branch = -1;
    uint16_t chosen_weight_count = 0;

    if ((area_id == 7 || area_id == 106) && is_last) return false; /* scrPopEnemies.gml:113,171 */
    if (area_id == 7 && nt_rng_next(rng) % 2u == 0u) return false; /* scrPopEnemies.gml:113 random(2) > 1 */
    if (area_id == 106 && nt_rng_bounded(rng, 12u) != 0u &&
        nt_game_logical_enemies(game) > 0u) return false; /* scrPopEnemies.gml:172 random(12) < 1 */
    if (area_id == 3 && (nt_rng_bounded(rng, 5u) >= 4u ||
        (is_last && nt_rng_bounded(rng, 2u) != 0u))) return false; /* scrPopEnemies.gml:57 */
    for (i = 0; i < nt_world_spawn_choice_count; ++i) {
        const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
        size_t j;
        bool seen = false;
        if (c->area_id != area_id) continue;
        /* scrPopEnemies.gml:57: Scrapyards 3-3 halves spawn chance (already rolled above) but STILL spawns normal enemies alongside Big Dog! */
        if (c->not_last && is_last && area_id != 3) continue;
        for (j = 0; j < branch_count; ++j) if (branches[j] == c->branch) { seen = true; break; }
        if (!seen && branch_count < 16u) {
            branches[branch_count] = c->branch;
            branch_weights[branch_count] = c->weight_count;
            ++branch_count;
        }
    }
    if (!branch_count) return false;
    /* Match loop / styleb / chance branches in source order. */
    for (i = 0; i < branch_count; ++i) {
        size_t k;
        const NtWorldSpawnChoice *head = NULL;
        for (k = 0; k < nt_world_spawn_choice_count; ++k) {
            if (nt_world_spawn_choices[k].area_id == area_id &&
                nt_world_spawn_choices[k].branch == branches[i]) {
                head = &nt_world_spawn_choices[k];
                break;
            }
        }
        if (!head) continue;
        if (head->is_loop) {
            if (use_loop) { chosen_branch = (int16_t)branches[i]; chosen_weight_count = branch_weights[i]; break; }
            continue;
        }
        if (head->is_styleb) {
            if (use_styleb) { chosen_branch = (int16_t)branches[i]; chosen_weight_count = branch_weights[i]; break; }
            continue;
        }
        if (head->chance_den > 1u) {
            if (nt_rng_bounded(rng, head->chance_den) < head->chance_num) {
                chosen_branch = (int16_t)branches[i];
                chosen_weight_count = branch_weights[i];
                break;
            }
            continue;
        }
        chosen_branch = (int16_t)branches[i];
        chosen_weight_count = branch_weights[i];
        break;
    }
    /* Per scripts/scrPopEnemies/scrPopEnemies.gml, if all probabilistic if (random(...) < 1)
       branches miss and the area has no else branch (Palace, Labs, City, Caves, Scrapyards,
       Oasis, Mansion), NO enemy spawns on this tile. */
    if (chosen_branch < 0 || !chosen_weight_count) return false;
    {
        unsigned rep = 1u;
        bool any = false;
        /* Determine repeat count for this branch (e.g. Labs repeat(10), Mansion/Oasis repeat(3)). */
        for (i = 0; i < nt_world_spawn_choice_count; ++i) {
            const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
            if (c->area_id == area_id && c->branch == (uint16_t)chosen_branch) {
                rep = c->calls_per_floor ? c->calls_per_floor : 1u;
                break;
            }
        }
        /* Desert scrPopEnemies.gml:30-35: random(30)<1 spawns 1 Barrel + 3 Bandits together. */
        if (area_id == 1 && chosen_branch == 3) {
            (void)nt_game_spawn_enemy(game, "Barrel", px, py, nt_rng_next(rng));
            for (i = 0; i < 3u; ++i) {
                if (nt_game_spawn_enemy(game, "Bandit",
                    px + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                    py + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                    nt_rng_next(rng))) any = true;
            }
            return any;
        }
        /* Re-roll weight_index on each iteration of repeat(rep) to match GML __spawn(...) inside repeat! */
        while (rep--) {
            const uint32_t pick = nt_rng_bounded(rng, chosen_weight_count);
            const NtWorldSpawnChoice *choice = NULL;
            const char *enemy_name;
            for (i = 0; i < nt_world_spawn_choice_count; ++i) {
                const NtWorldSpawnChoice *c = &nt_world_spawn_choices[i];
                if (c->area_id == area_id && c->branch == (uint16_t)chosen_branch &&
                    c->weight_index == pick) {
                    choice = c;
                    break;
                }
            }
            if (!choice) continue;
            enemy_name = choice->enemy_name;
            if (area_id == 7 && strcmp(enemy_name, "Grunt") == 0) {
                /* Palace scrPopEnemies.gml:120-122 -> IDPDSpawn blue portal! */
                NtGameShell *ip = (NtGameShell *)nt_ring_push(&game->decor_ring);
                memset(ip, 0, sizeof(*ip));
                ip->x = px; ip->y = py;
                ip->life_frames = 52u; /* 40 charge + 12 close (IDPDSpawn/Create+Alarm_0) */
                ip->bullet_hit = 12u;
                any = true;
            } else if (nt_game_spawn_enemy(game, enemy_name,
                px + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                py + (float)((int)nt_rng_bounded(rng, 5u) - 2),
                nt_rng_next(rng))) any = true;
        }
        return any;
    }
}

static uint32_t area_gml_difficulty(int16_t area_id, uint16_t subarea, uint16_t loops)
{
    /* scripts/scrArea/scrArea.gml:170-178: scrAreaGetDifficulty(area, subarea, loops). */
    static const uint8_t max_sub[8] = {0u, 3u, 1u, 3u, 1u, 3u, 1u, 3u};
    uint32_t result = (uint32_t)(subarea ? subarea : 1u) + (uint32_t)loops * 16u;
    int base_area = area_id % 100;
    int n;
    if (base_area < 1) base_area = 1;
    if (base_area > 7) base_area = 7;
    for (n = 1; n < base_area; ++n) result += max_sub[n];
    return result;
}

bool nt_game_spawn_area_population(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t width, int16_t area_id, uint16_t subarea,
    uint16_t max_subarea, uint16_t loops, uint32_t seed)
{
    /* Follows scripts/scrPopulate/scrPopulate.gml:16-24,183-199 + scrAreaGetDifficulty:
       Pass 1: per-floor roll random(10 + hard) < hard at dist > 176 px (32x32 Floor bbox),
               skipping chest tiles (!place_meeting(x, y, __props)).
       Pass 2: enforce minimum enemy cap = 3 + floor(hard / 1.5). */
    const NtEntity *player;
    NtRng rng;
    const uint32_t hard = area_gml_difficulty(area_id, subarea, loops);
    const uint32_t min_cap = 3u + (hard * 2u) / 3u;
    const size_t limit = game && count < (size_t)game->map_width * game->map_height ?
        count : (game ? (size_t)game->map_width * game->map_height : 0u);
    size_t i, guard = 0;
    if (!game || !flags || !width || !limit) return false;
    /* Secret structures belong to one level: clear them before any early return below. */
    game->proto_statue_active = 0u; game->proto_statue_opened = 0u; game->proto_statue_charged = 0u; game->proto_statue_rad = 0u;
    game->proto_statue_hurt = 0u; game->proto_statue_dead = 0u; game->ice_flower_hurt = 0u;
    game->proto_statue_anim = 0.0f; game->proto_statue_canim = 0.0f; game->proto_statue_dead_anim = 0.0f;
    game->pizza_grate_active = 0u; game->pizza_grate_open = 0u;
    game->venus_car_active = 0u; game->venus_car_repaired = 0u; game->venus_car_anim = 0.0f;
    game->ice_flower_active = 0u; game->ice_flower_feed = 0u;
    game->last_ball_active = 0u;
    game->throne2_state = 0u;
    game->camp_dead_mask = 0u;
    if (game->win_state < NT_WIN_CREDITS) game->win_state = NT_WIN_NONE;
    game->vault_pickup_active = 0u;
    game->current_subarea = (uint8_t)subarea;
    game->level_hard = (uint16_t)hard;
    if ((area_id == 7 || area_id == 106) && subarea >= max_subarea) {
        NtEntity *pl_h = nt_entity_get(&game->entities, game->player);
        if (pl_h) { /* floors span origin-4..origin+3, so the hall centre is origin*32 */
            pl_h->x = floorf(pl_h->x / (float)NT_GAME_TILE_SIZE) * (float)NT_GAME_TILE_SIZE;
            game->level_start_x = pl_h->x;
        }
    }
    /* Vault (100), Campfire (0), Crib (107) and Palace 7-3 / HQ final have no normal enemies.
       Spawn Palace 7-3 Throne I and Loop 0-1 Throne II BEFORE returning early! */
    if (area_id == 7 && subarea >= max_subarea) {
        /* FloorMaker/Step_0: NothingInactive 43 tiles up the hall from the start. */
        const NtEntity *pl = nt_game_player(game);
        const float tx = pl ? pl->x : (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        float ty = pl ? pl->y - 1376.0f : 0.0f;
        if (ty < 3.5f * (float)NT_GAME_TILE_SIZE) ty = 3.5f * (float)NT_GAME_TILE_SIZE;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING, tx, ty, (uint32_t)loops);
        return true;
    }
    if (area_id == 0) {
        if (loops > 0u) {
            game->want_boss_loops = (uint32_t)loops;
            throne2_campfire(game, (float)(width / 2u) * (float)NT_GAME_TILE_SIZE,
                (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE);
        }
        return true;
    }
    game->want_boss_loops = (uint32_t)loops; /* level loops, also for waypoints and statues */
    if (area_id == 107) {
        /* Crib (107-1): YungCuz sits on the couch (sprCuzIdle -> sprCuzCry when VenuzTV is destroyed!). */
        const NtEntity *pl_c = nt_game_player(game);
        game->cuz_active = 1u;
        game->cuz_crying = 0u;
        game->cuz_x = pl_c ? pl_c->x : (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        game->cuz_y = (pl_c ? pl_c->y : (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE) - 72.0f;
        game->cuz_anim = 0.0f;
        game->cuz_state = NT_CUZ_IDLE;
        game->cuz_mirrored = 0u;
        return true;
    }
    if (area_id == 100) {
        /* Crown Vault (100): GenCont/Alarm_2.gml:7-10 starts with 0 enemies;
           place CrownPickup at far sanctuary; 1st visit has NO CrownGuardians, 2nd+ awakens 2! */
        game->current_area_id = 100;
        game->vault_pickup_active = 1u;
        game->vault_statues = nt_game_vault_statue_count(game);
        game->vault_pickup_x = (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        game->vault_pickup_y = (float)(game->map_height / 2u) * (float)NT_GAME_TILE_SIZE - 48.0f;
        return true;
    }
    if (area_id == 106 && subarea >= max_subarea) {
        /* IDPD HQ (106-3): Secret boss Last (IDPD Captain, 1100*(1+loops/3) HP)! */
        /* FloorMaker/Create_0.gml:84: LastIntro at (10016, 9740), player at (10016, 10016). */
        const NtEntity *hq_player = nt_game_player(game);
        if (!hq_player) return false;
        game->desk_x = hq_player->x;
        game->desk_y = hq_player->y - 276.0f;
        game->desk_loops = loops;
        game->desk_pending = 1u;
        return true;
    }
    nt_rng_seed(&rng, seed);
    player = nt_game_player(game);
    /* Pizza Sewers (102): scrPopulate.gml:259-269 spawns ONLY 4 Turtles + 1 Rat at furthest floor! */
    if (area_id == 102) {
        size_t best_cell = limit;
        float best_d = -1.0f;
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            float d;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            d = player ? hypotf(px - player->x, py - player->y) : 1.0f;
            if (d > best_d) { best_d = d; best_cell = i; }
        }
        if (best_cell < limit) {
            const float bx = (float)(best_cell % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float by = (float)(best_cell / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t t;
            for (t = 0; t < 4u; ++t)
                (void)nt_game_spawn_enemy(game, "Turtle",
                    bx + (float)((int)nt_rng_bounded(&rng, 5u) - 2),
                    by + (float)((int)nt_rng_bounded(&rng, 5u) - 2), nt_rng_next(&rng));
            (void)nt_game_spawn_enemy(game, "Rat", bx, by, nt_rng_next(&rng));
        }
        return true;
    }
    /* scrPopulate.gml:19: every floor rolls random(10 + hard) < hard, with no cap in the original.
       The ceiling (48, or 64 in loops) keeps the Old 3DS playable and leaves room in the enemy pool. */
    {
        const size_t max_cap = loops ? 64u : 48u; /* 16 or more slots stay free for spawns */
        const uint32_t roll_den = 10u + hard;
        const bool blood = nt_game_has_crown(game, NT_CROWN_BLOOD);
        /* Pass 1 */
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            size_t pi, ei;
            bool blocked = false;
            if (nt_game_logical_enemies(game) >= max_cap) break;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 176.0f) continue; /* scrPopEnemies.gml:8 */
            for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
                if (game->pickup_used[pi] && hypotf(game->pickup_storage[pi].x - px,
                    game->pickup_storage[pi].y - py) < 20.0f) { blocked = true; break; }
            }
            if (blocked) continue; /* scrPopulate.gml:21 !place_meeting(__props) */
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtEntity *ent;
                if (!game->enemy_used[ei] || !game->enemy_storage[ei].active ||
                    game->enemy_storage[ei].dead) continue;
                ent = nt_entity_get_const(&game->entities, game->enemy_storage[ei].entity);
                if (ent && hypotf(ent->x - px, ent->y - py) < 28.0f) { blocked = true; break; }
            }
            if (blocked) continue;
            if (nt_rng_bounded(&rng, roll_den) < hard) {
                (void)spawn_world_branch_at(game, area_id, subarea, max_subarea, loops, px, py,
                    (flags[i] & NT_CANDIDATE_STYLEB) != 0u, &rng);
            }
            /* scrPopulate.gml:193-198: the Crown of Blood rolls every floor once more. */
            if (blood && nt_game_logical_enemies(game) < max_cap &&
                nt_rng_bounded(&rng, 8u + hard) < hard)
                (void)spawn_world_branch_at(game, area_id, subarea, max_subarea, loops, px, py,
                    (flags[i] & NT_CANDIDATE_STYLEB) != 0u, &rng);
        }
    }
    /* Pass 2: scrPopulate.gml:183-191 minimum enemy cap (with >=28px spacing). */
    while (nt_game_logical_enemies(game) < min_cap && guard < 128u) {
        size_t valid = 0, pick, chosen = limit, ei;
        bool too_close = false;
        ++guard;
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            ++valid;
        }
        if (!valid) break;
        pick = nt_rng_bounded(&rng, (uint32_t)valid);
        for (i = 0; i < limit; ++i) {
            const float px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
            if (player && hypotf(px - player->x, py - player->y) <= 160.0f) continue;
            if (!pick--) { chosen = i; break; }
        }
        if (chosen == limit) break;
        {
            const float cx = (float)(chosen % width) * NT_GAME_TILE_SIZE + 16.0f;
            const float cy = (float)(chosen / width) * NT_GAME_TILE_SIZE + 16.0f;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtEntity *ent;
                if (!game->enemy_used[ei] || !game->enemy_storage[ei].active ||
                    game->enemy_storage[ei].dead) continue;
                ent = nt_entity_get_const(&game->entities, game->enemy_storage[ei].entity);
                if (ent && hypotf(ent->x - cx, ent->y - cy) < 28.0f) { too_close = true; break; }
            }
            if (too_close) continue;
            (void)spawn_world_branch_at(game, area_id, subarea, max_subarea, loops, cx, cy,
                (flags[chosen] & NT_CANDIDATE_STYLEB) != 0u, &rng);
        }
    }
    /* Pass 3 (Loop only): scrPopulate.gml:288-305 enemy clusters (random(60) < loops -> repeat(3+loops)). */
    if (loops > 0u && area_id != 102) {
        size_t ei, snap_count = 0;
        const char *snap_names[NT_GAME_ENEMY_CAPACITY];
        float snap_x[NT_GAME_ENEMY_CAPACITY];
        float snap_y[NT_GAME_ENEMY_CAPACITY];
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *e = &game->enemy_storage[ei];
            const NtEntity *ent;
            const char *en;
            if (!game->enemy_used[ei] || !e->active || e->dead || e->is_prop || !e->source) continue;
            en = e->source->name;
            if (is_mimic_name(en) || strcmp(en, "MaggotSpawn") == 0 ||
                (strcmp(en, "Turret") == 0 && e->rage == 2u)) continue;
            ent = nt_entity_get_const(&game->entities, e->entity);
            if (!ent) continue;
            if (strcmp(en, "GoldScorpion") == 0) en = "Scorpion";
            else if (strcmp(en, "GoldSnowTank") == 0) en = "SnowTank";
            else if (strcmp(en, "LightningCrystal") == 0) en = "LaserCrystal";
            else if (strcmp(en, "BuffGator") == 0) en = "Gator";
            snap_names[snap_count] = en;
            snap_x[snap_count] = ent->x;
            snap_y[snap_count] = ent->y;
            ++snap_count;
        }
        for (ei = 0; ei < snap_count; ++ei) {
            unsigned c;
            if (nt_rng_bounded(&rng, 60u) >= (uint32_t)loops) continue;
            for (c = 0; c < 3u + (unsigned)loops; ++c) {
                (void)nt_game_spawn_enemy(game, snap_names[ei],
                    snap_x[ei] + (float)((int)nt_rng_bounded(&rng, 9u) - 4),
                    snap_y[ei] + (float)((int)nt_rng_bounded(&rng, 9u) - 4),
                    nt_rng_next(&rng));
            }
        }
    }
    /* ToxicBarrel (sewers), SnowMan (city) and WaterMine (oasis) are placed by
       nt_world_props_populate with the scrPopProps.gml odds, as in the original. */
    /* Bandits camping near chests (scrPopulate.gml:226-237): every chestprop except the
       WeaponChest subclasses, plus RadChest except the maggot one. Not in City+, Mansion, HQ. */
    if ((area_id < 5 || area_id > 100) && area_id != 103 && area_id != 106) {
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
            const NtGamePickup *chest = &game->pickup_storage[i];
            if (!game->pickup_used[i] || !chest->active) continue;
            if (chest->type != NT_PICKUP_WEAPON_CHEST && chest->type != NT_PICKUP_AMMO_CHEST &&
                chest->type != NT_PICKUP_AMMO_CHEST_MYSTERY && chest->type != NT_PICKUP_HEALTH_CHEST &&
                chest->type != NT_PICKUP_ROGUE_CHEST && chest->type != NT_PICKUP_GOLD_CHEST) continue;
            /* 3DS adaptation: keep the start safe zone when a chest lands near spawn. */
            if (player && hypotf(chest->x - player->x, chest->y - player->y) <= 120.0f) continue;
            (void)nt_game_spawn_enemy(game, "Bandit", chest->x, chest->y, nt_rng_next(&rng));
        }
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *e = &game->enemy_storage[i];
            const NtEntity *ent;
            if (!game->enemy_used[i] || !e->active || e->dead || !e->source ||
                (strcmp(e->source->name, "RadChest") != 0 &&
                 strcmp(e->source->name, "RadChestBig") != 0)) continue;
            ent = nt_entity_get_const(&game->entities, e->entity);
            if (ent && (!player || hypotf(ent->x - player->x, ent->y - player->y) > 120.0f))
                (void)nt_game_spawn_enemy(game, "Bandit", ent->x, ent->y, nt_rng_next(&rng));
        }
    }
    /* Secret-route 1:1 structures (GenCont/Alarm_2.gml:11-25, scrPopulate.gml:215,245, GenCont/Destroy_0.gml:115):
       - ProtoStatue: X-2 ONLY (in L0 ONLY 3-2 & 5-2; in L1+ 1-2, 3-2, 5-2, 7-2; max crown_visits < 3).
       - PizzaEntrance: 2-1 (1 instance).
       - CarVenus: 3-1 (1 instance).
       - IceFlower: 5-1 when player has Last Wish. */
    {
        float sf_x = player ? player->x : 160.0f, sf_y = player ? player->y : 160.0f;
        float best_d = -1.0f;
        for (i = 0u; i < limit; ++i) {
            float px, py, d;
            if (game->tiles[i] != NT_TILE_FLOOR) continue;
            px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
            py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
            d = hypotf(px - game->level_start_x, py - game->level_start_y);
            /* 130 keeps the ProtoStatue guards (6 px off centre) outside the 115 px start zone. */
            if (d >= 130.0f && d > best_d && !chest_near(game, px, py, 56.0f)) { best_d = d; sf_x = px; sf_y = py; }
        }
        /* GenCont/Alarm_2.gml:11-25: ProtoStatue in X-2 (L0: ONLY 3-2 & 5-2; L1+: 1-2, 3-2, 5-2, 7-2) */
        if (best_d >= 0.0f && /* never on top of the player */
            game->crown_visits < 3u && max_subarea >= 3u && subarea == 2u &&
            ((loops > 0u && (area_id == 1 || area_id == 7)) || area_id == 3 || area_id == 5)) {
            /* GenCont/Alarm_2.gml:18-25: about two thirds of the way to the furthest floor, not on it.
               The 0.33 is applied to room coordinates (spawn at 10016), which also pulls the point ~100 px up-left. */
            const float ox = game->level_start_x - 16.0f, oy = game->level_start_y - 16.0f;
            float fx = ox, fy = oy, far_d = -1.0f, near_d = -1.0f, tx, ty;
            for (i = 0u; i < limit; ++i) if (game->tiles[i] == NT_TILE_FLOOR) {
                const float cx = (float)(i % width) * NT_GAME_TILE_SIZE, cy = (float)(i / width) * NT_GAME_TILE_SIZE;
                const float d = hypotf(cx - ox, cy - oy);
                if (d > far_d) { far_d = d; fx = cx; fy = cy; }
            }
            tx = ((10016.0f + fx - ox) * 2.0f + 10016.0f) * 0.33f - 10016.0f + ox + (float)nt_rng_bounded(&rng, 129u) - 64.0f;
            ty = ((10016.0f + fy - oy) * 2.0f + 10016.0f) * 0.33f - 10016.0f + oy + (float)nt_rng_bounded(&rng, 129u) - 64.0f;
            for (i = 0u; i < limit; ++i) if (game->tiles[i] == NT_TILE_FLOOR) {
                const float cx = (float)(i % width) * NT_GAME_TILE_SIZE, cy = (float)(i / width) * NT_GAME_TILE_SIZE;
                const float d = hypotf(cx - tx, cy - ty);
                if (hypotf(cx + 16.0f - game->level_start_x, cy + 16.0f - game->level_start_y) < 130.0f ||
                    chest_near(game, cx + 16.0f, cy + 16.0f, 56.0f)) continue;
                if (near_d < 0.0f || d < near_d) { near_d = d; sf_x = cx + 16.0f; sf_y = cy + 16.0f; }
            }
            game->proto_statue_active = 1u;
            game->proto_statue_x = sf_x;
            game->proto_statue_y = sf_y;
            game->proto_statue_max_hp = (int16_t)ceilf(120.0f * (1.0f + (float)loops / 10.0f));
            game->proto_statue_hp = game->proto_statue_max_hp;
            clear_walls_box(game, sf_x, sf_y, 32.0f);
            /* ProtoStatue/Create_0.gml: four Bandits guard it. */
            for (i = 0u; i < 4u; ++i)
                (void)nt_game_spawn_enemy(game, "Bandit", sf_x + ((i & 1u) ? 6.0f : -6.0f),
                    sf_y + ((i & 2u) ? 6.0f : -6.0f), seed ^ (0x57A7u + (uint32_t)i));
        }
        if (area_id == 2 && subarea == 1u) {
            game->pizza_grate_active = 1u;
            game->pizza_grate_x = sf_x;
            game->pizza_grate_y = sf_y;
        }
        if (area_id == 3 && subarea == 1u) {
            game->venus_car_active = 1u;
            game->venus_car_x = sf_x;
            game->venus_car_y = sf_y;
        }
        if (area_id == 5 && subarea == 1u && nt_game_has_mutation(game, NT_MUT_LAST_WISH)) {
            game->ice_flower_active = 1u;
            game->ice_flower_x = sf_x;
            game->ice_flower_y = sf_y;
        }
    }
    /* Hito 10 Etapa D+E+F: Natural boss spawns:
       1-3 WantBoss (Big Bandit), 3-3 BecomeScrapBoss (Big Dog), 5-3 LilHunter,
       L1+ 2-1 FrogQueen (Mom), 4-1 HyperCrystal, 6-1 TechnoMancer (3 consoles),
       7-3 Nothing (Throne I), 0-1 L1+ Nothing2 (Throne II). */
    if (area_id == 1) {
        /* scrPopulate.gml: every desert level has a WantBoss (CanOasis; 1-3 also Big Bandit, >=10% killed). */
        game->want_boss_active = 1u;
        game->want_boss_initial_enemies = (uint16_t)nt_game_live_enemies(game);
        game->want_boss_count = loops > 0u ? (uint8_t)(loops * 2u > 3u ? 3u : loops * 2u) : 1u;
        game->want_boss_timer = 120u;
        game->want_boss_loops = (uint32_t)loops;
    } else if (area_id == 7 && subarea == 3u) {
        /* Palace 7-3: Nuclear Throne I at top center of the red carpet! */
        /* FloorMaker/Step_0: NothingInactive 43 tiles up the hall from the start. */
        const NtEntity *pl = nt_game_player(game);
        const float tx = pl ? pl->x : (float)(width / 2u) * (float)NT_GAME_TILE_SIZE;
        float ty = pl ? pl->y - 1376.0f : 0.0f;
        if (ty < 3.5f * (float)NT_GAME_TILE_SIZE) ty = 3.5f * (float)NT_GAME_TILE_SIZE;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING, tx, ty, (uint32_t)loops);
    } else if ((area_id == 3 && subarea == 3u) || (area_id == 5 && subarea == 3u) ||
        (loops > 0u && subarea == 1u && (area_id == 2 || area_id == 4 || area_id == 6 || area_id == 104))) {
        const uint8_t bid = (area_id == 3) ? (uint8_t)NT_BOSS_SCRAP :
            ((area_id == 5) ? (uint8_t)NT_BOSS_LIL_HUNTER :
            ((area_id == 2) ? (uint8_t)NT_BOSS_FROG_QUEEN :
            ((area_id == 4 || area_id == 104) ? (uint8_t)NT_BOSS_HYPER_CRYSTAL : (uint8_t)NT_BOSS_TECHNOMANCER)));
        const unsigned spawn_n = bid == NT_BOSS_LIL_HUNTER ? 0u :
            ((bid == NT_BOSS_TECHNOMANCER) ? (2u + (unsigned)loops) : 1u);
        unsigned sn;
        if (bid == NT_BOSS_LIL_HUNTER) /* WantLH/Create_0 */
            game->lil_hunter_wait = (uint16_t)(210.0f / (1.0f + (float)loops * 0.5f));
        if (bid == NT_BOSS_TECHNOMANCER) {
            /* scrPopulate.gml: place them more than 120 px apart and 160 from the start, then drop
               the nearest to the start until 2 + loops remain. */
            float tx[64], ty[64], td[64];
            unsigned n = 0u, k, keep;
            const float sx = player ? player->x : (float)width * NT_GAME_TILE_SIZE * 0.5f;
            const float sy = player ? player->y : (float)game->map_height * NT_GAME_TILE_SIZE * 0.5f;
            for (i = 0u; i < limit && n < 64u; ++i) {
                float px, py, d;
                if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
                px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
                py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
                d = hypotf(px - sx, py - sy);
                if (d <= 160.0f) continue;
                for (k = 0u; k < n; ++k)
                    if (hypotf(px - tx[k], py - ty[k]) <= 120.0f) break;
                if (k < n) continue;
                tx[n] = px; ty[n] = py; td[n] = d; ++n;
            }
            for (keep = spawn_n; keep > 0u && n > 0u; --keep) {
                unsigned far = 0u;
                for (k = 1u; k < n; ++k)
                    if (td[k] > td[far]) far = k;
                (void)nt_game_spawn_boss(game, bid, tx[far], ty[far], (uint32_t)loops);
                --n;
                tx[far] = tx[n]; ty[far] = ty[n]; td[far] = td[n];
            }
        } else
        for (sn = 0u; sn < spawn_n; ++sn) {
            float best_d = -1.0f, bx = 0.0f, by = 0.0f;
            for (i = 0u; i < limit; ++i) {
                float px, py, d;
                if (!(flags[i] & NT_CANDIDATE_ENEMY) || game->tiles[i] != NT_TILE_FLOOR) continue;
                px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
                py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
                d = player ? hypotf(px - player->x, py - player->y) : 200.0f;
                if (sn > 0u) d -= (float)sn * 40.0f;
                if (d > best_d) { best_d = d; bx = px; by = py; }
            }
            if (bid == NT_BOSS_SCRAP && player) {
                /* scrPopulate.gml: the furthest Floor from the start, then the Floor nearest to
                   75% of that distance along the same direction (not the far corner). */
                float fx = player->x, fy = player->y, fd = -1.0f, nd = -1.0f, nx = bx, ny = by, wx, wy;
                for (i = 0u; i < limit; ++i) {
                    float px, py, d;
                    if (game->tiles[i] != NT_TILE_FLOOR) continue;
                    px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
                    py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
                    d = hypotf(px - player->x, py - player->y);
                    if (d > fd) { fd = d; fx = px; fy = py; }
                }
                wx = player->x + (fx - player->x) * 0.75f;
                wy = player->y + (fy - player->y) * 0.75f;
                for (i = 0u; i < limit; ++i) {
                    float px, py, d;
                    if (game->tiles[i] != NT_TILE_FLOOR) continue;
                    px = (float)(i % width) * NT_GAME_TILE_SIZE + 16.0f;
                    py = (float)(i / width) * NT_GAME_TILE_SIZE + 16.0f;
                    d = hypotf(px - wx, py - wy);
                    if (nd < 0.0f || d < nd) { nd = d; nx = px; ny = py; }
                }
                if (nd >= 0.0f) { bx = nx; by = ny; best_d = 1.0f; }
            }
            if (best_d > 0.0f) {
                NtHandle bh = nt_game_spawn_boss(game, bid,
                    bx + (float)sn * 64.0f, by, (uint32_t)loops);
                if (bh.index != UINT16_MAX) {

                }
            }
        }
    }
    /* scrPopulate.gml:273-281: one WantPopo for Rogue plus one per loop. */
    if (area_id != 0 && area_id != 100 && area_id != 107 &&
        !((area_id == 7 || area_id == 106) && subarea >= 3)) {
        unsigned n = (team_race(game, NT_RACE_ROGUE) ? 1u : 0u) + (loops > 4u ? 4u : loops);
        game->popo_waiting = (uint8_t)n;
        game->popo_base = 0u;
        game->popo_level -= 0.5f * (float)n;
        while (n--) game->popo_moment[n] = 0.2f + (float)nt_rng_bounded(&rng, 601u) / 1000.0f;
    }
    /* WantVan (L1+): scrPopulate.gml:284 repeat(_actual_loops) where _actual_loops = loops - hardmode! */
    game->want_van_canspawn = 0u;
    memset(game->popo_revive, 0, sizeof(game->popo_revive));
    memset(game->revive_area, 0, sizeof(game->revive_area));
    if (loops > (uint16_t)game->hardmode && area_id != 101 && area_id != 0 && area_id != 100 &&
        area_id != 107 && !((area_id == 7 || area_id == 106) && subarea >= 3)) {
        const uint16_t actual_loops = (uint16_t)(loops - (uint16_t)game->hardmode);
        game->want_van_active = 1u;
        game->want_van_remaining = (uint8_t)(actual_loops > 4u ? 4u : actual_loops);
        game->want_van_enemies = (uint16_t)nt_game_live_enemies(game);
        game->want_van_pct = (uint8_t)(20u + nt_rng_bounded(&rng, 41u)); /* 0.2 + random(0.4) */
        game->want_boss_loops = (uint32_t)loops;
    }
    return true;
}
