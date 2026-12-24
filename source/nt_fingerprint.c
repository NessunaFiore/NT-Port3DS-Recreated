#include "nt_fingerprint.h"

#include <string.h>

/* FNV-1a over fixed-width values: independent of the compiler's struct layout and of byte order. */
typedef struct { uint32_t h; } Hash;

static void put_u32(Hash *hash, uint32_t value)
{
    unsigned i;
    for (i = 0u; i < 4u; ++i) {
        hash->h ^= (value >> (8u * i)) & 0xFFu;
        hash->h *= 16777619u;
    }
}

static void put_f32(Hash *hash, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    put_u32(hash, bits);
}

uint32_t nt_game_fingerprint(const NtGame *game)
{
    Hash hash = {2166136261u};
    unsigned i;
    put_u32(&hash, game->play_ticks);
    put_u32(&hash, game->rng.state);
    put_u32(&hash, game->mutation_rng.state);
    put_u32(&hash, (uint32_t)game->current_area_id);
    put_u32(&hash, game->rad);
    put_u32(&hash, game->level);
    put_u32(&hash, game->rads_collected_total);
    if (game->active_player_count > 1u) { /* the second player's own state (single player hashes the same as before) */
        const NtPlayerSlot *s = &game->partner;
        put_u32(&hash, s->player_race_id);
        put_u32(&hash, (uint32_t)s->weapon_index);
        put_u32(&hash, s->secondary_weapon_id);
        put_u32(&hash, s->reload_frames);
        put_u32(&hash, s->player_invulnerability_ticks);
        put_f32(&hash, s->aim_degrees);
        put_f32(&hash, s->player_max_hp);
        for (i = 0u; i < 6u; ++i) put_u32(&hash, s->ammo[i]);
        for (i = 0u; i < 2u; ++i) { /* the revive state */
            put_u32(&hash, game->ghost[i].active);
            put_u32(&hash, game->ghost[i].timer);
            put_u32(&hash, game->ghost[i].dmg);
        }
    }
    for (i = 0u; i < NT_ENTITY_CAPACITY; ++i) {
        const NtEntity *entity = &game->entities.entities[i];
        if (entity->state != NT_ENTITY_ALIVE) continue;
        put_u32(&hash, i);
        put_u32(&hash, entity->type);
        put_u32(&hash, entity->flags);
        put_u32(&hash, (uint32_t)(int32_t)entity->hp);
        put_f32(&hash, entity->x);
        put_f32(&hash, entity->y);
        put_f32(&hash, entity->vx);
        put_f32(&hash, entity->vy);
    }
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p = &game->projectile_storage[i];
        if (!game->projectile_used[i]) continue;
        put_u32(&hash, i);
        put_f32(&hash, p->x);
        put_f32(&hash, p->y);
        put_f32(&hash, p->vx);
        put_f32(&hash, p->vy);
        put_f32(&hash, p->damage);
    }
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        const NtGamePickup *p = &game->pickup_storage[i];
        if (!game->pickup_used[i]) continue;
        put_u32(&hash, i);
        put_f32(&hash, p->x);
        put_f32(&hash, p->y);
    }
    for (i = 0u; i < NT_GAME_RAD_CAPACITY; ++i) {
        const NtGameRad *r = &game->rad_storage[i];
        if (!game->rad_used[i]) continue;
        put_u32(&hash, i);
        put_f32(&hash, r->x);
        put_f32(&hash, r->y);
        put_u32(&hash, r->value);
    }
    return hash.h;
}
