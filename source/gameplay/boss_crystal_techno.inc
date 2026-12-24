/* Bosses: Hyper Crystal and Technomancer.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* One EnemyLaser (instant beam, 1 damage) used by the exploding LaserCrystal. */
static void crystal_laser(NtGame *game, float x, float y, float ang)
{
    spawn_beam(game, x, y, ang, true);
}

static NtEntity *crystal_child(NtGame *game, const NtGameBoss *b, unsigned k)
{
    NtEntity *ce = nt_entity_get(&game->entities, b->orbit_children[k]);
    return ce && ce->state == NT_ENTITY_ALIVE && ce->hp > 0 ? ce : NULL;
}

static void crystal_spawn_orbit(NtGame *game, NtGameBoss *b)
{
    unsigned cnt = 3u + (unsigned)b->loops * 2u, k, j;
    if (cnt > 9u) cnt = 9u;
    for (k = 0u; k < cnt; ++k) {
        const char *name = "LaserCrystal";
        size_t ei;
        if (game->current_area_id == 104)
            name = nt_rng_bounded(&game->rng, 4u) < 3u ? "InvLaserCrystal" : "LightningCrystal";
        b->orbit_children[k].index = UINT16_MAX;
        b->orbit_children[k].generation = 0u;
        if (!nt_game_spawn_enemy(game, name, b->x, b->y, nt_rng_next(&game->rng))) continue;
        for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            const NtGameEnemy *en = &game->enemy_storage[ei];
            const NtEntity *e = game->enemy_used[ei] ? nt_entity_get(&game->entities, en->entity) : NULL;
            bool taken = false;
            if (!e || !en->source || strcmp(en->source->name, name) != 0 ||
                e->x != b->x || e->y != b->y) continue;
            for (j = 0u; j < k; ++j)
                if (b->orbit_children[j].index == en->entity.index &&
                    b->orbit_children[j].generation == en->entity.generation) taken = true;
            if (!taken) { b->orbit_children[k] = en->entity; break; }
        }
    }
    b->orbit_count = (uint8_t)cnt;
    b->fastspin = 50u;
    b->orbit_dist = 0.0f;
    b->orbit_want_dist = 25.0f;
}

/* HyperCrystal: walk_ticks = nospin, attack_mode = exploding child, alarm3 = its charge. */
static void update_boss_hyper_crystal(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    const bool see = pl && !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y);
    unsigned k, alive = 0u;

    for (k = 0u; k < b->orbit_count; ++k)
        if (crystal_child(game, b, k)) ++alive;
    if (b->orbit_dist < b->orbit_want_dist) b->orbit_dist = b->orbit_want_dist - b->orbit_dist < 5.0f ?
        b->orbit_want_dist : b->orbit_dist + 5.0f;
    else if (b->orbit_dist > b->orbit_want_dist) b->orbit_dist = b->orbit_dist - b->orbit_want_dist < 5.0f ?
        b->orbit_want_dist : b->orbit_dist - 5.0f;

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = 50u;
        if (pl) {
            if (!b->intro_done && see) b->intro_done = 1u;
            if (b->orbit_count == 0u) {
                emit_sfx(game, NT_SND_sndHyperCrystalSpawn, NT_SFX_PLAY);
                crystal_spawn_orbit(game, b);
                alive = b->orbit_count;
            } else if (alive <= b->orbit_count / 2u) {
                b->orbit_count = 0u;
                emit_sfx(game, NT_SND_sndHyperCrystalRelease, NT_SFX_PLAY);
            } else {
                b->orbit_want_dist = 80.0f;
                if (!see && b->intro_done) {
                    emit_sfx(game, NT_SND_sndHyperCrystalChargeExplo, NT_SFX_PLAY);
                    b->orbit_want_dist = 120.0f;
                    b->walk_ticks = 50u;
                    b->alarm2 = 50u;
                    b->alarm1 = 80u;
                }
            }
        } else if (nt_rng_bounded(&game->rng, 10u) == 0u) {
            b->move_dir = rng_range(&game->rng, 0.0f, 360.0f);
            b->alarm1 = (uint16_t)(10u + nt_rng_bounded(&game->rng, 30u));
        }
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && pl && alive && b->intro_done && b->hp != b->max_hp) {
        float best = 1.0e9f;
        for (k = 0u; k < b->orbit_count; ++k) {
            const NtEntity *ce = crystal_child(game, b, k);
            const float d = ce ? hypotf(ce->x - pl->x, ce->y - pl->y) : 1.0e9f;
            if (d < best) { best = d; b->attack_mode = (uint8_t)k; }
        }
        b->orbit_want_dist = 60.0f;
        if (best < 140.0f) {
            emit_sfx(game, NT_SND_sndHyperCrystalSearch, NT_SFX_PLAY);
            b->alarm3 = 40u;
        } else {
            b->alarm1 = 5u;
        }
    }
    if (b->alarm3 > 0u) { /* LaserCrystal/Alarm_4 */
        NtEntity *ce = crystal_child(game, b, b->attack_mode);
        --b->alarm3;
        if (!ce) {
            b->alarm3 = 0u;
        } else if (b->alarm3 > 0u) {
            /* LaserCrystal/Other_10.gml:4-9: while explode == 1 one LaserCharge flies off each tick. */
            spawn_laser_charge(game, ce->x, ce->y, rng_range(&game->rng, 0.0f, 360.0f),
                rng_range(&game->rng, 2.0f, 3.0f), (uint16_t)(10u + nt_rng_bounded(&game->rng, 10u)));
        } else {
            const float x = ce->x, y = ce->y, a0 = rng_range(&game->rng, 0.0f, 360.0f);
            const unsigned n = 5u + (unsigned)b->loops * 2u;
            clear_walls_box(game, x - 48.0f, y, 32.0f);
            clear_walls_box(game, x + 48.0f, y, 32.0f);
            clear_walls_box(game, x, y - 48.0f, 32.0f);
            clear_walls_box(game, x, y + 48.0f, 32.0f);
            emit_sfx(game, NT_SND_sndLaser, NT_SFX_PLAY);
            for (k = 0u; k < n; ++k) crystal_laser(game, x, y, a0 + 360.0f * (float)k / (float)n);
            (void)nt_game_damage_enemy(game, b->orbit_children[b->attack_mode], 1000.0f, 0.0f, 0.0f);
        }
    }
    if (b->walk_ticks > 0u) { /* nospin */
        --b->walk_ticks;
        b->vx = b->vy = 0.0f;
    } else {
        float spd;
        b->aim_deg = fmodf(b->aim_deg + (b->fastspin > 0u ? 21.0f : 1.0f), 360.0f);
        if (b->fastspin > 0u) --b->fastspin;
        b->vx += cosf(b->move_dir * NT_PI / 180.0f) * 0.5f;
        b->vy -= sinf(b->move_dir * NT_PI / 180.0f) * 0.5f;
        spd = hypotf(b->vx, b->vy);
        if (spd > 1.5f) { b->vx *= 1.5f / spd; b->vy *= 1.5f / spd; }
    }
    for (k = 0u; k < b->orbit_count; ++k) {
        NtEntity *ce = crystal_child(game, b, k);
        const float ang = (b->aim_deg + 360.0f * (float)k / (float)b->orbit_count) * NT_PI / 180.0f;
        if (ce && ce->hp > 15) { /* a crystal below a third of its HP stays where it is */
            const float ox = b->x + cosf(ang) * b->orbit_dist, oy = b->y - sinf(ang) * b->orbit_dist;
            if (!blocked(game, ox, oy)) { ce->x = ox; ce->y = oy; }
        }
    }
    boss_move_with_walls(game, b, false);
    if (hypotf(b->vx, b->vy) > 0.01f) /* Collision_Wall: move_bounce_solid */
        b->move_dir = atan2f(-b->vy, b->vx) * 180.0f / NT_PI;
    b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
}

/* TechnoMancer: phase is GML drawspr. */

static void techno_show(NtGameBoss *b, uint8_t phase)
{
    b->phase = phase;
    b->image_index = 0.0f;
}

static NtGameBoss *techno_nearest(NtGame *game, float x, float y)
{
    NtGameBoss *best = NULL;
    float bd = 1.0e9f;
    size_t i;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *o = &game->boss_storage[i];
        float d;
        if (!game->boss_used[i] || !o->active || o->dead || o->boss_id != NT_BOSS_TECHNOMANCER) continue;
        d = hypotf(o->x - x, o->y - y);
        if (d < bd) { bd = d; best = o; }
    }
    return best;
}

static NtGameCorpse *nearest_corpse(NtGame *game, float x, float y)
{
    NtGameCorpse *best = NULL;
    float bd = 1.0e9f;
    size_t i;
    for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        NtGameCorpse *c = &game->corpse_storage[i];
        const float d = hypotf(c->x - x, c->y - y);
        if (c->active && d < bd) { bd = d; best = c; }
    }
    return best;
}

static void step_revive_areas(NtGame *game)
{
    size_t r;
    for (r = 0u; r < 8u; ++r) {
        NtGameCorpse *c;
        const float x = game->revive_area[r].x, y = game->revive_area[r].y;
        if (game->revive_fx[r].ticks) --game->revive_fx[r].ticks;
        if (!game->revive_area[r].ticks || --game->revive_area[r].ticks) continue;
        c = nearest_corpse(game, x, y); /* NecroReviveArea/Alarm_0 */
        emit_sfx(game, NT_SND_sndNecromancerRevive, NT_SFX_PLAY);
        if (!c || hypotf(c->x - x, c->y - y) > 16.0f || blocked(game, c->x, c->y)) continue;
        if (nt_game_spawn_enemy(game, "Necromancer", c->x, c->y, nt_rng_next(&game->rng))) {
            c->active = 0u;
            if (game->enemies_killed) --game->enemies_killed;
            game->revive_fx[r].x = c->x;
            game->revive_fx[r].y = c->y;
            game->revive_fx[r].ticks = 20u;
        }
    }
}

static unsigned live_turrets(const NtGame *game)
{
    size_t i;
    unsigned n = 0u;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (game->enemy_used[i] && e->active && !e->dead && e->source &&
            strcmp(e->source->name, "Turret") == 0) ++n;
    }
    return n;
}

static void update_boss_technomancer(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* objects/TechnoMancer: immobile; only the console nearest the player acts. */
    b->vx = 0.0f; b->vy = 0.0f;
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        b->alarm1 = 90u;
        if (pl && b->is_main) {
            if (b->phase == TECHNO_APPEAR) {
                emit_sfx(game, NT_SND_sndTechnomancerActivate, NT_SFX_PLAY);
                techno_show(b, TECHNO_IDLE);
                b->alarm4 = 9u;
                b->is_main = 0u;
            } else if (techno_nearest(game, pl->x, pl->y) == b) {
                const NtGameCorpse *c = nearest_corpse(game, b->x, b->y);
                if (c && !enemy_line_blocked(game, b->x, b->y, c->x, c->y)) {
                    emit_sfx(game, NT_SND_sndTechnomancerRevive, NT_SFX_PLAY);
                    b->alarm5 = 70u;
                    b->alarm2 = 55u;
                    techno_show(b, TECHNO_FIRE1);
                } else if (live_turrets(game) < 4u * b->loops) {
                    b->alarm5 = 52u;
                    b->alarm0 = 35u; /* Alarm_6 */
                    emit_sfx(game, NT_SND_sndTechnomancerSpawnTurret, NT_SFX_PLAY);
                    emit_sfx(game, NT_SND_sndTurretSpawn, NT_SFX_PLAY); /* Turret/Create_0 */
                    techno_show(b, TECHNO_FIRE2);
                }
            } else {
                if (b->phase != TECHNO_INACTIVE) techno_show(b, TECHNO_DISAPPEAR);
                emit_sfx(game, NT_SND_sndTechnomancerDisappear, NT_SFX_PLAY);
                b->alarm4 = 22u;
                b->is_main = 0u;
                b->image_index = 0.0f;
            }
        }
    }
    if (b->alarm4 > 0u && --b->alarm4 == 0u) {
        NtGameBoss *next = pl ? techno_nearest(game, pl->x, pl->y) : NULL;
        techno_show(b, TECHNO_INACTIVE);
        if (next) {
            next->is_main = 1u;
            techno_show(next, TECHNO_APPEAR);
            next->alarm5 = 17u;
            emit_sfx(game, NT_SND_sndTechnomancerAppear, NT_SFX_PLAY);
        }
    }
    if (b->alarm5 > 0u && --b->alarm5 == 0u) {
        techno_show(b, TECHNO_IDLE);
        if (pl && !b->intro_done && !enemy_line_blocked(game, b->x, b->y, pl->x, pl->y))
            b->intro_done = 1u;
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && pl) { /* Alarm_2 */
        static const float turn[3] = {0.0f, 80.0f, -80.0f};
        const float toward = atan2f(-(b->y - pl->y), b->x - pl->x); /* player -> console */
        unsigned k;
        for (k = 0u; k < 3u; ++k) {
            const float a = toward + turn[k] * NT_PI / 180.0f;
            const NtGameCorpse *c = nearest_corpse(game,
                b->x + cosf(a) * 80.0f + rng_range(&game->rng, -40.0f, 40.0f),
                b->y - sinf(a) * 80.0f + rng_range(&game->rng, -40.0f, 40.0f));
            size_t r;
            if (!c || enemy_line_blocked(game, b->x, b->y, c->x, c->y)) continue;
            for (r = 0u; r < 8u; ++r) {
                if (game->revive_area[r].ticks &&
                    hypotf(game->revive_area[r].x - c->x, game->revive_area[r].y - c->y) < 16.0f) break;
                if (game->revive_area[r].ticks) continue;
                game->revive_area[r].x = c->x;
                game->revive_area[r].y = c->y;
                game->revive_area[r].ticks = 15u;
                emit_sfx(game, NT_SND_sndNecromancerRevive, NT_SFX_PLAY);
                break;
            }
        }
    }
    if (b->alarm0 > 0u && --b->alarm0 == 0u) { /* Alarm_6: 1 + loops turrets on the floor */
        unsigned n;
        for (n = 0u; n < 1u + b->loops; ++n) {
            unsigned tries;
            for (tries = 0u; tries < 12u; ++tries) {
                const float a = rng_range(&game->rng, 0.0f, 2.0f * NT_PI);
                const float d = rng_range(&game->rng, 60.0f, 160.0f);
                const float x = floorf((b->x + cosf(a) * d) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
                const float y = floorf((b->y - sinf(a) * d) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
                if (blocked(game, x, y)) continue;
                if (nt_game_spawn_enemy(game, "Turret", x, y, nt_rng_next(&game->rng))) {
                    size_t ei; /* a Turret, not the buried BecomeTurret ambush */
                    for (ei = 0u; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                        NtGameEnemy *te = &game->enemy_storage[ei];
                        NtEntity *tent = game->enemy_used[ei] ? nt_entity_get(&game->entities, te->entity) : NULL;
                        if (!tent || !te->source || te->rage != 2u || strcmp(te->source->name, "Turret") != 0 ||
                            tent->x != x || tent->y != y) continue;
                        te->rage = 1u;
                        te->animation_state = NT_GAME_STATE_TELL;
                        te->image_index = 0.0f;
                        te->alarm_ticks = (uint16_t)rng_range(&game->rng, 60.0f, 120.0f);
                    }
                }
                break;
            }
        }
    }
    b->anim_slot = (uint8_t)((b->hurt_ticks > 0u ? 40u : 20u) + b->phase);
}
