/* Co-op resync (INC-129). After a desync both consoles throw their run away and rebuild it from the same
   snapshot of the host: a fresh game from one seed plus what a player keeps between levels. Whatever the
   snapshot does not carry starts fresh on both, so it may be lost but it cannot differ. */

static void sync_u8(uint8_t **p, uint32_t v) { *(*p)++ = (uint8_t)v; }
static void sync_u16(uint8_t **p, uint32_t v) { sync_u8(p, v); sync_u8(p, v >> 8); }
static void sync_u32(uint8_t **p, uint32_t v) { sync_u16(p, v); sync_u16(p, v >> 16); }
static void sync_f32(uint8_t **p, float v) { uint32_t bits; memcpy(&bits, &v, 4u); sync_u32(p, bits); }
static uint32_t take_u8(const uint8_t **p) { return *(*p)++; }
static uint32_t take_u16(const uint8_t **p) { const uint32_t lo = take_u8(p); return lo | (take_u8(p) << 8); }
static uint32_t take_u32(const uint8_t **p) { const uint32_t lo = take_u16(p); return lo | (take_u16(p) << 16); }
static float take_f32(const uint8_t **p)
{
    const uint32_t bits = take_u32(p);
    float v;
    memcpy(&v, &bits, 4u);
    return (v >= -1000.0f && v <= 1000.0f) ? v : 1.0f; /* also rejects NaN */
}

/* The player in the fields (the host, or the partner while swapped in). */
static void sync_write_seat(const NtGame *game, uint8_t **p)
{
    const NtPlayerState *ps = &game->players[0];
    const NtEntity *e = nt_entity_get((NtEntityWorld *)&game->entities, game->player);
    unsigned i;
    sync_u8(p, game->player_race_id);
    sync_u16(p, e && e->hp > 0 ? (uint32_t)e->hp : 1u); /* a fallen player comes back with 1 */
    sync_u16(p, (uint32_t)game->player_max_hp);
    sync_u8(p, ps->max_hp);
    sync_f32(p, ps->max_speed);
    sync_f32(p, ps->accuracy);
    sync_f32(p, ps->reload_scale);
    sync_u8(p, ps->crown_id);
    sync_u8(p, ps->ultra_id_hook);
    sync_u8(p, ps->throne_butt_hook);
    sync_u8(p, ps->destiny_used);
    sync_u8(p, ps->rogue_ammo);
    sync_u8(p, ps->rogue_ammo_max);
    sync_u8(p, (ps->unarmed ? 1u : 0u) | (ps->headless ? 2u : 0u));
    sync_u8(p, ps->headloses);
    sync_u16(p, nt_arsenal_weapons[game->weapon_index].id);
    sync_u16(p, game->secondary_weapon_id);
    sync_u8(p, (game->primary_cursed ? 1u : 0u) | (game->secondary_cursed ? 2u : 0u));
    for (i = 0u; i < 6u; ++i) sync_u16(p, game->ammo[i]);
}

static void sync_read_seat(NtGame *game, const uint8_t **p)
{
    NtPlayerState *ps = &game->players[0];
    NtEntity *e = nt_entity_get(&game->entities, game->player);
    uint32_t race, hp, max_hp, v, weapon;
    unsigned i;
    race = take_u8(p);
    if (nt_playable_character_by_id((uint8_t)race)->race_id != race) race = 1u;
    game->player_race_id = ps->race_id = (uint8_t)race;
    ps->ability_is_hold = nt_playable_character_by_id((uint8_t)race)->ability_is_hold;
    hp = take_u16(p);
    max_hp = take_u16(p);
    if (max_hp < 1u || max_hp > 999u) max_hp = 8u;
    if (hp < 1u || hp > max_hp) hp = max_hp;
    game->player_max_hp = (float)max_hp;
    game->player_last_hp = (float)hp;
    if (e) e->hp = (int16_t)hp;
    ps->max_hp = (uint8_t)take_u8(p);
    ps->max_speed = take_f32(p);
    ps->accuracy = take_f32(p);
    ps->reload_scale = take_f32(p);
    v = take_u8(p);
    ps->crown_id = v < (uint32_t)NT_CROWN_COUNT ? (uint8_t)v : 0u;
    v = take_u8(p);
    ps->ultra_id_hook = v <= 3u ? (uint8_t)v : 0u;
    ps->throne_butt_hook = take_u8(p) ? 1u : 0u;
    ps->destiny_used = take_u8(p) ? 1u : 0u;
    ps->rogue_ammo = (uint8_t)take_u8(p);
    ps->rogue_ammo_max = (uint8_t)take_u8(p);
    v = take_u8(p);
    ps->unarmed = (v & 1u) ? 1u : 0u;
    ps->headless = (v & 2u) ? 1u : 0u;
    ps->headloses = (uint8_t)take_u8(p);
    weapon = take_u16(p);
    if (nt_arsenal_weapons[find_weapon_index_by_id((uint16_t)weapon)].id == weapon)
        game->weapon_index = find_weapon_index_by_id((uint16_t)weapon);
    weapon = take_u16(p);
    game->secondary_weapon_id = weapon && nt_arsenal_weapons[find_weapon_index_by_id((uint16_t)weapon)].id == weapon ?
        (uint16_t)weapon : 0u;
    v = take_u8(p);
    game->primary_cursed = (v & 1u) ? 1u : 0u;
    game->secondary_cursed = (v & 2u) ? 1u : 0u;
    for (i = 0u; i < 6u; ++i) {
        v = take_u16(p);
        game->ammo[i] = (uint16_t)(v <= 999u ? v : 999u);
    }
}

size_t nt_game_sync_capture(NtGame *game, const NtSyncPlace *place, uint8_t out[NT_GAME_SYNC_BYTES])
{
    uint8_t *p = out;
    uint32_t owned = 0u;
    unsigned i;
    if (!game || !place || !out || game->active_player_count < 2u || game->partner_in_turn) return 0u;
    memset(out, 0, NT_GAME_SYNC_BYTES);
    sync_u32(&p, place->seed);
    sync_u16(&p, place->area);
    sync_u8(&p, place->subarea);
    sync_u16(&p, place->loops);
    sync_u8(&p, game->hardmode);
    sync_u8(&p, game->coop_ultra_mode);
    sync_u8(&p, game->coop_ultra);
    sync_u32(&p, game->rad);
    sync_u32(&p, game->max_rad);
    sync_u8(&p, game->level);
    sync_u8(&p, game->skillpoints);
    sync_u8(&p, game->ultrapoints);
    sync_u8(&p, game->crown_points);
    sync_u32(&p, game->enemies_killed);
    sync_u32(&p, game->play_ticks);
    sync_u32(&p, game->run_ticks);
    sync_u16(&p, game->level_hard);
    for (i = 1u; i <= NT_MUTATION_COUNT; ++i)
        if (game->mutations[i]) owned |= 1u << (i - 1u);
    sync_u32(&p, owned);
    sync_u8(&p, game->mutation_order_count);
    for (i = 0u; i < NT_MUTATION_COUNT; ++i) sync_u8(&p, game->mutation_order[i]);
    sync_write_seat(game, &p);
    nt_game_partner_enter(game);
    sync_write_seat(game, &p);
    nt_game_partner_leave(game);
    return (size_t)(p - out);
}

bool nt_game_sync_apply(NtGame *game, const uint8_t *data, size_t size, NtSyncPlace *place)
{
    const uint8_t *p = data, *seats;
    uint32_t owned, v, seed;
    uint8_t race[2];
    unsigned i;
    if (!game || !data || !place || size != NT_GAME_SYNC_USED) return false;
    seed = take_u32(&p);
    place->seed = seed;
    place->area = (uint16_t)take_u16(&p);
    place->subarea = (uint8_t)take_u8(&p);
    place->loops = (uint16_t)take_u16(&p);
    if (place->area > 120u || !place->subarea || place->subarea > 8u) return false;
    seats = data + NT_GAME_SYNC_SHARED;
    race[0] = seats[0];
    race[1] = seats[NT_GAME_SYNC_SEAT];
    for (i = 0u; i < 2u; ++i) /* an unknown id answers with Fish */
        if (nt_playable_character_by_id(race[i])->race_id != race[i]) return false;
    if (race[1] == race[0]) race[1] = (uint8_t)(race[0] % 12u + 1u); /* the seat reader restores the real one */
    nt_game_init(game, seed);
    nt_game_set_character(game, race[0]);
    if (!nt_game_enable_second_player(game, race[1])) return false;
    if (take_u8(&p)) nt_game_set_hardmode(game, true);
    nt_game_set_coop_ultra_mode(game, (uint8_t)take_u8(&p));
    v = take_u8(&p);
    game->coop_ultra = v <= 2u ? (uint8_t)v : 0u;
    game->rad = take_u32(&p);
    game->max_rad = take_u32(&p);
    game->level = (uint8_t)take_u8(&p);
    game->skillpoints = (uint8_t)take_u8(&p);
    game->ultrapoints = (uint8_t)take_u8(&p);
    game->crown_points = (uint8_t)take_u8(&p);
    game->enemies_killed = take_u32(&p);
    game->play_ticks = take_u32(&p);
    game->run_ticks = take_u32(&p);
    game->level_hard = (uint16_t)take_u16(&p);
    owned = take_u32(&p);
    for (i = 1u; i <= NT_MUTATION_COUNT; ++i) game->mutations[i] = (owned >> (i - 1u)) & 1u;
    v = take_u8(&p);
    game->mutation_order_count = (uint8_t)(v <= NT_MUTATION_COUNT ? v : 0u);
    for (i = 0u; i < NT_MUTATION_COUNT; ++i) {
        v = take_u8(&p);
        game->mutation_order[i] = (uint8_t)(v <= NT_MUTATION_COUNT ? v : 0u);
    }
    sync_read_seat(game, &p);
    nt_game_partner_enter(game);
    sync_read_seat(game, &p);
    nt_game_partner_leave(game);
    return true;
}
