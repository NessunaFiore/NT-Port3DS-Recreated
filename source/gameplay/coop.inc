/* Second player: joining and queries.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

bool nt_game_enable_second_player(NtGame *game, uint8_t race_id)
{
    if (game && race_id == game->player_race_id) return false; /* co-op: two players never share a mutant */
    static NtPlayerSlot first;
    NtEntityHandle handle;
    NtEntity *p0, *p1;
    if (!game || game->active_player_count != 1u) return false;
    p0 = nt_entity_get(&game->entities, game->player);
    if (!p0) return false;
    handle = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER);
    if (handle.index == UINT16_MAX) return false;
    nt_player_slot_save(game, &first);
    game->player = handle;
    p1 = nt_entity_get(&game->entities, handle);
    p1->x = p0->x + 16.0f;
    p1->y = p0->y;
    p1->vx = p1->vy = 0.0f;
    game->player_melee_flip = 1;
    game->player_invulnerability_ticks = 0u;
    game->player_death_animation_ticks = 0u;
    game->player_image_index = 0.0f;
    game->player_animation_state = NT_GAME_STATE_IDLE;
    game->weapon_recoil = game->secondary_recoil = 0.0f;
    memset(game->ammo, 0, sizeof(game->ammo));
    memset(game->player_fx, 0, sizeof(game->player_fx));
    memset(game->weapon_bursts, 0, sizeof(game->weapon_bursts));
    memset(&game->input, 0, sizeof(game->input));
    game->hammerhead_charges = game->strong_spirit_ready = game->strong_spirit_can_refill = game->bloodlust_kills = 0u;
    game->strong_spirit_anim = game->strong_spirit_index = game->hammerhead_hold = 0.0f;
    game->skeleton_streak = 0u;
    nt_game_set_character(game, race_id ? race_id : 1u); /* weapons, hp and ammo of this mutant */
    nt_player_slot_save(game, &game->partner);
    nt_player_slot_load(game, &first);
    game->active_player_count = 2u;
    return true;
}

const NtWeaponData *nt_game_current_weapon(const NtGame *game)
{
    return current_weapon(game);
}

const NtWeaponData *nt_game_secondary_weapon(const NtGame *game)
{
    return (game && game->secondary_weapon_id) ?
        nt_weapon_by_id(game->secondary_weapon_id) : NULL;
}

size_t nt_game_live_projectiles(const NtGame *game)
{
    return game ? game->projectile_pool.live : 0u;
}

size_t nt_game_live_projectiles_outside_level(const NtGame *game)
{
    size_t i, count = 0;
    if (!game || !game->map_width || !game->map_height) return 0;
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p;
        NtHandle h;
        if (!game->projectile_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->projectile_generations[i];
        p = (const NtGameProjectile *)nt_pool_get(&game->projectile_pool, h);
        if (p && (p->x < 0.0f || p->y < 0.0f ||
            p->x >= game->map_width * NT_GAME_TILE_SIZE ||
            p->y >= game->map_height * NT_GAME_TILE_SIZE)) ++count;
    }
    return count;
}

static void game_draw_emit(const NtGame *game, NtGameDrawFn draw, void *user);

/* GML object depths (__global_object_depths.gml): the higher the depth, the earlier it draws. */
enum { LAYER_PLANT, LAYER_DEBRIS, LAYER_GROUND, LAYER_FX, LAYER_ACTORS, LAYER_PORTAL,
    LAYER_OVER, LAYER_BLAST, LAYER_STRIKE,
    LAYER_TOP, /* above the wall tops: big bosses (Hyper Crystal, Throne II) and a flying Lil Hunter */
    LAYER_COUNT };
static uint8_t g_draw_layer_force; /* LAYER_x + 1 while emitting an entity that must go to that layer */

#define DRAW_QUEUE_CAPACITY 1536u
typedef struct DrawCmd {
    const char *name;
    float x, y, angle, image_index;
    uint16_t kind;
    int16_t state;
    uint8_t layer;
} DrawCmd;
static DrawCmd draw_queue[DRAW_QUEUE_CAPACITY];
typedef struct DrawQueue {
    const NtGame *game;
    NtGameDrawFn draw;
    void *user;
    size_t count;
} DrawQueue;
