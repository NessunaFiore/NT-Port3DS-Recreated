/* A projectile in flight as an object: NtShot holds one iteration of the update, and each behaviour
   (special kinds, hostile kinds, slash, hits, bouncing...) is a method. A method returns true when the
   projectile is finished for this tick.
   Part of projectiles.inc: it is included from there and is not compiled on its own. */

typedef struct NtShot {
    NtGame *game;
    NtGameProjectile *p;
    size_t i;
    float nx;
    float ny;
    float old_speed;
    float new_speed;
    float distance;
    const float *extent;
    unsigned sample;
    unsigned samples;
} NtShot;

static bool shot_special_kind(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->special_kind == 16u) {
        /* objects/Nuke/Step_0.gml:5-17: guided steering via live aim (Touch / C-Stick / CPP). */
        const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
        float spd;
        p->vx += cosf(aim_rad) * 0.5f;
        p->vy -= sinf(aim_rad) * 0.5f;
        spd = hypotf(p->vx, p->vy);
        if (spd > 0.01f) {
            p->vx += (p->vx / spd) * 0.5f;
            p->vy += (p->vy / spd) * 0.5f;
        }
        spd = hypotf(p->vx, p->vy);
        if (spd > 5.0f) {
            p->vx = (p->vx / spd) * 5.0f;
            p->vy = (p->vy / spd) * 5.0f;
        }
        if (spd > 0.01f) { /* Nuke/Step_0.gml:5-9 */
            spawn_weapon_fx(game, 16u, p->x - (p->vx / spd) * 6.0f,
                p->y - (p->vy / spd) * 6.0f, 0.0f, 0.0f, 0.0f, 10u);
        }
    } else if (p->special_kind == 1u) {
        /* Rocket: accelerates +1/tick up to 12 px/tick (Rocket/Step_0.gml). */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.0f && spd < 12.0f) {
            const float ns = spd + 1.0f > 12.0f ? 12.0f : spd + 1.0f;
            p->vx *= ns / spd;
            p->vy *= ns / spd;
        }
        spawn_weapon_fx(game, 16u, p->x, p->y, 0.0f, 0.0f, 0.0f, 10u); /* Rocket/Step_0.gml:6 */
    } else if (p->special_kind == 5u && !p->hostile) {
        /* Seeker (Seeker/Create_0.gml:4, Step_0.gml:4-18): steers ONLY toward enemies with clear LOS! */
        size_t ei;
        float best_d2 = 160.0f * 160.0f;
        float best_x = 0.0f, best_y = 0.0f;
        bool found = false;
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *en = &game->enemy_storage[ei];
            const NtEntity *te;
            float dx, dy, d2;
            if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
            if (d2 >= best_d2) continue;
            if (enemy_line_blocked(game, p->x, p->y, te->x, te->y)) continue; /* scrTargetIsVisible */
            best_d2 = d2; best_x = te->x; best_y = te->y; found = true;
        }
        if (found) {
            const float boost = nt_game_has_mutation(game, NT_MUT_BOLT_MARROW) ? 1.0f : 0.0f;
            const float accel = 1.0f + boost;
            const float max_spd = 6.0f + boost;
            const float tgt_ang = atan2f(-(best_y - p->y), best_x - p->x);
            float nspd;
            p->vx += cosf(tgt_ang) * accel;
            p->vy -= sinf(tgt_ang) * accel;
            nspd = hypotf(p->vx, p->vy);
            if (nspd > max_spd && nspd > 0.001f) {
                p->vx *= max_spd / nspd;
                p->vy *= max_spd / nspd;
            }
            p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
        }
    } else if (p->bolt && !p->stuck && !p->hostile && nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
        /* Bolt Marrow (Bolt/Step_0.gml:1-12, Bolt/Create_0.gml:7, Splinter/Create_0.gml:10,
           HeavyBolt/Create_0.gml:2): NEVER rotates (vx,vy)! Only snaps position when < 24 px
           (16 px for HeavyBolt) of nearest live enemy, preserving exact flight direction & angle! */
        size_t ei;
        const float marrow_dist = (p->damage >= 40.0f) ? 16.0f : 24.0f;
        float best_d2 = marrow_dist * marrow_dist;
        float best_x = 0.0f, best_y = 0.0f;
        bool found = false;
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *en = &game->enemy_storage[ei];
            const NtEntity *te;
            float dx, dy, d2;
            if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
            if (d2 < best_d2) { best_d2 = d2; best_x = te->x; best_y = te->y; found = true; }
        }
        if (found) {
            p->x = best_x - p->vx;
            p->y = best_y - p->vy;
        }
    } else if (p->special_kind == 27u && !p->hostile && hypotf(p->vx, p->vy) < 5.0f) {
        release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME); /* FlameShell/Step_0.gml:6 */
        return true;
    } else if (p->special_kind == 6u && !p->hostile) {
        spawn_weapon_fx(game, 55u, p->x, p->y, 0.0f, 0.0f, 0.0f, 8u); /* Disc/Step_0.gml:4 */
        /* Disc (Disc/Step_0.gml:8-15): with Bolt Marrow, nudges 1 px/tick toward enemy within 32 px. */
        if (nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
            size_t ei;
            float best_d2 = 32.0f * 32.0f;
            float best_x = 0.0f, best_y = 0.0f;
            bool found = false;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                const NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *te;
                float dx, dy, d2;
                if (!game->enemy_used[ei] || !en->active || en->dead || en->is_prop) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (!te || te->state != NT_ENTITY_ALIVE) continue;
                dx = te->x - p->x; dy = te->y - p->y; d2 = dx * dx + dy * dy;
                if (d2 < best_d2) { best_d2 = d2; best_x = te->x; best_y = te->y; found = true; }
            }
            if (found && best_d2 > 0.01f) {
                const float d = sqrtf(best_d2);
                p->x += (best_x - p->x) / d;
                p->y += (best_y - p->y) / d;
            }
        }
        /* Disc (Disc/Collision_Player.gml): can damage player after leaving hands! */
        if (p->age_frames >= 12u) {
            if (!game->debug_map_active && hazard_hurt(game, p->x, p->y, 10.0f, 4.0f,
                    atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 0u, "Disc")) {
                const NtEntity *pl = nt_game_player(game);
                if (pl && pl->hp <= 0) game->events.flags |= NT_EV_DISC_DEATH;
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                return true;
            }
        }
    } else if (p->special_kind == 7u) {
        /* Flame: slows down by friction 0.25 and flickers out. */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.25f) {
            p->vx *= (spd - 0.25f) / spd;
            p->vy *= (spd - 0.25f) / spd;
        }
    } else if (p->special_kind == 8u && p->weapon_id == 52u && !p->hostile && p->age_frames >= 6u) {
        /* Flare/Alarm_1 + Step_0: friction 0.3, and a slow Flame left behind every tick. */
        const float spd = hypotf(p->vx, p->vy);
        const float dir = atan2f(-p->vy, p->vx) + rng_range(&game->rng, -10.0f, 10.0f) * NT_PI / 180.0f;
        const float fs = rng_range(&game->rng, 0.0f, 1.0f);
        NtGameProjectile *cf = NULL;
        const NtHandle fh = nt_pool_alloc(&game->projectile_pool, (void **)&cf);
        if (fh.index != UINT16_MAX && cf) {
            game->projectile_generations[fh.index] = fh.generation;
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = 7u; cf->lifetime_ticks = 24u; cf->x = p->x; cf->y = p->y;
            cf->vx = cosf(dir) * fs; cf->vy = -sinf(dir) * fs;
        }
        if (spd > 0.3f) { p->vx *= (spd - 0.3f) / spd; p->vy *= (spd - 0.3f) / spd; }
        else { p->vx *= 0.001f; p->vy *= 0.001f; }
    } else if (p->special_kind == 10u && !p->hostile) {
        /* LightningBall/Step_0.gml: friction 0.025, jitter and random bolts. */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.025f) {
            p->vx *= (spd - 0.025f) / spd;
            p->vy *= (spd - 0.025f) / spd;
        }
        p->x += rng_range(&game->rng, -1.0f, 1.0f);
        p->y += rng_range(&game->rng, -1.0f, 1.0f);
        if (nt_rng_bounded(&game->rng, 4u) == 0u) {
            static const uint8_t mul[6] = {1u, 1u, 1u, 1u, 2u, 3u};
            spawn_lightning(game, p->x, p->y, rng_range(&game->rng, 0.0f, 360.0f),
                5u * mul[nt_rng_bounded(&game->rng, 6u)]);
        }
    } else if (p->special_kind == 11u && !p->hostile) {
        /* Devastator/Step_0.gml:1-5: PlasmaImpact(x+orandom(16), y+orandom(16)) + jitter */
        nt_game_spawn_explosion_typed(game,
            p->x + rng_range(&game->rng, -16.0f, 16.0f),
            p->y + rng_range(&game->rng, -16.0f, 16.0f), NT_EXPLO_PLASMA);
        p->x += rng_range(&game->rng, -1.0f, 1.0f);
        p->y += rng_range(&game->rng, -1.0f, 1.0f);
    }
    return false;
}

static bool shot_plasma(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    if (p->plasma && !p->hostile) {
        /* PlasmaBall/Other_7.gml:1-3: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed jumps 2 -> 7! */
        if (p->age_frames == 4u) {
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f) {
                p->vx = (p->vx / spd) * 7.0f;
                p->vy = (p->vy / spd) * 7.0f;
            }
        }
        /* PlasmaBall/Step_0.gml:10-11: PlasmaTrail every ~2 ticks. */
        if ((p->age_frames & 1u) == 0u) {
            spawn_weapon_fx(game, 18u,
                p->x + rng_range(&game->rng, -4.0f, 4.0f),
                p->y + rng_range(&game->rng, -4.0f, 4.0f),
                0.0f, 0.0f, 0.0f, 10u);
        }
    }
    return false;
}

static bool shot_hostile19(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 19u || p->visual_kind == 19u) {
        /* PopoNade (hostile OR melee-batted by player!): slows down after 10 ticks and explodes on fuse. */
        if (p->age_frames >= 10u) {
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.3f) { p->vx *= (spd - 0.3f) / spd; p->vy *= (spd - 0.3f) / spd; }
            else p->vx = p->vy = 0.0f;
        }
        if (p->age_frames >= p->lifetime_ticks) {
            /* PopoNade/Destroy_0.gml:1 -> PopoExplosion (blue, 8 dmg; batted damages ALL enemies including IDPD!). */
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            const bool player_batted = (p->hostile == 0u);
            size_t ei;
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = p->x; ex->y = p->y;
                ex->life_frames = 22u;
                ex->bullet_hit = 11u; /* PopoExplosion */
            }
            { /* PopoExplosion/Create_0.gml: a ring of 20 dust and 10 puffs of smoke */
                unsigned k;
                for (k = 0u; k < 30u; ++k) {
                    NtGameShell *fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    const bool ring = k < 20u;
                    const float deg = ring ? (float)k * 18.0f : (float)k * 137.0f;
                    const float spd = ring ? 6.0f : 1.0f + (float)(k % 3u);
                    if (!fx) break;
                    memset(fx, 0, sizeof(*fx));
                    fx->x = p->x; fx->y = p->y;
                    fx->vx = cosf(deg * NT_PI / 180.0f) * spd;
                    fx->vy = -sinf(deg * NT_PI / 180.0f) * spd;
                    fx->life_frames = 12u;
                    fx->bullet_hit = ring ? 19u : 16u; /* Dust : Smoke */
                }
            }
            /* PopoExplosion/Collision_Wall.gml: IDPD grenades destroy terrain (Explosion/Create_0.gml:36: no Scorch)! */
            clear_walls_radius(game, p->x, p->y, 28.0f, false);
            if (!game->debug_map_active)
                (void)hazard_hurt(game, p->x, p->y, 32.0f, 8.0f, NAN, 0u, "PopoExplosion");
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
                if (!player_batted && is_idpd_enemy(en->source->name)) continue; /* Unbatted: IDPD immune! */
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 36.0f)
                    (void)nt_game_damage_enemy(game, en->entity, player_batted ? 16.0f : 8.0f, 6.0f,
                        atan2f(-(ee->y - p->y), ee->x - p->x) * 180.0f / NT_PI);
            }
            for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
                const NtGameBoss *bs = &game->boss_storage[ei];
                if (!game->boss_used[ei] || !bs->active || bs->dead || bs->z < -24.0f) continue;
                if (boss_point_in_hitbox(bs, p->x, p->y, 36.0f))
                    (void)nt_game_damage_boss(game, ei, player_batted ? 16.0f : 8.0f);
            }
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_expire(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->lifetime_ticks && p->age_frames >= p->lifetime_ticks) {
        NtGameProjectile snap = *p;
        /* BloodSlash/Other_7.gml:2: missing with Blood Hammer costs 1 HP! */
        if (snap.special_kind == 14u && !nt_projectile_hit_any(&snap) && !snap.hostile) {
            game->damage_source = "BloodHammer";
            (void)nt_game_damage_player(game, 1.0f, 0.0f);
        }
        release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
        if (!snap.hostile && (snap.special_kind == 10u || snap.special_kind == 19u ||
            snap.special_kind == 20u || snap.special_kind == 12u || snap.special_kind == 18u ||
            snap.special_kind == 3u || snap.special_kind == 2u || snap.special_kind == 22u)) {
            trigger_projectile_destroy_fx(game, &snap);
        }
        return true;
    }
    return false;
}

static bool shot_hostile26(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 26u) {
        /* ScrapBossMissile: Other_10, Alarm_0 (loops), Collision_Wall, Destroy_0. */
        const NtEntity *pl_m = nt_game_player(game);
        const bool hurt = p->lifetime_ticks && p->lifetime_ticks > p->age_frames + 45u;
        float spd;
        if (pl_m && !hurt) {
            const float mdir = atan2f(-(pl_m->y - p->y), pl_m->x - p->x);
            p->vx += cosf(mdir) * 0.1f;
            p->vy -= sinf(mdir) * 0.1f;
        }
        spd = hypotf(p->vx, p->vy);
        if (spd > 0.01f) { p->vx = (p->vx / spd) * 2.0f; p->vy = (p->vy / spd) * 2.0f; }
        /* sprScrapBossMissileIdle mask: x -8..7, y -4..3 (not the player's mask). */
        if (projectile_wall_at(game, p->x + p->vx, p->y, nt_bigdog_missile_extent)) {
            p->vx = -p->vx; p->knockback -= 3.0f;
            p->lifetime_ticks = (uint16_t)(p->age_frames + 50u);
        }
        if (projectile_wall_at(game, p->x, p->y + p->vy, nt_bigdog_missile_extent)) {
            p->vy = -p->vy; p->knockback -= 3.0f;
            p->lifetime_ticks = (uint16_t)(p->age_frames + 50u);
        }
        p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
        if (nt_rng_bounded(&game->rng, 4u) == 0u) {
            NtGameShell *smoke = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (smoke) {
                memset(smoke, 0, sizeof(*smoke));
                smoke->x = p->x; smoke->y = p->y;
                smoke->life_frames = 12u;
                smoke->bullet_hit = 19u;
            }
        }
        if (game->want_boss_loops > 0u) {
            const unsigned period = game->want_boss_loops < 11u ? 12u - game->want_boss_loops : 1u;
            if (p->age_frames % period == 0u)
                (void)queue_hostile_projectile(game, p->x, p->y, p->angle_degrees, 4.0f, 3.0f, 3u);
        }
        if (p->knockback <= 0.0f || (p->lifetime_ticks && p->age_frames + 1u >= p->lifetime_ticks)) {
            const float mx = p->x, my = p->y;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
            (void)nt_game_spawn_enemy_drop(game, "Bandit", mx, my, nt_rng_next(&game->rng));
            return true;
        }
    }
    return false;
}

static bool shot_hostile28(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 28u) { /* MomProjectile: gas trail, 25 clouds when it dies */
        const bool hit = !game->debug_map_active && hazard_hurt(game, p->x + p->vx, p->y + p->vy, 14.0f, 5.0f,
            atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 0u, "FrogQueen");
        spawn_toxic_gas(game, p->x + rng_range(&game->rng, -2.0f, 2.0f), p->y, 1u);
        if (hit || blocked(game, p->x + p->vx, p->y + p->vy)) {
            const float mx = p->x, my = p->y;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            clear_walls_box(game, mx, my, 32.0f);
            spawn_toxic_gas(game, mx, my, 25u);
            return true;
        }
    }
    return false;
}

static bool shot_slash(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->slash) {
        /* Slash/Create_0.gml:6 friction = 0.1; Slash/Collision_projectile deflects bullets. */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.1f) {
            p->vx *= (spd - 0.1f) / spd;
            p->vy *= (spd - 0.1f) / spd;
        } else {
            p->vx = p->vy = 0.0f;
        }
        if (!p->hostile) {
            /* objects/Slash/Collision_projectile.gml:1-25:
               typ==0 (laser/slash/area_effect) -> unaffected;
               typ==2 (FiredMaggot=6, CarThrow=17) -> destroyed;
               Grenade (even player's own!) -> batted forward at speed 12;
               typ==1 (other hostile bullets/orbs/rockets/flak/nades) -> deflected keeping exact sprite! */
            size_t j;
            for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
                NtGameProjectile *other;
                if (j == i || !game->projectile_used[j]) continue;
                other = &game->projectile_storage[j];
                if (other->slash || other->area_effect) continue;
                if (!other->hostile && !other->grenade) continue;
                if (other->hostile == 16u || other->hostile == 7u || other->hostile == 18u ||
                other->hostile == 26u) continue; /* ScrapBossMissile is an enemy: hit, never deflected */
                if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                    const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                    if (other->grenade || other->hostile == 19u ||
                        other->hostile == 17u || other->hostile == 25u) {
                        /* Slash/Collision_projectile.gml: Grenade, PopoNade & CarThrow batted at speed 12! */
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
                        /* JockRocket/Create_0.gml:7 & IDPDRocket/Create_0.gml:6 typ=2 -> destroyed & explodes on melee! */
                        NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                        if (ex) {
                            memset(ex, 0, sizeof(*ex));
                            ex->x = other->x; ex->y = other->y;
                            ex->life_frames = 23u; ex->bullet_hit = other->hostile == 23u ? 11u : 3u;
                        }
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else if (other->hostile == 21u) {
                        /* BigGuardianBullet: destroyed by melee before splitting + 50% scrDrop(50,0)! */
                        if (!game->debug_map_active)
                            (void)nt_game_spawn_enemy_drop(game, "Guardian",
                                other->x, other->y, nt_rng_next(&game->rng));
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else if (other->hostile == 4u || other->hostile == 29u || other->hostile == 6u ||
                        other->hostile == 14u || other->hostile == 32u || other->hostile == 15u || other->hostile == 22u) {
                        /* typ=2 destructibles: EnemyBullet2 (green), FiredMaggot, GuardianBullet, ExploGuardianBullet, TrapFire. */
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else {
                        /* typ=1 deflectables: keep exact original sprite (visual_kind)! */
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
    }
    return false;
}

static bool shot_hostile8(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 8u || p->visual_kind == 8u) {
        /* EnemyBullet3/Create_0.gml:4: friction = 0.6; fades out when slow! */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.6f) {
            p->vx *= (spd - 0.6f) / spd;
            p->vy *= (spd - 0.6f) / spd;
        } else {
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
        if (spd < 1.5f) {
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_hostile20(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 20u) {
        /* EnemyFlak (BuffGator): friction 0.4; bursts into 16 EnemyBullet3 when slow! */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.4f) { p->vx *= (spd - 0.4f) / spd; p->vy *= (spd - 0.4f) / spd; }
        else {
            unsigned s;
            for (s = 0; s < 16u; ++s)
                (void)queue_hostile_projectile(game, p->x, p->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_hostile21(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 21u) { /* friction 0.1 after the spawn anim; dies when it stops */
        if (p->age_frames > 12u) {
            const float s = hypotf(p->vx, p->vy);
            if (s <= 0.1f) {
                big_guardian_burst(game, p->x, p->y);
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                return true;
            }
            p->vx *= (s - 0.1f) / s;
            p->vy *= (s - 0.1f) / s;
        }
    }
    return false;
}

static bool shot_hostile31(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == 31u) { /* Throne2Ball/Step_0; wallbounce = timeout, angle_degrees = aim */
        const float s = hypotf(p->vx, p->vy);
        if (s > 0.25f) {
            p->vx *= (s - 0.25f) / s;
            p->vy *= (s - 0.25f) / s;
            if (blocked(game, p->x + p->vx, p->y + p->vy)) p->vx = p->vy = 0.0f;
        } else {
            const NtEntity *pl31 = nt_game_player(game);
            p->vx = p->vy = 0.0f;
            p->wallbounce += 1.0f;
            if (p->wallbounce > 40.0f + 10.0f * (float)game->want_boss_loops) {
                clear_walls_box(game, p->x, p->y, 32.0f); /* Throne2Ball/Destroy_0: PortalClear */
                nt_game_add_screenshake(game, 5.0f);
                (void)nt_game_spawn_enemy_drop(game, "Bandit", p->x, p->y, nt_rng_next(&game->rng));
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                return true;
            }
            if (p->wallbounce > 15.0f) {
                if (p->wallbounce < 17.0f) emit_sfx(game, NT_SND_sndNothing2Beam, NT_SFX_PLAY);
                (void)queue_hostile_projectile(game, p->x, p->y, p->knockback, 10.0f, 2.0f, 29u);
            } else if (pl31) {
                p->knockback = atan2f(-(pl31->y - p->y), pl31->x - p->x) * 180.0f / NT_PI +
                    rng_range(&game->rng, -30.0f, 30.0f);
                spawn_beam_charge_particle(game, p->x, p->y);
            }
        }
    }
    return false;
}

static bool shot_scope(NtShot *self)
{
    NtGameProjectile *p = self->p;
    const float *extent = self->extent;
    {
        /* objects/TrapFire/TrapFire.yy:44 + EnemyBullet1: mskEnemyBullet1 is symmetric (3,2,3,2),
           NOT horizontal Bullet1 (7,8,3,2) which clipped TrapFire Left/Right into Trap's own 16x16 Wall! */
        static const float enemy_bullet_mask[4] = { 3.0f, 2.0f, 3.0f, 2.0f };
        extent = p->hostile ? enemy_bullet_mask :
            (p->bolt ? nt_special_projectile_mask_extents[0] :
            (p->grenade ? nt_special_projectile_mask_extents[1] :
            (p->plasma ? nt_special_projectile_mask_extents[2] :
                nt_bullet_mask_extents[p->bouncing ? 1 : 0])));
    }
    {
        /* GML turns the mask with image_angle: without this a vertical shot keeps its
           16 px length sideways and hits the walls of a narrow hallway. Quarter turns only. */
        static float turned[4]; /* {left, right, top, bottom}, rebuilt for every shot */
        const float l = extent[0], r = extent[1], t = extent[2], b = extent[3];
        if (fabsf(p->vy) > fabsf(p->vx)) {
            if (p->vy > 0.0f) { turned[0] = b; turned[1] = t; turned[2] = l; turned[3] = r; }
            else { turned[0] = t; turned[1] = b; turned[2] = r; turned[3] = l; }
            extent = turned;
        } else if (p->vx < 0.0f) {
            turned[0] = r; turned[1] = l; turned[2] = t; turned[3] = b;
            extent = turned;
        }
    }
    self->extent = extent;
    return false;
}

/* Slug / HyperSlug / HeavySlug (sprSlugBullet, sprHeavySlug). They are not flagged `bouncing`
   because their damage rules differ from the shells, but they rub, bounce and fade like them. */
static bool projectile_is_slug(const NtGameProjectile *p)
{
    return !p->hostile && (p->proj_sprite_id == 7u || p->proj_sprite_id == 8u);
}

static bool shot_step(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    float nx = self->nx;
    float ny = self->ny;
    float old_speed = self->old_speed;
    float new_speed = self->new_speed;
    const float *extent = self->extent;
    unsigned sample = self->sample;
    unsigned samples = self->samples;
    if (!samples) samples = 1u;
        /* Slug/HeavySlug/HyperSlug Collision_Wall: move_bounce_solid, like the shells. */
        if (p->bouncing || p->grenade || projectile_is_slug(p)) {
        bool hit_x = false, hit_y = false;
        for (sample = 1; sample <= samples; ++sample) {
            const float t = (float)sample / (float)samples;
            if (!(game->debug_map_active == 1u && !p->hostile) &&
                projectile_wall_at(game, p->x + p->vx * t, p->y, extent)) { hit_x = true; break; }
        }
        for (sample = 1; sample <= samples; ++sample) {
            const float t = (float)sample / (float)samples;
            const float sx = hit_x ? p->x : nx;
            if (!(game->debug_map_active == 1u && !p->hostile) &&
                projectile_wall_at(game, sx, p->y + p->vy * t, extent)) { hit_y = true; break; }
        }
        /* A corner met diagonally: neither axis alone touches it, but the destination is inside. */
        if (!hit_x && !hit_y && !(game->debug_map_active == 1u && !p->hostile) &&
            projectile_wall_at(game, nx, ny, extent)) hit_x = hit_y = true;
        if (!hit_x && !hit_y) { p->x = nx; p->y = ny; }
        else {
            if (hit_x) p->vx = -p->vx; else p->x = nx;
            if (hit_y) p->vy = -p->vy; else p->y = ny;
            old_speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
            new_speed = p->bouncer ? old_speed :
                (p->grenade ? old_speed * 0.6f : old_speed * 0.8f + p->wallbounce);
            {
                /* Slug/Collision_Wall.gml caps at 18 and loses wallbounce by 0.9; the rest 16 and 0.95. */
                const bool slug = projectile_is_slug(p) && p->proj_sprite_id == 7u && p->damage < 24.0f;
                const float cap = slug ? 18.0f : 16.0f;
                if (new_speed > cap) new_speed = cap;
                if (!p->grenade && !p->bouncer) p->wallbounce *= slug ? 0.9f : 0.95f;
            }
            if (old_speed > 0.0f) {
                p->vx *= new_speed / old_speed;
                p->vy *= new_speed / old_speed;
            }
            /* Bullet2/Collision_Wall.gml:53 & Grenade/Collision_Wall.gml:20: Dust on wall bounce! */
            spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
        }
    } else {
        bool wall = false;
        if (p->slash) {
            /* Slash/Collision_Wall.gml: it is pushed back, never stopped or destroyed. */
            if (!(game->debug_map_active == 1u && !p->hostile) &&
                projectile_wall_at(game, nx, ny, extent)) {
                const float spd = hypotf(p->vx, p->vy);
                if (spd > 2.0f) { p->x += p->vx / spd * 3.0f; p->y += p->vy / spd * 3.0f; }
                if (!p->walled && p->special_kind != 13u) {
                    p->walled = 1u;
                    if (p->special_kind == 21u && !p->hostile)
                        clear_walls_radius(game, nx, ny, 20.0f, false);
                    spawn_weapon_fx(game, 20u, nx, ny, 0.0f, 0.0f, p->angle_degrees, 10u);
                    emit_sfx(game, NT_SND_sndMeleeWall, NT_SFX_PLAY);
                }
            } else { p->x = nx; p->y = ny; }
        } else
        for (sample = 1; sample <= samples; ++sample) {
            const float t = (float)sample / (float)samples;
            if (!(game->debug_map_active == 1u && !p->hostile) && projectile_blocked(game, p,
                p->x + p->vx * t, p->y + p->vy * t, extent)) { wall = true; break; }
        }
        if (wall) {
            const float contact = (float)(sample > 0u ? sample - 1u : 0u) /
                (float)samples;
            p->x += p->vx * contact;
            p->y += p->vy * contact;
            if (p->bolt && p->wallbreak && !p->hostile) {
                /* UltraBolt/Collision_Wall.gml: breaks the wall ahead and flies on. */
                const float t = (float)sample / (float)samples;
                const float hx = p->x - p->vx * contact + p->vx * t, hy = p->y - p->vy * contact + p->vy * t;
                /* Break under every point of the bolt mask that is in a wall. The game's walls are
                   16 px cells broken by centre distance: 12 px always reaches the touched one. */
                float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
                static const float thin[4] = {1.0f, 0.0f, 1.0f, 0.0f};
                const unsigned n = bolt_mask_points(hx, hy, bolt_angle(p), false, px, py);
                unsigned k;
                for (k = 0u; k < n; ++k)
                    if (projectile_wall_at(game, px[k], py[k], thin)) clear_walls_box(game, px[k], py[k], 12.0f);
                if (!projectile_blocked(game, p, hx, hy, extent)) {
                    --p->wallbreak;
                    p->x = hx; p->y = hy;
                    { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
                }
            }
            if (p->bolt) {
                /* Bolt/Collision_Wall.gml:8-12: Dust, speed=0, keep impact angle_degrees, alarm[0]=30, alarm[1]=1. */
                if (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f)
                    p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
                p->vx = p->vy = 0.0f;
                p->stuck = 1u;
                p->age_frames = 0u;
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            if (p->plasma) {
                if (p->special_kind == 17u || p->special_kind == 9u) {
                    NtGameProjectile snap = *p;
                    release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                    trigger_projectile_destroy_fx(game, &snap);
                    { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
                }
                p->visual_scale -= 0.1f; /* PlasmaBall/Collision_Wall.gml */
                if (p->visual_scale <= 0.5f) {
                    activate_area_effect(p, true); /* PlasmaBall/Destroy -> PlasmaImpact. */
                    { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
                }
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            if (p->hostile == 6u) {
                (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                    game->rng.state ^ p->age_frames);
            } else if (p->hostile == 20u) {
                unsigned s;
                for (s = 0; s < 16u; ++s)
                    (void)queue_hostile_projectile(game, p->x, p->y,
                        rng_range(&game->rng, 0.0f, 360.0f),
                        rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
            } else if (p->hostile == 21u) {
                big_guardian_burst(game, p->x, p->y);
            } else if (p->hostile == 12u || p->hostile == 17u || p->hostile == 23u ||
                p->hostile == 24u || p->hostile == 25u) {
                /* JockRocket (12), CarThrow (17), IDPDRocket (23): explode & destroy terrain! */
                NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (ex) {
                    memset(ex, 0, sizeof(*ex));
                    ex->x = p->x; ex->y = p->y;
                    ex->life_frames = 23u;
                    ex->bullet_hit = p->hostile == 23u ? 11u : 3u;
                }
                clear_walls_radius(game, p->x, p->y, 28.0f, p->hostile != 23u);
                if (p->hostile == 17u || p->hostile == 25u)
                    spawn_ground_flames(game, p->x, p->y, 6u); /* CarThrow/Destroy_0.gml */
            }
            if (p->special_kind == 3u) {
                /* StickyGrenade/Collision_Wall.gml:11: sticks to wall until fuse! */
                p->vx = p->vy = 0.0f;
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            if (p->special_kind == 1u || p->special_kind == 16u || p->special_kind == 2u ||
                p->special_kind == 4u || p->special_kind == 8u || p->special_kind == 12u ||
                p->special_kind == 18u || p->special_kind == 19u || p->special_kind == 20u ||
                p->special_kind == 10u || p->special_kind == 22u) {
                NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                trigger_projectile_destroy_fx(game, &snap);
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            if (p->flak) {
                const float fx = p->x, fy = p->y;
                const uint8_t ft = p->flak;
                release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                spawn_flak_burst(game, fx, fy, ft);
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            if (!p->hostile) spawn_weapon_fx(game, 19u, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
            release_projectile(game, i, PROJECTILE_DESTROY_WALL);
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (!p->slash) { p->x = nx; p->y = ny; }
    }
    self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples;
    return false;
}

static bool shot_hit_target(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    float distance = self->distance;
    if (p->hostile) {
        const NtEntity *player = (ai_ref_at(game, p->x, p->y), nt_game_player(game)); /* the nearest player */
        const float hit_rad = (p->hostile == 17u || p->hostile == 25u) ? 11.0f : ((p->hostile == 12u || p->hostile == 23u || p->hostile == 24u) ? 10.0f : 8.0f);
        const bool use_dummy = (game->debug_map_active && game->debug_dummy_x > 1.0f);
        const float tx = use_dummy ? game->debug_dummy_x : (player ? player->x : 0.0f);
        const float ty = use_dummy ? game->debug_dummy_y : (player ? player->y : 0.0f);
        bool hit_target = false;
        if (use_dummy || player) {
            /* Check both endpoint and midpoint along step so fast projectiles (CarThrow spd 12) never tunnel. */
            const float mx = p->x - p->vx * 0.5f;
            const float my = p->y - p->vy * 0.5f;
            hit_target = (hypotf(tx - p->x, ty - p->y) <= hit_rad) ||
                         (hypotf(tx - mx, ty - my) <= hit_rad);
        }
        /* Co-op: the shield that counts is the one of the player this shot is about to hit. */
        const bool hits_partner = game->active_player_count > 1u && !game->partner_in_turn &&
            player == nt_entity_get_const(&game->entities, game->partner.player);
        if (hit_target && !use_dummy && (hits_partner ? game->partner.state : game->players[0]).shield_active &&
            shield_blocks(game, i))
            return true;
        if (hit_target) {
            if (p->hostile == 6u) {
                (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                    game->rng.state ^ p->age_frames);
            } else if (p->hostile == 12u || p->hostile == 17u || p->hostile == 23u ||
                p->hostile == 24u || p->hostile == 25u) {
                /* CarThrow (17), JockRocket (12), IDPDRocket (23): explode on hit! */
                if (use_dummy) {
                    int k, count = (p->hostile == 17u || p->hostile == 25u) ? 4 : 1;
                    for (k = 0; k < count; ++k) {
                        NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                        if (ex) {
                            memset(ex, 0, sizeof(*ex));
                            ex->x = p->x + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                            ex->y = p->y + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                            ex->life_frames = 23u;
                            ex->bullet_hit = p->hostile == 23u ? 11u : 3u;
                        }
                    }
                } else {
                    nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, p->hostile == 23u ? 2u : 0u);
                    if (p->hostile == 17u || p->hostile == 25u) {
                        int k;
                        for (k = 0; k < 3; ++k) {
                            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                            if (ex) {
                                memset(ex, 0, sizeof(*ex));
                                ex->x = p->x + rng_range(&game->rng, -3.0f, 3.0f);
                                ex->y = p->y + rng_range(&game->rng, -3.0f, 3.0f);
                                ex->life_frames = 23u;
                                ex->bullet_hit = 3u;
                            }
                        }
                    }
                }
                if (p->hostile == 17u || p->hostile == 25u)
                    spawn_ground_flames(game, p->x, p->y, 6u); /* CarThrow/Destroy_0.gml */
            } else if (p->hostile == 19u) {
                NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (ex) {
                    memset(ex, 0, sizeof(*ex));
                    ex->x = p->x; ex->y = p->y;
                    ex->life_frames = 20u;
                    ex->bullet_hit = 11u; /* PopoExplosion */
                }
            } else if (p->hostile == 20u) {
                unsigned s;
                for (s = 0; s < 16u; ++s)
                    (void)queue_hostile_projectile(game, p->x, p->y,
                        rng_range(&game->rng, 0.0f, 360.0f),
                        rng_range(&game->rng, 8.0f, 12.0f), 2.0f, 8u);
            } else if (p->hostile == 21u) {
                big_guardian_burst(game, p->x, p->y);
            } else if (!use_dummy) {
                game->damage_source = p->source;
                (void)nt_game_damage_player(game, p->damage,
                    atan2f(-(ty - p->y), tx - p->x) * 180.0f / NT_PI);
            }
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            return true;
        }
        /* GML team rules: props (team=0) damaged by all; IDPD (team=3) & normal enemies (team=1) damage each other! */
        {
            const bool popo_proj = is_idpd_projectile(p->hostile);
            size_t ei;
            bool hit_other = false;
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *target = &game->enemy_storage[ei];
                NtEntity *te;
                bool can_hit;
                if (!game->enemy_used[ei] || !target->active || target->dead || !target->source) continue;
                can_hit = target->is_prop ||
                    (popo_proj ? !is_idpd_enemy(target->source->name) : is_idpd_enemy(target->source->name));
                if (!can_hit) continue;
                te = nt_entity_get(&game->entities, target->entity);
                if (!te || te->state != NT_ENTITY_ALIVE) continue;
                if (p->x >= te->x - target->mask_left && p->x <= te->x + target->mask_right &&
                    p->y >= te->y - target->mask_top && p->y <= te->y + target->mask_bottom) {
                    (void)nt_game_damage_enemy(game, target->entity, p->damage > 0.0f ? p->damage : 1.0f,
                        p->knockback, atan2f(-p->vy, p->vx) * 180.0f / NT_PI);
                    hit_other = true;
                    break;
                }
            }
            if (hit_other) {
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                return true;
            }
        }
    } else {
        /* Sweep fast player projectiles across midpoint + endpoint so they never tunnel! */
        bool hit_any = false;
        if (distance > 8.0f && !p->slash) {
            const float end_x = p->x, end_y = p->y;
            p->x = end_x - p->vx * 0.5f;
            p->y = end_y - p->vy * 0.5f;
            hit_any = projectile_hit_enemy(game, p);
            if (!hit_any) { p->x = end_x; p->y = end_y; hit_any = projectile_hit_enemy(game, p); }
        } else {
            hit_any = projectile_hit_enemy(game, p);
        }
        if (!hit_any) {
            size_t bi;
            const float prad = p->slash ? 14.0f : (p->plasma ? 8.0f : 3.0f);
            for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
                const NtGameBoss *bs = &game->boss_storage[bi];
                if (!game->boss_used[bi] || !bs->active || bs->dead) continue;
                if (bs->z < -24.0f) continue; /* LilHunterFly airborne: untargetable while high in air */
                /* scr_can_hit(other, true): a slash cannot land while nexthurt is running (6 ticks);
                   BanditBoss/Other_10.gml:8 zeroes nexthurt while it charges. */
                if (p->slash && bs->hurt_ticks && !(bs->boss_id == NT_BOSS_BANDIT && bs->charge != 0)) continue;
                if (boss_point_in_hitbox(bs, p->x, p->y, prad)) {
                    const float dmg = p->plasma ? floorf(p->damage * plasma_scale(game, p) + 0.001f) :
                        p->damage > 0.0f ? p->damage : 3.0f;
                    if (nt_game_damage_boss(game, bi, dmg)) {
                        hit_any = true;
                        if (!p->slash) break;
                    }
                }
            }
        }
        if (!hit_any) {
            /* Shootable ScrapBossMissile (hostile == 26u, 22 HP in knockback): explodes & damages Big Dog! */
            size_t mi;
            for (mi = 0u; mi < NT_GAME_PROJECTILE_CAPACITY; ++mi) {
                NtGameProjectile *mp = &game->projectile_storage[mi];
                if (!game->projectile_used[mi] || mp->hostile != 26u) continue;
                /* scr_can_hit: no slash for 6 ticks after a hit (lifetime = hit tick + 50). */
                if (p->slash && mp->lifetime_ticks > mp->age_frames + 44u) continue;
                if (hypotf(mp->x - p->x, mp->y - p->y) <= (p->slash ? 18.0f : 10.0f)) {
                    const float dmg = p->damage > 0.0f ? p->damage : 3.0f;
                    mp->knockback -= dmg;
                    mp->lifetime_ticks = (uint16_t)(mp->age_frames + 50u);
                    emit_sfx(game, NT_SND_sndHitMetal, NT_SFX_PLAY);
                    hit_any = true;
                    if (mp->knockback <= 0.0f) {
                        const float mx = mp->x, my = mp->y;
                        release_projectile(game, mi, PROJECTILE_DESTROY_HIT);
                        nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
                    }
                    if (!p->slash) break;
                }
            }
        }
        if (hit_any) {
        if (p->plasma) {
            p->visual_scale -= 0.1f; /* scr_projectile_generic_plasma_hit (scr_hit.gml:139-145) */
            spawn_weapon_fx(game, 16u, p->x, p->y, 0.0f, 0.0f, 0.0f, 14u);
            p->x -= p->vx;
            p->y -= p->vy;
            /* PlasmaBall/Step_0.gml destroys at 0.5, PlasmaBig and PlasmaHuge at 0.4. */
            if (plasma_scale(game, p) > (p->special_kind == 9u || p->special_kind == 17u ? 0.401f : 0.501f))
                return true;
            if (p->special_kind == 17u || p->special_kind == 9u) {
                NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                trigger_projectile_destroy_fx(game, &snap);
                return true;
            }
            activate_area_effect(p, true);
            return true;
        }
        if (p->special_kind == 1u || p->special_kind == 16u || p->special_kind == 2u ||
            p->special_kind == 4u || p->special_kind == 8u || p->special_kind == 12u ||
            p->special_kind == 18u || p->special_kind == 19u || p->special_kind == 20u ||
            p->special_kind == 10u || p->special_kind == 22u) {
            NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            trigger_projectile_destroy_fx(game, &snap);
            return true;
        }
        if (p->special_kind == 14u) {
            /* BloodSlash/Collision_hitme.gml:10: spawns MeatExplosion (dmg=4, clears enemy proj)! */
            nt_game_spawn_explosion_typed(game, p->x, p->y, NT_EXPLO_MEAT);
            return true;
        }
        if (p->flak) {
            const float fx = p->x, fy = p->y;
            const uint8_t ft = p->flak;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            spawn_flak_burst(game, fx, fy, ft);
            return true;
        }
        if (p->grenade) {
            activate_area_effect(p, false);
            return true;
        }
        if (p->bolt && nt_projectile_hit_any(p)) {
            /* High-HP target pins a BoltStick at the enemy; low-HP target pierced. */
            size_t target_index;
            for (target_index = 0; target_index < NT_GAME_ENEMY_CAPACITY; ++target_index)
                if (nt_projectile_has_hit(p, target_index)) break;
            if (target_index < NT_GAME_ENEMY_CAPACITY && game->enemy_used[target_index]) {
                const NtGameEnemy *target = &game->enemy_storage[target_index];
                const NtEntity *target_entity = nt_entity_get_const(&game->entities, target->entity);
                if (target_entity && target_entity->hp > 0) {
                    p->x = target_entity->x;
                    p->y = target_entity->y;
                }
            }
        }
        release_projectile(game, i, PROJECTILE_DESTROY_HIT);
        return true;
        }
    }
    return false;
}

static bool shot_flak(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->flak) {
        const float spd = sqrtf(p->vx * p->vx + p->vy * p->vy);
        if (spd <= 1.2f) {
            const float fx = p->x, fy = p->y;
            const uint8_t ft = p->flak;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            spawn_flak_burst(game, fx, fy, ft);
            return true;
        } else {
            const float reduced = spd > 0.4f ? spd - 0.4f : 0.0f;
            p->vx *= reduced / spd;
            p->vy *= reduced / spd;
        }
    }
    return false;
}

static bool shot_bounce_out(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if ((p->bouncing && !p->bouncer) || p->grenade || projectile_is_slug(p)) {
        float speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
        /* GML built-in friction is applied each simulation frame. */
        if (speed > 0.0f) {
            if (p->grenade && p->age_frames == 6u) {
                /* Grenade/Alarm_1.gml:1-7: friction=0.4 + 4 Smoke! */
                unsigned sk;
                p->friction = 0.4f;
                for (sk = 0; sk < 4u; ++sk) {
                    const float sang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    const float sspd = rng_range(&game->rng, 0.2f, 2.0f);
                    spawn_weapon_fx(game, 16u, p->x, p->y, cosf(sang) * sspd, -sinf(sang) * sspd, 0.0f, 15u);
                }
            } else if (p->grenade && p->age_frames > 6u) {
                p->friction = 0.4f;
            }
            const float friction = p->grenade || p->friction > 0.0f ?
                p->friction : NT_BULLET2_FRICTION;
            const float reduced = speed > friction ? speed - friction : 0.0f;
            p->vx *= reduced / speed;
            p->vy *= reduced / speed;
            speed = reduced;
        }
        if ((p->bouncing && !p->grenade) || projectile_is_slug(p)) {
            /* Step_0.gml: below speed 6 the fade starts; slugs play 6 frames at 0.4. */
            const bool slug = projectile_is_slug(p);
            if (speed < 6.0f && !p->fading) {
                p->fading = 1u;
                p->fade_progress = 0.0f;
            }
            if (p->fading) {
                p->fade_progress += slug ? 0.4f : nt_projectile_visual_data.bullet2_fade_speed;
                if (p->fade_progress >= (slug ? 6.0f : nt_projectile_visual_data.bullet2_fade_frames)) {
                    /* Bullet2 Other_7 destroys only after spr_fade ends. */
                    release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                    return true;
                }
            }
        }
    }
    return false;
}
