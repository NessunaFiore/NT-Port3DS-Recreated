/* Run and level setup, debug rooms.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

void nt_game_set_level(NtGame *game, const uint8_t *tiles,
    uint16_t width, uint16_t height, uint16_t start_x, uint16_t start_y)
{
    NtEntity *player;
    if (!game || !tiles || !width || !height ||
        (size_t)width * height > NT_GAME_GRID_MAX_CELLS) return;
    game->initial_enemy_spawn_count = 0;
    clear_level_transients(game);
    memmove(game->terrain_storage, tiles, (size_t)width * height);
    game->tiles = game->terrain_storage;
    game->map_width = width; game->map_height = height;
    game->player_invulnerability_ticks = 0;
    game->level_start_x = (float)start_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    game->level_start_y = (float)start_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    player = nt_entity_get(&game->entities, game->player);
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->player_image_index = 0.0f;
    if (player) {
        player->x = (float)start_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        player->y = (float)start_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        player->vx = player->vy = 0.0f;
        if (game->active_player_count > 1u) { /* co-op: the partner arrives beside player 0 */
            NtEntity *b = nt_entity_get(&game->entities, game->partner.player);
            if (b) {
                b->x = player->x + 16.0f; b->y = player->y;
                b->vx = b->vy = 0.0f;
                /* Revive/Other_4.gml: the ghost's clock restarts on every new room (the GML parks it at 10016,10016;
                   here it waits next to player 0 so it can be revived). */
                if (b->hp <= 0 && game->ghost[1].active) { game->ghost[1].start = game->run_ticks + 30u; game->ghost[1].timer = 300u; }
                if (player->hp <= 0 && game->ghost[0].active) { game->ghost[0].start = game->run_ticks + 30u; game->ghost[0].timer = 300u; }
            }
        }
        /* GenCont/Create_0.gml:54-63 + Alarm_1.gml:59-68: spawn weapons carried through Portal! */
        if (!game->debug_map_active && !game->restarting_level && game->persistent_wep_count > 0u) {
            uint8_t k;
            for (k = 0; k < game->persistent_wep_count; ++k) {
                const NtPersistentWep pw = game->persistent_weps[k];
                (void)spawn_weapon_pickup(game, player->x, player->y, pw.weapon_id,
                    pw.has_ammo != 0u, pw.cursed != 0u, true);
            }
            game->persistent_wep_count = 0u;
        }
    }
}

bool nt_game_debug_props_room_start(NtGame *game, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    if (!game) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 2u, 2u);
    game->debug_map_active = 1u;
    game->debug_enemy_name = NULL;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    return true;
}

bool nt_game_debug_weapon_room_start(NtGame *game, uint8_t room_index, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    size_t count, idx;
    if (!game) return false;
    room_index = (uint8_t)(room_index % NT_WEAPON_ROOM_COUNT); /* 5 Desert rooms: Bullets, Shells+Bolts, Explosives, Energy+Melee, Golden */
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    /* Solid interior test walls for bounce/stick/destruction testing (keeping firing lane at y=6 clear). */
    game->debug_tiles[2u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[3u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[4u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[7u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[8u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[9u * width + 12u] = NT_TILE_WALL;
    game->debug_tiles[5u * width + 10u] = NT_TILE_WALL;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 1u, 6u);
    game->debug_map_active = 2u; /* Weapon Room isolated mode: infinite ammo, zero damage, pickup enabled */
    game->debug_weapon_class = room_index;
    game->debug_enemy_name = NULL;
    game->debug_dummy_x = 13.8f * (float)NT_GAME_TILE_SIZE;
    game->debug_dummy_y = 6.0f * (float)NT_GAME_TILE_SIZE;
    nt_game_reseed(game, seed);
    /* Place every weapon of this room in a clean 6x6 grid (x=2.6..8.9, clear of test walls at x>=10). */
    count = nt_arsenal_count_by_room(room_index);
    for (idx = 0; idx < count && idx < NT_GAME_PICKUP_CAPACITY; ++idx) {
        const NtWeaponData *w = nt_arsenal_get_by_room(room_index, idx);
        const unsigned col = (unsigned)(idx % 6u);
        const unsigned row = (unsigned)(idx / 6u);
        const float wx = (2.6f + (float)col * 1.25f) * (float)NT_GAME_TILE_SIZE;
        const float wy = (1.8f + (float)row * 1.55f) * (float)NT_GAME_TILE_SIZE;
        if (!w) continue;
        (void)spawn_weapon_pickup(game, wx, wy, w->id, true, false, false);
    }
    if (room_index == 4u) {
        /* Place the small Golden Chest right in Room 5/5 (Golden Weapons) for immediate testing! */
        (void)add_pickup_typed(game, NT_PICKUP_GOLD_CHEST,
            10.5f * (float)NT_GAME_TILE_SIZE, 8.5f * (float)NT_GAME_TILE_SIZE, 18.0f, 0u, 0, 0u);
    }
    return true;
}
