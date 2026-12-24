/* Projectiles: impacts, bursts and their update.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static void spawn_blood_streaks(NtGame *game, float x, float y, float base_ang)
{
    /* BloodGrenade/Destroy_0.gml:11 & BloodBall/Destroy_0.gml:18-22: 3x BloodStreak at 120 deg */
    unsigned k;
    for (k = 0; k < 3u; ++k) {
        NtGameShell *bs = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!bs) break;
        memset(bs, 0, sizeof(*bs));
        bs->x = x; bs->y = y;
        bs->rotation = base_ang + (float)k * 120.0f;
        bs->life_frames = 14u;
        bs->bullet_hit = 28u; /* BloodStreak */
    }
}

/* AcidStreak: speed 8, friction 0.4, one pass of its animation. */
static void spawn_acid_streaks(NtGame *game, float x, float y, float base, unsigned n, float step)
{
    unsigned k;
    for (k = 0u; k < n; ++k) {
        NtGameShell *as = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!as) break;
        memset(as, 0, sizeof(*as));
        as->x = x; as->y = y;
        as->rotation = base + (float)k * step;
        as->life_frames = 10u;
        as->bullet_hit = 50u;
    }
}

static bool boss_point_in_hitbox(const NtGameBoss *b, float px, float py, float pad)
{
    const NtBossData *bd = b ? nt_boss_by_id(b->boss_id) : NULL;
    if (!b || !bd) return false;
    /* NothingInactive (phase 0/1) has its own, smaller mask: mskNothingInactive. */
    if (b->boss_id == NT_BOSS_NOTHING && b->phase < 2u)
        return px >= b->x - 96.0f - pad && px <= b->x + 95.0f + pad &&
               py >= b->y - 30.0f - pad && py <= b->y + 78.0f + pad;
    return px >= b->x + bd->bbox_left - pad && px <= b->x + bd->bbox_right + pad &&
           py >= b->y + bd->bbox_top - pad && py <= b->y + bd->bbox_bottom + pad;
}

typedef struct { const NtExplosionSpec *spec; float x, y; const char *cause; } ExplosionHurt;

/* Player/enemy Step events cap speed, so a blast cannot fling its target out in one tick. */
static void blast_cap_speed(NtEntity *e)
{
    const float speed = e ? hypotf(e->vx, e->vy) : 0.0f;
    if (speed > 4.0f) { e->vx *= 4.0f / speed; e->vy *= 4.0f / speed; }
}

static void explosion_hurt_cb(NtGame *game, void *arg)
{
    const ExplosionHurt *eh = (const ExplosionHurt *)arg;
    const NtEntity *pl = nt_game_player(game);
    if (eh->spec->hurts_player && !game->debug_map_active && pl &&
        fabsf(pl->x - eh->x) <= eh->spec->radius + 4.0f && fabsf(pl->y - eh->y) <= eh->spec->radius + 4.0f) {
        float amount = eh->spec->damage;
        /* scr_explosion_generic_hit: Boiling Veins never lets a blast take the player below 4 HP. */
        if (nt_game_has_mutation(game, NT_MUT_BOILING_VEINS) && (float)pl->hp - amount < 4.0f)
            amount = (float)pl->hp - 4.0f;
        if (amount > 0.0f) {
            /* Explosions ignore the hurt i-frames; only Strong Spirit's longer grace still protects. */
            if (game->player_invulnerability_ticks <= 6u) game->player_invulnerability_ticks = 0;
            game->damage_source = eh->cause;
            if (nt_game_damage_player(game, amount,
                    atan2f(-(pl->y - eh->y), pl->x - eh->x) * 180.0f / NT_PI))
                blast_cap_speed(nt_entity_get(&game->entities, game->player));
        }
    }
}

/* Ally (hitme, team 2): one hit, then a few ticks of grace. It dies in update_ability_entities. */
static void ally_hurt(NtGame *game, NtGameAlly *al, float damage)
{
    if (!al->active || al->hp <= 0 || al->appear_ticks || al->hurt_ticks || damage <= 0.0f) return;
    al->hp = (int16_t)(al->hp - (int16_t)damage);
    al->hurt_ticks = 5u;
    emit_sfx(game, al->hp <= 0 ? NT_SND_sndAllyDead : NT_SND_sndAllyHurt, NT_SFX_PLAY);
}

/* One tick of a live explosion: everything overlapping it is hit again. */
static void blast_apply(NtGame *game, NtExplosionKind kind, float x, float y, bool hurts_player)
{
    const NtExplosionSpec *spec = &nt_explosion_data[kind];
    size_t ei, pi;
    if (hurts_player) {
        ExplosionHurt eh;
        eh.spec = spec; eh.x = x; eh.y = y;
        eh.cause = kind == NT_EXPLO_SMALL ? "SmallExplosion" : kind == NT_EXPLO_GREEN ? "GreenExplosion" :
            kind == NT_EXPLO_POPO ? "PopoExplosion" :
            (kind == NT_EXPLO_ROGUE_STRIKE || kind == NT_EXPLO_ROGUE_STRIKE_TB) ? "RogueStrike" : "Explosion";
        for_each_player(game, explosion_hurt_cb, &eh); /* every player in range, as in co-op */
        for (ei = 0; ei < NT_GAME_ALLY_CAPACITY; ++ei) /* what hurts a player hurts their allies */
            if (fabsf(game->allies[ei].x - x) <= spec->radius + 6.0f &&
                fabsf(game->allies[ei].y - y) <= spec->radius + 6.0f)
                ally_hurt(game, &game->allies[ei], spec->damage);
    }
    for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        const NtEntity *ee;
        if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
        if (kind == NT_EXPLO_POPO && is_idpd_enemy(en->source->name)) continue;
        ee = nt_entity_get_const(&game->entities, en->entity);
        if (ee && fabsf(ee->x - x) <= spec->radius + 6.0f && fabsf(ee->y - y) <= spec->radius + 6.0f) {
            (void)nt_game_damage_enemy(game, en->entity, spec->damage, spec->knockback,
                atan2f(-(ee->y - y), ee->x - x) * 180.0f / NT_PI);
            if (game->enemy_used[ei]) blast_cap_speed(nt_entity_get(&game->entities, en->entity));
        }
    }
    for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
        NtGameBoss *bs = &game->boss_storage[ei];
        if (!game->boss_used[ei] || !bs->active || bs->dead) continue;
        if (bs->z < -24.0f) continue;
        /* scr_can_hit: same team. The Captain's arrival blast (Last/Create_0.gml) spares him. */
        if (kind == NT_EXPLO_POPO && (bs->boss_id == NT_BOSS_LAST || bs->boss_id == NT_BOSS_VAN)) continue;
        if (boss_point_in_hitbox(bs, x, y, spec->radius)) {
            const float away = atan2f(-(bs->y - y), bs->x - x);
            bs->push_x += cosf(away) * 6.0f;
            bs->push_y -= sinf(away) * 6.0f;
            (void)nt_game_damage_boss(game, ei, spec->damage);
        }
    }
    if (spec->clears_enemy_proj) {
        /* MeatExplosion/Collision_projectile.gml:1-3 & PopoExplosion/Collision_projectile.gml:7-9 */
        for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            NtGameProjectile *pr;
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (!pr->hostile || pr->area_effect || pr->slash) continue;
            if (kind == NT_EXPLO_POPO && pr->grenade) continue;
            if (hypotf(pr->x - x, pr->y - y) <= spec->radius + 4.0f)
                release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
        }
    }
}

static bool blast_is_explosion(uint8_t kind)
{
    return kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_SMALL || kind == NT_EXPLO_GREEN;
}

/* Explosion/Collision_Explosion.gml: touching explosions shove each other 6 px every tick, and
   carry on breaking walls wherever they end up (Explosion/Collision_Wall.gml). */
static void push_blasts(NtGame *game)
{
    size_t i, j;
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
        NtGameBlast *b = &game->blasts[i];
        float ox, oy;
        if (!b->ticks || !blast_is_explosion(b->kind)) continue;
        ox = b->x; oy = b->y;
        for (j = 0u; j < NT_GAME_BLAST_CAPACITY; ++j) {
            const NtGameBlast *o = &game->blasts[j];
            const float reach = nt_explosion_data[b->kind].radius;
            float dx, dy, dir;
            if (j == i || !o->ticks || !blast_is_explosion(o->kind)) continue;
            dx = b->x - o->x; dy = b->y - o->y;
            if (dx * dx + dy * dy >= (reach + nt_explosion_data[o->kind].radius) *
                    (reach + nt_explosion_data[o->kind].radius)) continue;
            dir = atan2f(dy - rng_range(&game->rng, -1.0f, 1.0f), dx - rng_range(&game->rng, -1.0f, 1.0f));
            b->x += cosf(dir) * 6.0f;
            b->y += sinf(dir) * 6.0f;
        }
        if (b->x == ox && b->y == oy) continue;
        if (b->fx) {
            NtGameShell *fx = &game->decor_storage[b->fx - 1u];
            if (fx->x == ox && fx->y == oy) { fx->x = b->x; fx->y = b->y; }
            else b->fx = 0u; /* the slot was reused */
        }
        clear_walls_radius(game, b->x, b->y, nt_explosion_data[b->kind].radius + 4.0f, false);
    }
}

static void update_blasts(NtGame *game)
{
    size_t i;
    push_blasts(game);
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
        NtGameBlast *b = &game->blasts[i];
        if (!b->ticks) continue;
        if (b->fresh) { b->fresh = 0u; continue; } /* hit when it was created */
        --b->ticks;
        blast_apply(game, (NtExplosionKind)b->kind, b->x, b->y, b->hurts_player != 0u);
    }
    /* Props take one blast per tick (the platform reads a single request). */
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY && !game->explo_prop_pending; ++i) {
        const NtGameBlast *b = &game->blasts[(game->blast_prop_turn + i) % NT_GAME_BLAST_CAPACITY];
        if (!b->ticks) continue;
        game->explo_prop_pending = 1u;
        game->explo_prop_x = b->x;
        game->explo_prop_y = b->y;
        game->explo_prop_rad = nt_explosion_data[b->kind].radius + 6.0f;
        game->explo_prop_dmg = nt_explosion_data[b->kind].damage;
        game->blast_prop_turn = (uint8_t)((game->blast_prop_turn + i + 1u) % NT_GAME_BLAST_CAPACITY);
    }
}

static void spawn_blast(NtGame *game, float x, float y, NtExplosionKind kind, bool hurts_player)
{
    const NtExplosionSpec *spec;
    NtGameShell *ex;
    if (!game || (unsigned)kind >= (unsigned)NT_EXPLO_COUNT) return;
    spec = &nt_explosion_data[kind];
    if (kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_SMALL || kind == NT_EXPLO_GREEN)
        nt_game_add_screenshake(game, 7.0f); /* Explosion/Create_0.gml:33 */
    /* Creators play these (e.g. Grenade/Destroy_0.gml, MeatExplosion/Create_0.gml:19). */
    if (kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_GREEN) emit_sfx(game, NT_SND_sndExplosion, NT_SFX_PLAY);
    else if (kind == NT_EXPLO_SMALL) emit_sfx(game, NT_SND_sndExplosionS, NT_SFX_PLAY);
    else if (kind == NT_EXPLO_MEAT) emit_sfx(game, NT_SND_sndMeatExplo, NT_SFX_PLAY);
    {
        const float eff_radius = spec->radius;
        game->debug_last_explo_x = x;
        game->debug_last_explo_y = y;
        game->debug_last_explo_dmg_rad = eff_radius;
        game->debug_last_explo_wall_rad = spec->destroys_walls ? eff_radius : 0.0f;
        game->debug_last_explo_ticks = 30u;
        game->explo_prop_pending = 1u;
        game->explo_prop_x = x;
        game->explo_prop_y = y;
        game->explo_prop_rad = eff_radius + 6.0f;
        game->explo_prop_dmg = spec->damage;
        /* PizzaEntrance/Collision_Explosion.gml: explosion on 2-1 grate opens Pizza Sewers (102)! */
        (void)nt_game_trigger_pizza_grate(game, x, y, eff_radius + 8.0f);
        (void)nt_game_damage_proto_statue(game, x, y, eff_radius + 8.0f, spec->damage);
    }
    if ((kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_GREEN) &&
        nt_game_has_crown(game, NT_CROWN_DEATH)) {
        unsigned n;
        for (n = 0u; n < 3u; ++n) {
            const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, x + cosf(a) * 12.0f, y - sinf(a) * 12.0f,
                NT_EXPLO_SMALL);
        }
    }
    ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (ex) {
        memset(ex, 0, sizeof(*ex));
        ex->x = x; ex->y = y;
        ex->life_frames = spec->life_frames;
        ex->bullet_hit = spec->decor_kind;
    }
    if (spec->destroys_walls) {
        clear_walls_radius(game, x, y, spec->radius + 4.0f, spec->leaves_scorch != 0u);
    }
    blast_apply(game, kind, x, y, hurts_player);
    if (kind != NT_EXPLO_PLASMA && spec->life_frames > 1u) { /* PlasmaImpact is not an Explosion */
        size_t i;
        for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
            NtGameBlast *bl = &game->blasts[i];
            if (bl->ticks) continue;
            bl->x = x; bl->y = y;
            bl->kind = (uint8_t)kind;
            bl->ticks = (uint8_t)(spec->life_frames - 1u);
            bl->hurts_player = hurts_player ? 1u : 0u;
            bl->fresh = 1u;
            bl->fx = ex ? (uint8_t)(ex - game->decor_storage + 1) : 0u;
            break;
        }
    }
}

void nt_game_spawn_explosion_typed(NtGame *game, float x, float y, NtExplosionKind kind)
{
    if ((unsigned)kind >= (unsigned)NT_EXPLO_COUNT) return;
    spawn_blast(game, x, y, kind, nt_explosion_data[kind].hurts_player != 0u);
}

void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind)
{
    if (!game) return;
    if (kind == 4u) {
        const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
        unsigned b;
        nt_game_spawn_explosion_typed(game, x, y - 8.0f, NT_EXPLO_NORMAL);
        for (b = 0; b < 16u; ++b) {
            float ang = base_ang + (float)b * 22.5f;
            float rad = ang * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 5.0f, 12.0f);
            void *slot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
            NtGameProjectile *p = (NtGameProjectile *)slot;
            if (ph.index == UINT16_MAX || !p) break;
            game->projectile_generations[ph.index] = ph.generation;
            memset(p, 0, sizeof(*p));
            p->x = x; p->y = y - 12.0f;
            p->vx = cosf(rad) * spd;
            p->vy = -sinf(rad) * spd;
            p->angle_degrees = ang;
            p->damage = 1.0f;
            p->friction = 0.6f;
            p->bouncing = 1u;
            p->hostile = 8u;
            p->lifetime_ticks = 45u;
        }
        return;
    }
    if (kind == 3u) {
        unsigned g;
        nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_NORMAL);
        for (g = 0; g < 25u; ++g) {
            NtGameShell *tg = (NtGameShell *)nt_ring_push(&game->decor_ring);
            float ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 0.2f, 1.7f);
            if (!tg) break;
            memset(tg, 0, sizeof(*tg));
            tg->x = x; tg->y = y;
            tg->vx = cosf(ang) * spd; tg->vy = -sinf(ang) * spd;
            tg->rotation = rng_range(&game->rng, 0.0f, 360.0f);
            tg->life_frames = 90u;
            tg->bullet_hit = 10u; /* ToxicGas */
        }
        return;
    }
    (void)radius; (void)damage;
    nt_game_spawn_explosion_typed(game, x, y,
        kind == 2u ? NT_EXPLO_POPO : (kind == 1u ? NT_EXPLO_GREEN : NT_EXPLO_NORMAL));
}

static void trigger_projectile_destroy_fx(NtGame *game, const NtGameProjectile *snap)
{
    /* Unified 1:1 GML Destroy_0 for player projectiles (wall, enemy, fuse, AND prop impact!). */
    const float sx_e = snap->x, sy_e = snap->y;
    const uint8_t sk = snap->special_kind;
    const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned k;
    if (!game || snap->hostile) return;
    if (sk == 27u) {
        /* FlameShell/Destroy_0.gml: leaves a Flame at half speed. */
        NtGameProjectile *cf = NULL;
        NtHandle fh = nt_pool_alloc(&game->projectile_pool, (void **)&cf);
        if (fh.index != UINT16_MAX && cf) {
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = 7u; cf->lifetime_ticks = 24u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = snap->vx * 0.5f; cf->vy = snap->vy * 0.5f;
        }
        return;
    }
    if (sk == 19u || sk == 20u) /* FlakBullet/Destroy_0.gml:10-13 */
        for (k = 0u; k < 6u; ++k)
            spawn_weapon_fx(game, 16u, sx_e, sy_e,
                rng_range(&game->rng, -2.0f, 2.0f), rng_range(&game->rng, -2.0f, 2.0f), 0.0f, 12u);
    if (sk == 16u) {
        /* Nuke/Destroy_0.gml:7-9: 8x Explosion at 12 px (_ang += 60) */
        for (k = 0; k < 8u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 12.0f, sy_e - sinf(a) * 12.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 1u) {
        /* Rocket/Destroy_0.gml:5-19: 1x Explosion center + 3x SmallExplosion at 16 px (120 deg) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            spawn_blast(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_SMALL, false);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 3u) {
        /* Grenade/Destroy_0.gml:1-7 (sticky=1): 3x Explosion at 16 px (120 deg) */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 3u;
    } else if (sk == 22u) {
        /* HeavyGrenade/Destroy_0.gml:2: GreenExplosion (dmg 12) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_GREEN);
    } else if (sk == 2u) {
        /* ClusterNade/Destroy_0.gml:1-12: 8x SmallGrenade (spd 3..5, friction 0.4) */
        emit_sfx(game, NT_SND_sndClusterOpen, NT_SFX_PLAY); /* :15 */
        const float pdir = atan2f(-snap->vy, snap->vx);
        for (k = 0; k < 8u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cg = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 3.0f, 5.0f);
            if (ch.index == UINT16_MAX || !cg) break;
            memset(cg, 0, sizeof(*cg));
            cg->weapon_id = 7u; cg->proj_sprite_id = 27u; cg->ammo_type = 4u; cg->damage = 5.0f; cg->knockback = 4.0f;
            cg->grenade = 1u; cg->friction = 0.4f; cg->x = sx_e; cg->y = sy_e;
            cg->vx = cosf(a) * spd + cosf(pdir) * 2.0f; cg->vy = -sinf(a) * spd - sinf(pdir) * 2.0f;
            cg->lifetime_ticks = 24u;
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 4u) {
        nt_game_spawn_explosion(game, sx_e, sy_e, 24.0f, 5.0f, 3u);
    } else if (sk == 18u) {
        /* BloodGrenade/Destroy_0.gml:6-11: 3x MeatExplosion at 24 px (120 deg) + 3x BloodStreak */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 3u;
    } else if (sk == 12u) {
        /* BloodBall/Destroy_0.gml:5-22: PortalClear (no scorch) + 6x MeatExplosion at 24 px + 3x BloodStreak */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 6u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 6u;
    } else if (sk == 17u) {
        /* PlasmaHuge/Destroy_0.gml:7-17: 4x PlasmaBig (90 deg) + PortalClear (r=48, no scorch) */
        clear_walls_box(game, sx_e, sy_e, 48.0f);
        for (k = 0; k < 4u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 90.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 35u; cp->ammo_type = 5u; cp->damage = 15.0f; cp->knockback = 6.0f;
            cp->plasma = 1u; cp->special_kind = 9u; cp->proj_sprite_id = 43u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 3.0f; cp->vy = -sinf(a) * 3.0f;
            cp->visual_scale = 1.4f;
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 9u) {
        /* PlasmaBig/Destroy_0.gml:8-16: 10x PlasmaBall (spd=2, 36 deg) + PortalClear (no scorch) */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 10u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 36.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 34u; cp->ammo_type = 5u; cp->damage = 4.0f; cp->knockback = 4.0f;
            cp->plasma = 1u; cp->proj_sprite_id = 42u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 2.0f; cp->vy = -sinf(a) * 2.0f;
            cp->visual_scale = 1.0f;
        }
        game->debug_last_shot_children = 10u;
    } else if (sk == 19u) {
        /* FlakBullet/Destroy_0.gml:1-6: 16x Bullet2 (spd 8..16) */
        for (k = 0; k < 16u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cb = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 8.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cb) break;
            memset(cb, 0, sizeof(*cb));
            cb->weapon_id = 5u; cb->ammo_type = 2u; cb->damage = 2.0f; cb->knockback = 2.0f;
            cb->bouncing = 1u; cb->friction = NT_BULLET2_FRICTION; cb->proj_sprite_id = 2u; cb->x = sx_e; cb->y = sy_e;
            cb->vx = cosf(a) * spd; cb->vy = -sinf(a) * spd;
        }
        game->debug_last_shot_children = 16u;
    } else if (sk == 20u) {
        /* SuperFlakBullet/Destroy_0.gml:5-10: 5x FlakBullet (spd 12..16, 72 deg) */
        for (k = 0; k < 5u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 72.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 12.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cf) break;
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 38u; cf->ammo_type = 2u; cf->damage = 6.0f; cf->knockback = 4.0f;
            cf->special_kind = 19u; cf->proj_sprite_id = 9u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * spd; cf->vy = -sinf(a) * spd; cf->lifetime_ticks = 14u;
        }
        game->debug_last_shot_children = 5u;
    } else if (sk == 11u) {
        /* Devastator/Destroy_0.gml:4-8: PortalClear + 4x PlasmaImpact (+-24 px) */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 4u; ++k) {
            nt_game_spawn_explosion_typed(game,
                sx_e + rng_range(&game->rng, -24.0f, 24.0f),
                sy_e + rng_range(&game->rng, -24.0f, 24.0f), NT_EXPLO_PLASMA);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 10u) {
        /* LightningBall/Destroy_0.gml:4-6: PortalClear + 9x Lightning bolts */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 9u; ++k)
            spawn_lightning(game, sx_e, sy_e, rng_range(&game->rng, 0.0f, 360.0f),
                10u + nt_rng_bounded(&game->rng, 11u));
        game->debug_last_shot_children = 9u;
    } else if (sk == 28u) {
        /* UltraGrenade/Destroy_0.gml: 3x GreenExplosion at 16 px. */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_GREEN);
        }
        game->debug_last_shot_children = 3u;
    } else if (sk == 8u) {
        /* Flare/Destroy_0.gml: 20 Flames, random direction, speed 4..5. */
        const unsigned flames = snap->weapon_id == 52u ? 20u : 8u;
        for (k = 0; k < flames; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (float)k * 45.0f * NT_PI / 180.0f, spd = 5.0f;
            if (ch.index == UINT16_MAX || !cf) break;
            if (flames == 20u) {
                a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                spd = rng_range(&game->rng, 4.0f, 5.0f);
            }
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = 7u; cf->lifetime_ticks = 24u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * spd; cf->vy = -sinf(a) * spd;
        }
        game->debug_last_shot_children = (uint8_t)flames;
    } else if (snap->grenade) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
    } else if (snap->plasma) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_PLASMA);
    }
}

bool nt_game_trigger_projectile_impact(NtGame *game, size_t slot)
{
    NtGameProjectile snap;
    if (!game || slot >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[slot]) return false;
    snap = game->projectile_storage[slot];
    release_projectile(game, slot, PROJECTILE_DESTROY_HIT);
    trigger_projectile_destroy_fx(game, &snap);
    return true;
}

void nt_game_destroy_projectile(NtGame *game, size_t index)
{
    NtGameProjectile *p;
    if (!game || index >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[index]) return;
    p = &game->projectile_storage[index];
    /* Explosive projectiles (allied or enemy) detonate on prop impact! */
    if (p->grenade) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, 0u); /* Explosion/Create_0.gml:3 dmg=5 */
    } else if (p->hostile == 12u || p->visual_kind == 12u ||
        p->hostile == 24u || p->visual_kind == 24u) {
        nt_game_spawn_explosion(game, p->x, p->y, 28.0f, 8.0f, 0u);
    } else if (p->hostile == 19u || p->visual_kind == 19u ||
        p->hostile == 23u || p->visual_kind == 23u) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 8.0f, 2u);
    }
    release_projectile(game, index, PROJECTILE_DESTROY_HIT);
}

bool nt_game_damage_enemy(NtGame *game, NtEntityHandle handle, float damage,
    float knockback, float direction_degrees)
{
    NtEntity *entity;
    NtGameEnemy *enemy;
    if (!game || damage <= 0.0f) return false;
    entity = nt_entity_get(&game->entities, handle);
    enemy = enemy_from_entity(game, entity);
    /* Bullets ignore hurt_ticks (GML check_inframes=false); slashes check it in the hit test. */
    if (!entity || !enemy || entity->state != NT_ENTITY_ALIVE)
        return false;
    if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
        return false; /* BecomeTurret is underground (not a hitme yet). */
    if (enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0 && enemy->flight_phase >= 1u)
        return false; /* BigMaggotBurrow is not a hitme (invulnerable while burrowing/underground/emerging). */
    entity->hp = (int16_t)((float)entity->hp - damage);
    enemy->animation_state = NT_GAME_STATE_HURT;
    enemy->image_index = 0.0f; /* scr_hit.gml:31-32 */
    enemy->hurt_ticks = 6u;
    if (enemy->source && (enemy->drop_seed & 1u) && game->current_area_id != 101 &&
        (strcmp(enemy->source->name, "Grunt") == 0 || strcmp(enemy->source->name, "Inspector") == 0 ||
         strcmp(enemy->source->name, "Shielder") == 0)) {
        const char *sn = enemy->source->name;
        emit_sfx(game, sn[0] == 'G' ? NT_SND_sndGruntHurtF :
            (sn[0] == 'I' ? NT_SND_sndInspectorHurtF : NT_SND_sndShielderHurtF), NT_SFX_HIT);
        if (entity->hp <= 0)
            emit_sfx(game, sn[0] == 'G' ? NT_SND_sndGruntDeadF :
                (sn[0] == 'I' ? NT_SND_sndInspectorDeadF : NT_SND_sndShielderDeadF), NT_SFX_PLAY);
    } else
    emit_object_sfx(game, enemy->source ? enemy->source->name : "enemy",
        entity->x, entity->y, entity->hp <= 0);
    if (!enemy->is_prop && !(enemy->source && strcmp(enemy->source->name, "FrogEgg") == 0)) {
        /* Props (SnowMan/WaterMine/Barrels/RadChest) & FrogEgg (friction=1000) never slide on hit! */
        enemy->knockback_x += cosf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        enemy->knockback_y -= sinf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        entity->vx += enemy->knockback_x;
        entity->vy += enemy->knockback_y;
    }
    enemy->knockback_x = enemy->knockback_y = 0.0f;
    if (entity->hp <= 0) {
        enemy->dead = 1u;
        (void)nt_entity_destroy(&game->entities, handle, game);
    }
    return true;
}

static void rebuild_enemy_grid(NtGame *game)
{
    size_t i;
    const size_t cells = (size_t)game->map_width * game->map_height;
    for (i = 0; i < NT_GAME_GRID_MAX_CELLS; ++i) game->enemy_grid_heads[i] = -1;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle h;
        NtGameEnemy *enemy;
        NtEntity *entity;
        int tx, ty;
        size_t cell;
        game->enemy_grid_next[i] = -1;
        if (!game->enemy_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, h);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!entity || !game->map_width || !game->map_height ||
            cells > NT_GAME_GRID_MAX_CELLS) continue;
        if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
            continue; /* BecomeTurret is underground; projectiles pass over it. */
        tx = (int)floorf(entity->x / NT_GAME_TILE_SIZE);
        ty = (int)floorf(entity->y / NT_GAME_TILE_SIZE);
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
        cell = (size_t)ty * game->map_width + (size_t)tx;
        game->enemy_grid_next[i] = game->enemy_grid_heads[cell];
        game->enemy_grid_heads[cell] = (int16_t)i;
    }
}

/* mskSlash (origin 16,24; 64x48) or the sprShank mask, rotated with the swing. The port
   keeps the projectile at the sprite centre, so step back to the GML origin first. */
static bool slash_overlaps(const NtGameProjectile *p, float x, float y,
    float left, float right, float top, float bottom)
{
    const bool shank = p->special_kind == 13u;
    const bool far = p->special_kind == 15u || p->special_kind == 21u ||
        (p->proj_sprite_id < NT_PROJ_SPRITE_COUNT &&
         strcmp(nt_proj_sprite_names[p->proj_sprite_id], "sprEnergySlash") == 0);
    const bool mega = p->proj_sprite_id > 0u && p->proj_sprite_id <= NT_PROJ_SPRITE_COUNT &&
        strcmp(nt_proj_sprite_names[p->proj_sprite_id - 1u], "sprMegaSlash") == 0;
    const float centre = shank ? 21.0f : (mega ? 36.0f : (far ? 32.0f : 24.0f));
    /* mskMegaSlash is 96x72 with origin (24,36). */
    const float u0 = shank ? 6.0f : (mega ? -24.0f : -16.0f), u1 = shank ? 36.0f : (mega ? 72.0f : 48.0f);
    const float half = shank ? 5.0f : (mega ? 36.0f : 24.0f);
    const float rad = p->angle_degrees * NT_PI / 180.0f;
    const float c = cosf(rad), s = -sinf(rad);
    const float dx = x + (right - left) * 0.5f - (p->x - c * centre);
    const float dy = y + (bottom - top) * 0.5f - (p->y - s * centre);
    const float u = dx * c + dy * s, v = dy * c - dx * s;
    const float r = (left + right + top + bottom) * 0.25f;
    return u >= u0 - r && u <= u1 + r && v >= -half - r && v <= half + r;
}

/* mskBolt is a thin line that turns with the bolt: from 8 px behind to 15 ahead (mskHeavyBolt
   7 ahead). Samples along it, as the unturned box reached walls far to one side. */
#define BOLT_SAMPLES 7u
static unsigned bolt_mask_points(float x, float y, float angle_degrees, bool heavy,
    float px[BOLT_SAMPLES], float py[BOLT_SAMPLES])
{
    const float c = cosf(angle_degrees * NT_PI / 180.0f), s = -sinf(angle_degrees * NT_PI / 180.0f);
    const float front = heavy ? 7.0f : 15.0f;
    unsigned n = 0u;
    float d;
    for (d = -8.0f; d < front && n + 1u < BOLT_SAMPLES; d += 4.0f, ++n) {
        px[n] = x + c * d;
        py[n] = y + s * d;
    }
    px[n] = x + c * front;
    py[n] = y + s * front;
    return n + 1u;
}

static float bolt_angle(const NtGameProjectile *p)
{
    return p->vx != 0.0f || p->vy != 0.0f ? atan2f(-p->vy, p->vx) * 180.0f / NT_PI
                                         : p->angle_degrees;
}

bool nt_game_bolt_hits_wall(const NtGame *game, float x, float y, float angle_degrees, bool heavy)
{
    static const float thin[4] = {1.0f, 0.0f, 1.0f, 0.0f};
    float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
    const unsigned n = bolt_mask_points(x, y, angle_degrees, heavy, px, py);
    unsigned i;
    for (i = 0u; i < n; ++i)
        if (projectile_wall_at(game, px[i], py[i], thin)) return true;
    return false;
}

static bool bolt_touches_box(const NtGameProjectile *p, float left, float right, float top,
    float bottom)
{
    float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
    const unsigned n = bolt_mask_points(p->x, p->y, bolt_angle(p), p->bolt == 2u, px, py);
    unsigned i;
    for (i = 0u; i < n; ++i)
        if (px[i] + 1.0f >= left && px[i] - 1.0f <= right &&
            py[i] + 1.0f >= top && py[i] - 1.0f <= bottom)
            return true;
    return false;
}

/* A moving projectile against the walls with its own mask. */
static const float nt_bigdog_missile_extent[4] = {8.0f, 7.0f, 4.0f, 3.0f};

static bool projectile_blocked(const NtGame *game, const NtGameProjectile *p, float x, float y,
    const float extent[4])
{
    if (p->bolt && !p->hostile)
        return nt_game_bolt_hits_wall(game, x, y, bolt_angle(p), p->bolt == 2u);
    return projectile_wall_at(game, x, y, extent);
}

/* GML image_xscale of a plasma shot: the port draws Big/Huge with a larger visual_scale (1.4 / 1.8)
   on a smaller sprite; Laser Brain makes the ball bigger (PlasmaBall/Create_0.gml: +0.2). */
static float plasma_scale(const NtGame *game, const NtGameProjectile *p)
{
    const float drawn = p->special_kind == 17u ? 0.8f : p->special_kind == 9u ? 0.4f : 0.0f;
    return p->visual_scale - drawn + (nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 0.2f : 0.0f);
}

static bool projectile_hit_enemy(NtGame *game, NtGameProjectile *projectile)
{
    const float *projectile_extent = (projectile->bolt ? nt_special_projectile_mask_extents[0] :
        (projectile->grenade ? nt_special_projectile_mask_extents[1] :
        (projectile->plasma ? nt_special_projectile_mask_extents[2] :
            nt_bullet_mask_extents[projectile->bouncing ? 1 : 0])));
    uint8_t visited[NT_GAME_ENEMY_CAPACITY] = {0};
    int cx, cy, ox, oy;
    if (!game->map_width || !game->map_height) return false;
    cx = (int)floorf(projectile->x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(projectile->y / NT_GAME_TILE_SIZE);
    const int reach = projectile->slash ? 2 : 1;
    for (oy = -reach; oy <= reach; ++oy) for (ox = -reach; ox <= reach; ++ox) {
      int16_t slot;
      const int tx = cx + ox, ty = cy + oy;
      if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
      slot = game->enemy_grid_heads[(size_t)ty * game->map_width + (size_t)tx];
      while (slot >= 0) {
        const size_t i = (size_t)slot;
        NtHandle pool_handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        slot = game->enemy_grid_next[i];
        if (visited[i] || !game->enemy_used[i]) continue;
        visited[i] = 1u;
        pool_handle.index = (uint16_t)i;
        pool_handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, pool_handle);
        if (!enemy || !enemy->active) continue;
        /* Slash: scr_can_hit with i-frames, so it can land again after 6 frames. */
        /* DogGuardian/Other_10.gml:27 sets nexthurt = 0 every leap tick: no i-frames while it jumps. */
        if (projectile->slash ? (enemy->hurt_ticks != 0u &&
                !(enemy->source && strcmp(enemy->source->name, "DogGuardian") == 0 && enemy->rage == 2u)) :
            (!projectile->plasma && nt_projectile_has_hit(projectile, i))) continue;
        entity = nt_entity_get(&game->entities, enemy->entity);
        if (!entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (projectile->slash) {
            if (!slash_overlaps(projectile, entity->x, entity->y, (float)enemy->mask_left,
                    (float)enemy->mask_right, (float)enemy->mask_top, (float)enemy->mask_bottom))
                continue;
        } else if (projectile->bolt && !projectile->hostile) {
            if (!bolt_touches_box(projectile, entity->x - enemy->mask_left,
                    entity->x + enemy->mask_right, entity->y - enemy->mask_top,
                    entity->y + enemy->mask_bottom))
                continue;
        } else if (projectile->x + projectile_extent[1] < entity->x - enemy->mask_left ||
            projectile->x - projectile_extent[0] > entity->x + enemy->mask_right ||
            projectile->y + projectile_extent[3] < entity->y - enemy->mask_top ||
            projectile->y - projectile_extent[2] > entity->y + enemy->mask_bottom)
            continue;
        {
            float damage = projectile->damage;
            const int16_t hp_before = entity->hp;
            bool hit;
            /* Shielder / EliteShielder active shield deflects player projectiles. */
            if (!projectile->hostile && enemy->source && enemy->rage &&
                (strcmp(enemy->source->name, "Shielder") == 0 ||
                 strcmp(enemy->source->name, "EliteShielder") == 0)) {
                projectile->vx = -projectile->vx;
                projectile->vy = -projectile->vy;
                projectile->hostile = 9u;
                return false;
            }
            if (projectile->plasma) damage = floorf(damage * plasma_scale(game, projectile) + 0.001f);
            /* Bullet2/Create_0.gml:12-13 + Alarm_2.gml:1 + scr_hit.gml:123: point-blank +1 bonus damage for 2 ticks! */
            if (!projectile->hostile && projectile->bouncing && !projectile->grenade && projectile->age_frames <= 2u)
                damage += 1.0f;
            if (!projectile->hostile && projectile->special_kind == 25u)
                ++enemy->extra_raddrop; /* HorrorBullet/Collision_hitme.gml:9: raddrop++ per hit */
            hit = nt_game_damage_enemy(game, enemy->entity, damage,
                projectile->knockback, atan2f(-projectile->vy, projectile->vx) *
                180.0f / NT_PI);
            /* Recycle Gland (scr_hit.gml:103): 60% of hit Bullet1/HeavyBullet/BouncerBullet refund +1 bullet! */
            if (hit && !projectile->hostile && projectile->ammo_type == 1u &&
                nt_game_has_mutation(game, NT_MUT_RECYCLE_GLAND) &&
                nt_rng_bounded(&game->rng, 100u) < 60u) {
                const NtEntity *pl_rg = nt_entity_get_const(&game->entities, game->player);
                grant_ammo_amount(game, 1u, 1u);
                if (pl_rg) spawn_player_fx(game, NT_PFX_RECYCLE_GLAND, true, pl_rg->x, pl_rg->y, 8u);
            }
            if (hit) {
                nt_projectile_add_hit(projectile, i);
                if (projectile->special_kind == 15u && !projectile->hostile)
                    spawn_lightning(game, projectile->x, projectile->y,
                        projectile->angle_degrees + rng_range(&game->rng, -6.0f, 6.0f),
                        6u + nt_rng_bounded(&game->rng, 5u)); /* LightningSlash/Collision_hitme.gml */
                if (projectile->slash) return false; /* Slash/Collision_hitme: cleave all targets! */
                /* scr_projectile_generic_bolt_hit: bolts pierce low-HP targets, splinters never do;
                   otherwise a BoltStick stays pinned on the target. */
                if (projectile->bolt && !projectile->hostile && projectile->proj_sprite_id &&
                    projectile->proj_sprite_id <= NT_PROJ_SPRITE_COUNT) {
                    const bool splinter =
                        strcmp(nt_proj_sprite_names[projectile->proj_sprite_id - 1u], "sprSplinter") == 0;
                    NtGameShell *pin;
                    if (!splinter && hp_before < projectile->damage * 0.5f) return false;
                    pin = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (pin) {
                        memset(pin, 0, sizeof(*pin));
                        pin->bullet_hit = 63u;
                        pin->pin_sprite = projectile->proj_sprite_id;
                        pin->vx = (float)i;
                        pin->vy = (float)game->enemy_generations[i];
                        pin->rotation = (projectile->vx != 0.0f || projectile->vy != 0.0f) ?
                            atan2f(-projectile->vy, projectile->vx) * 180.0f / NT_PI :
                            projectile->angle_degrees;
                        pin->x = entity->x - cosf(pin->rotation * NT_PI / 180.0f) * 16.0f;
                        pin->y = entity->y + sinf(pin->rotation * NT_PI / 180.0f) * 16.0f;
                        pin->life_frames = UINT16_MAX;
                    }
                }
            }
            return hit;
        }
      }
    }
    return false;
}

static void activate_area_effect(NtGameProjectile *p, bool plasma)
{
    if (!p) return;
    p->area_effect = 1u;
    p->plasma_impact = plasma ? 1u : 0u;
    p->plasma = 0u;
    p->grenade = 0u;
    p->stuck = 0u;
    p->vx = p->vy = 0.0f;
    p->damage = plasma ? 10.0f : 5.0f;
    p->knockback = plasma ? 2.0f : 6.0f; /* PlasmaImpact/Collision_hitme.gml:2 kb=2; Explosion kb=6 */
    p->effect_radius = 0.0f; /* axis extents below are source-generated from masks */
    p->lifetime_ticks = plasma ? nt_projectile_visual_data.plasma_impact_ticks :
        nt_projectile_visual_data.explosion_ticks;
    p->age_frames = 0u;
    nt_projectile_clear_hits(p);
}

static bool update_area_effect(NtGame *game, NtGameProjectile *p)
{
    const float left = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_left :
        nt_projectile_visual_data.explosion_left;
    const float right = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_right :
        nt_projectile_visual_data.explosion_right;
    const float top = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_top :
        nt_projectile_visual_data.explosion_top;
    const float bottom = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_bottom :
        nt_projectile_visual_data.explosion_bottom;
    size_t i;
    /* PizzaEntrance/Collision_Explosion.gml: grenades and rockets explode through here too. */
    if (!p->plasma_impact && p->age_frames == 0u)
        (void)nt_game_trigger_pizza_grate(game, p->x, p->y, right + 8.0f);
    if (!p->plasma_impact && p->age_frames == 0u && !game->debug_map_active && game->tiles) {
        /* Explosion/Collision_Wall.gml: destroy walls within 28 px (keep outer map border). */
        int tx, ty;
        const int cx = (int)(p->x / NT_GAME_TILE_SIZE);
        const int cy = (int)(p->y / NT_GAME_TILE_SIZE);
        if (game->world_on_wall_destroy) {
            game->world_on_wall_destroy(game->world_cb_user, p->x, p->y, 32.0f, true);
        }
        /* Grenade/Collision_Explosion.gml:4: explosions detonate nearby grenades in chain reaction! */
        {
            size_t gi;
            for (gi = 0; gi < NT_GAME_PROJECTILE_CAPACITY; ++gi) {
                NtGameProjectile *gp;
                if (!game->projectile_used[gi]) continue;
                gp = &game->projectile_storage[gi];
                if (gp != p && gp->grenade && !gp->area_effect &&
                    hypotf(gp->x - p->x, gp->y - p->y) <= 36.0f) {
                    activate_area_effect(gp, false);
                }
            }
        }
        for (ty = cy - 1; ty <= cy + 1; ++ty) {
            for (tx = cx - 1; tx <= cx + 1; ++tx) {
                if (tx <= 0 || ty <= 0 || tx >= (int)game->map_width - 1 ||
                    ty >= (int)game->map_height - 1) continue;
                if (game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL) {
                    const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                    const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                    if (hypotf(wx - p->x, wy - p->y) <= 44.0f)
                        game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] = NT_TILE_FLOOR;
                }
            }
        }
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        if (nt_projectile_has_hit(p, i) || !game->enemy_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!enemy || !entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (entity->x + enemy->mask_right < p->x - left ||
            entity->x - enemy->mask_left > p->x + right ||
            entity->y + enemy->mask_bottom < p->y - top ||
            entity->y - enemy->mask_top > p->y + bottom) continue;
        if (nt_game_damage_enemy(game, enemy->entity, p->damage,
            p->knockback, atan2f(-(entity->y - p->y), entity->x - p->x) *
                180.0f / NT_PI)
            || !game->enemy_used[i])
            nt_projectile_add_hit(p, i);
    }
    if (!p->plasma_impact) {
        /* Explosion/Collision_hitme.gml has no once-only rule: hit again next tick, players too. */
        ExplosionHurt eh;
        eh.spec = &nt_explosion_data[NT_EXPLO_NORMAL]; eh.x = p->x; eh.y = p->y;
        eh.cause = "Explosion"; /* read by the game over portrait */
        if (!game->debug_map_active) for_each_player(game, explosion_hurt_cb, &eh);
        nt_projectile_clear_hits(p);
    }
    if (p->lifetime_ticks && ++p->age_frames >= p->lifetime_ticks) return false;
    return true;
}

static void spawn_flak_burst(NtGame *game, float x, float y, uint8_t flak_tier)
{
    /* FlakBullet/Destroy_0.gml: 12 Bullet2 radial; SuperFlakBullet: 2 FlakBullet + 12 Bullet2! */
    unsigned k;
    nt_game_add_freeze(game, flak_tier > 1u ? 100u : 20u); /* (Super)FlakBullet/Destroy_0 */
    for (k = 0; k < 12u; ++k) {
        void *item = NULL;
        NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
        NtGameProjectile *c = (NtGameProjectile *)item;
        float ang, spd;
        if (h.index == UINT16_MAX || !c) break;
        memset(c, 0, sizeof(*c));
        ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        spd = rng_range(&game->rng, 10.0f, 16.0f);
        c->weapon_id = 5u;
        c->proj_sprite_id = 2u; /* sprBullet2 */
        c->ammo_type = 2u;
        c->damage = 2.0f;
        c->knockback = 2.0f;
        c->bouncing = 1u;
        c->x = x; c->y = y;
        c->vx = cosf(ang) * spd;
        c->vy = -sinf(ang) * spd;
        c->angle_degrees = ang * 180.0f / NT_PI;
        c->visual_scale = 1.0f;
    }
    if (flak_tier >= 2u) {
        for (k = 0; k < 2u; ++k) {
            void *item = NULL;
            NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
            NtGameProjectile *c = (NtGameProjectile *)item;
            float ang, spd;
            if (h.index == UINT16_MAX || !c) break;
            memset(c, 0, sizeof(*c));
            ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            spd = rng_range(&game->rng, 8.0f, 11.0f);
            c->weapon_id = 38u;
            c->proj_sprite_id = 9u; /* sprFlakBullet */
            c->ammo_type = 2u;
            c->damage = 5.0f;
            c->knockback = 6.0f;
            c->flak = 1u;
            c->friction = 0.4f;
            c->angle_degrees = ang * 180.0f / NT_PI;
            c->x = x; c->y = y;
            c->vx = cosf(ang) * spd;
            c->vy = -sinf(ang) * spd;
            c->visual_scale = 1.0f;
        }
    }
}

#include "projectile_classes.inc"

static void update_projectiles(NtGame *game)
{
    NtShot shot;
    size_t i;
    /* Pre-pass: player melee slashes deflect/bat incoming projectiles BEFORE hostile projectiles
       move into a lunging player (matches GML Slash/Collision_projectile priority). */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtGameProjectile *p;
        size_t j;
        if (!game->projectile_used[i]) continue;
        p = &game->projectile_storage[i];
        if (!p->slash || p->hostile || p->area_effect) continue;
        /* Slash/Collision_projectile.gml:4 + ToxicGas/Alarm_0.gml:2 (typ=2 after 10 ticks): Slash destroys ToxicGas! */
        for (j = 0; j < NT_GAME_DECOR_CAPACITY; ++j) {
            NtGameShell *tg = &game->decor_storage[j];
            if (tg->bullet_hit == 10u && tg->life_frames && tg->age_frames >= 10u &&
                tg->age_frames < tg->life_frames && hypotf(tg->x - p->x, tg->y - p->y) <= 28.0f) {
                tg->life_frames = 0u;
            }
        }
        for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
            NtGameProjectile *other;
            if (j == i || !game->projectile_used[j]) continue;
            other = &game->projectile_storage[j];
            if (other->slash || other->area_effect) continue;
            if (!other->hostile && !other->grenade && other->special_kind != 7u) continue;
            if (other->hostile == 16u || other->hostile == 7u || other->hostile == 18u ||
                other->hostile == 26u) continue; /* ScrapBossMissile is an enemy: hit, never deflected */
            if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                if (other->special_kind == 7u) {
                    /* Flame/Create_0.gml:2 (typ=2) + Slash/Collision_projectile.gml:4: Slash destroys Flame! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (p->special_kind == 13u) {
                    /* Slash/Collision_projectile.gml:4-6: Shank/EnergyShank destroys ALL projectiles (no deflect)! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->grenade || other->hostile == 19u ||
                    other->hostile == 17u || other->hostile == 25u) {
                    other->vx = cosf(ref_rad) * 12.0f;
                    other->vy = -sinf(ref_rad) * 12.0f;
                    other->friction = 0.1f;
                    if (other->hostile == 19u) {
                        other->visual_kind = 19u;
                        other->hostile = 0u;
                        other->lifetime_ticks = 60u;
                    } else if (other->hostile == 17u || other->hostile == 25u) {
                        other->visual_kind = 17u;
                        other->hostile = 0u;
                        other->damage = 20.0f;
                    }
                    other->age_frames = 0u;
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->hostile == 12u || other->hostile == 23u || other->hostile == 24u) {
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = other->x; ex->y = other->y;
                        ex->life_frames = 23u; ex->bullet_hit = other->hostile == 23u ? 11u : 3u;
                    }
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == 21u) {
                    if (!game->debug_map_active)
                        (void)nt_game_spawn_enemy_drop(game, "Guardian",
                            other->x, other->y, nt_rng_next(&game->rng));
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == 4u || other->hostile == 29u || other->hostile == 6u ||
                    other->hostile == 14u || other->hostile == 32u || other->hostile == 15u || other->hostile == 22u) {
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else {
                    const float rspd = fmaxf(5.0f, hypotf(other->vx, other->vy) * 1.2f);
                    other->vx = cosf(ref_rad) * rspd;
                    other->vy = -sinf(ref_rad) * rspd;
                    other->visual_kind = other->hostile;
                    other->hostile = 0u;
                    other->damage = other->damage > 0.0f ? other->damage * 2.0f : 6.0f;
                    spawn_weapon_fx(game, 21u, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                }
            }
        }
    }
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtHandle handle;
        NtGameProjectile *p;
        float nx = 0.0f, ny = 0.0f, old_speed = 0.0f, new_speed = 0.0f, distance = 0.0f;
        const float *extent = NULL;
        unsigned sample = 0u, samples = 0u;
        if (!game->projectile_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->projectile_generations[i];
        p = (NtGameProjectile *)nt_pool_get(&game->projectile_pool, handle);
        if (!p) continue;
        shot.game = game; shot.p = p; shot.i = i;
        if (p->area_effect) {
            if (!update_area_effect(game, p))
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        if (p->stuck) {
            /* Bolt/Collision_Wall.gml:11-12 + Alarm_1.gml:2: 1 tick of wall-stick damage, then 30-tick dwell. */
            if (p->age_frames == 0u && !p->hostile) {
                (void)projectile_hit_enemy(game, p);
            }
            if (++p->age_frames >= 30u)
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        p->age_frames++;
        if (shot_special_kind(&shot)) continue;
        if (p->bolt && !p->hostile && !p->stuck) {
            /* Bolt/Step_2.gml:2 + scrBoltTrail.gml:17-20: BoltTrail along flight segment. */
            spawn_weapon_fx(game, 17u, p->x, p->y, 0.0f, 0.0f,
                atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 8u);
        }
        if (shot_plasma(&shot)) continue;
        if (shot_hostile19(&shot)) continue;
        if (shot_expire(&shot)) continue;
        if (p->hostile == 11u && p->age_frames == 4u) {
            /* PopoPlasma/Other_7.gml:4: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed = 7! */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f) {
                p->vx = (p->vx / spd) * 7.0f;
                p->vy = (p->vy / spd) * 7.0f;
            }
        }
        if (p->hostile == 12u || p->hostile == 24u) {
            /* JockRocket/Create_0.gml:12 (maxspeed=5) accelerates while flying. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 5.0f) {
                const float ns = spd + 0.3f > 5.0f ? 5.0f : spd + 0.3f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (shot_hostile26(&shot)) continue;
        if (shot_hostile28(&shot)) continue;
        if (p->hostile == 23u && p->age_frames >= 5u) {
            /* IDPDRocket/Step_0.gml:4-6: after alarm[1]=5, accelerates +1/tick up to speed 12. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 12.0f) {
                const float ns = spd + 1.0f > 12.0f ? 12.0f : spd + 1.0f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (shot_slash(&shot)) continue;
        if (shot_hostile8(&shot)) continue;
        if (shot_hostile20(&shot)) continue;
        /* sprBigGuardianBulletSpawn (12 ticks) / sprGuardianBulletSpawn (10): x -= hspeed. */
        if ((p->hostile == 21u && p->age_frames <= 12u) || (p->hostile == 32u && p->age_frames <= 10u)) {
            p->x -= p->vx;
            p->y -= p->vy;
        }
        if (shot_hostile21(&shot)) continue;
        if (shot_hostile31(&shot)) continue;
        /* Flare is a Grenade with alarm[0]=30 (Flare/Create_0.gml); it bursts into flames. A special
           grenade whose fuse runs out ends in its own Destroy_0 (gas, clusters, green blasts), the
           same as on impact; the ultra one's fuse is 90. */
        if (!p->hostile && ((p->special_kind == 8u && p->weapon_id == 52u && p->age_frames >= 30u) ||
                (p->grenade && p->special_kind && p->age_frames >= (p->special_kind == 28u ? 90u : 60u)))) {
            const NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            trigger_projectile_destroy_fx(game, &snap);
            continue;
        }
        if (p->grenade && p->age_frames >= 60u && !p->special_kind) {
            activate_area_effect(p, false); /* Grenade/Alarm_0 + Destroy; Explosion source data. */
            continue;
        }
        shot.extent = extent;
        {
            const bool gone = shot_scope(&shot);
            extent = shot.extent;
            if (gone) continue;
        }
        nx = p->x + p->vx; ny = p->y + p->vy;
        distance = sqrtf(p->vx * p->vx + p->vy * p->vy);
        samples = (unsigned)ceilf(distance);
        shot.nx = nx;
        shot.ny = ny;
        shot.old_speed = old_speed;
        shot.new_speed = new_speed;
        shot.extent = extent;
        shot.sample = sample;
        shot.samples = samples;
        {
            const bool gone = shot_step(&shot);
            old_speed = shot.old_speed;
            new_speed = shot.new_speed;
            sample = shot.sample;
            samples = shot.samples;
            if (gone) continue;
        }
        shot.distance = distance;
        if (shot_hit_target(&shot)) continue;
        if (shot_flak(&shot)) continue;
        if (shot_bounce_out(&shot)) continue;
    }
    game->ai_ref_valid = 0u; /* the hostile-shot target pick above only lasts for this pass */
}
