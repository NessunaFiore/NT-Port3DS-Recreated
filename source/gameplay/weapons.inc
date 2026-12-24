/* Weapon fire: projectiles, lasers, bursts.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static bool pool_has_room(const NtGame *game, size_t count)
{
    return game->projectile_pool.live + count <= game->projectile_pool.capacity;
}

static NtGameShell *spawn_shell(NtGame *game, const NtEntity *player)
{
    /* scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12: gunangle + right * 100 + orandom(25). */
    NtGameShell *shell = (NtGameShell *)nt_ring_push(&game->decor_ring);
    const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
    const float right = cosf(aim_rad) >= 0.0f ? 1.0f : -1.0f;
    const float theta = (game->aim_degrees + right * 100.0f + rng_range(&game->rng,
        -nt_decor_data.shell_spread, nt_decor_data.shell_spread)) * NT_PI / 180.0f;
    const float speed = rng_range(&game->rng, nt_decor_data.shell_speed_min,
        nt_decor_data.shell_speed_max);
    memset(shell, 0, sizeof(*shell));
    shell->x = player->x; shell->y = player->y;
    shell->rotation = rng_range(&game->rng, 0.0f, 360.0f);
    shell->vx = cosf(theta) * speed;
    shell->vy = -sinf(theta) * speed;
    shell->life_frames = (uint16_t)(nt_decor_data.shell_lifetime_min +
        nt_rng_bounded(&game->rng, nt_decor_data.shell_lifetime_max -
            nt_decor_data.shell_lifetime_min + 1u));
    return shell;
}

/* scrFire.gml: only these eject a casing when firing (shotguns drop theirs on reload). */
static void spawn_fire_casing(NtGame *game, const NtWeaponData *weapon, const NtEntity *player)
{
    static const struct { const char *symbol; uint8_t heavy; } eject[] = {
        {"wep_revolver", 0u}, {"wep_rusty_revolver", 0u}, {"wep_golden_revolver", 0u},
        {"wep_triple_machinegun", 0u}, {"wep_machinegun", 0u}, {"wep_golden_machinegun", 0u},
        {"wep_minigun", 0u}, {"wep_smg", 0u}, {"wep_quadruple_machinegun", 0u},
        {"wep_smart_gun", 0u}, {"wep_pop_gun", 0u}, {"wep_double_minigun", 0u},
        {"wep_ultra_revolver", 0u}, {"wep_heavy_revolver", 1u}, {"wep_heavy_machinegun", 1u},
        {"wep_incinerator", 0u}, {"wep_bouncer_smg", 0u}};
    size_t i;
    for (i = 0u; i < sizeof(eject) / sizeof(eject[0]); ++i)
        if (strcmp(weapon->symbol, eject[i].symbol) == 0) {
            NtGameShell *shell = spawn_shell(game, player);
            if (shell && eject[i].heavy) shell->bullet_hit = 52u;
            return;
        }
}

/* scrPlayerGunReloadFX: one spent shot shell per ammo the shot used. */
static void spawn_reload_casings(NtGame *game, const NtWeaponData *weapon)
{
    const NtEntity *pl = nt_entity_get(&game->entities, game->player);
    const float right = cosf(game->aim_degrees * NT_PI / 180.0f) >= 0.0f ? 1.0f : -1.0f;
    unsigned i;
    if (!pl || !weapon || weapon->ammo_type != 2u) return;
    for (i = 0u; i < weapon->ammo_cost; ++i) {
        const float a = (game->aim_degrees + right * 100.0f + rng_range(&game->rng, -20.0f, 20.0f)) *
            NT_PI / 180.0f;
        const float s = rng_range(&game->rng, 2.0f, 4.0f);
        spawn_weapon_fx(game, 42u, pl->x, pl->y, cosf(a) * s, -sinf(a) * s,
            rng_range(&game->rng, 0.0f, 360.0f), (uint16_t)rng_range(&game->rng, 90.0f, 120.0f));
    }
    game->weapon_recoil = -(float)(weapon->ammo_cost < 5u ? weapon->ammo_cost : 5u);
}

/* scrFire.gml wep_black_sword: _mega = hp <= 0 || max_hp <= 0 (headless Chicken). */
static bool black_sword_mega(const NtGame *game, const NtWeaponData *weapon, const NtEntity *player)
{
    return weapon && weapon->id == 121u && player && (player->hp <= 0 || game->player_max_hp <= 0.0f);
}

static bool allocate_projectile(NtGame *game, const NtWeaponData *weapon,
    const NtEntity *player, float angle_offset)
{
    void *item = NULL;
    NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
    NtGameProjectile *p = (NtGameProjectile *)item;
    float theta, speed;
    if (h.index == UINT16_MAX || !p) return false;
    memset(p, 0, sizeof(*p));
    p->weapon_id = weapon->id;
    p->proj_sprite_id = weapon->proj_sprite_id;
    p->ammo_type = weapon->ammo_type;
    p->damage = weapon->damage;
    if (black_sword_mega(game, weapon, player)) { /* damage 80, sprMegaSlash + mskMegaSlash */
        unsigned m;
        p->damage = 80;
        for (m = 0u; m < NT_PROJ_SPRITE_COUNT; ++m)
            if (strcmp(nt_proj_sprite_names[m], "sprMegaSlash") == 0) p->proj_sprite_id = (uint8_t)(m + 1u);
    }
    p->knockback = weapon->knockback;
    p->wallbounce = weapon->initial_wallbounce;
    p->bouncing = (strcmp(weapon->projectile_symbol, "Bullet2") == 0 ||
                   strcmp(weapon->projectile_symbol, "UltraShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "FlameShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                   strcmp(weapon->projectile_symbol, "Disc") == 0);
    p->bouncer = (strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                  strcmp(weapon->projectile_symbol, "Disc") == 0);
    if (p->bouncer) p->lifetime_ticks = strcmp(weapon->projectile_symbol, "Disc") == 0 ? 120u : 90u;
    /* Slug/HeavySlug/HyperSlug/UltraShell Create_0.gml friction. */
    if (strcmp(weapon->projectile_symbol, "Slug") == 0 ||
        strcmp(weapon->projectile_symbol, "HyperSlug") == 0) p->friction = 0.8f;
    else if (strcmp(weapon->projectile_symbol, "HeavySlug") == 0) p->friction = 1.0f;
    else if (strcmp(weapon->projectile_symbol, "UltraShell") == 0) p->friction = 0.3f;
    if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->flak = 1u; p->friction = 0.4f; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->flak = 2u; p->friction = 0.4f; }
    p->grenade = (strcmp(weapon->projectile_symbol, "Grenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "SmallGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HyperGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "UltraGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "StickyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ClusterNade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "BloodGrenade") == 0);
    p->bolt = (strcmp(weapon->projectile_symbol, "Bolt") == 0 ||
               strcmp(weapon->projectile_symbol, "HeavyBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "UltraBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "Splinter") == 0 ||
               strcmp(weapon->projectile_symbol, "Seeker") == 0);
    if (strcmp(weapon->projectile_symbol, "HeavyBolt") == 0) p->bolt = 2u; /* mskHeavyBolt */
    p->plasma = (strcmp(weapon->projectile_symbol, "PlasmaBall") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaBig") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0);
    p->visual_scale = 1.0f;
    p->wallbreak = strcmp(weapon->projectile_symbol, "UltraBolt") == 0 ? 4u : 0u;
    if (strcmp(weapon->projectile_symbol, "Nuke") == 0) p->special_kind = 16u;
    else if (strcmp(weapon->projectile_symbol, "Rocket") == 0) p->special_kind = 1u;
    else if (strcmp(weapon->projectile_symbol, "ClusterNade") == 0) p->special_kind = 2u;
    else if (strcmp(weapon->projectile_symbol, "StickyGrenade") == 0) p->special_kind = 3u;
    else if (strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0) p->special_kind = 22u;
    else if (strcmp(weapon->projectile_symbol, "UltraGrenade") == 0) p->special_kind = 28u;
    else if (strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicGas") == 0) p->special_kind = 4u;
    else if (strcmp(weapon->projectile_symbol, "Seeker") == 0) p->special_kind = 5u;
    else if (strcmp(weapon->projectile_symbol, "Disc") == 0) p->special_kind = 6u;
    else if (strcmp(weapon->projectile_symbol, "FlameShell") == 0) p->special_kind = 27u;
    else if (strcmp(weapon->projectile_symbol, "Flame") == 0) { p->special_kind = 7u; p->lifetime_ticks = 26u; }
    else if (strcmp(weapon->projectile_symbol, "Flare") == 0 ||
             strcmp(weapon->projectile_symbol, "FlameBall") == 0) p->special_kind = 8u;
    else if (strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0) { p->special_kind = 17u; p->visual_scale = 1.8f; nt_game_add_freeze(game, 100u); }
    else if (strcmp(weapon->projectile_symbol, "PlasmaBig") == 0) { p->special_kind = 9u; p->visual_scale = 1.4f; nt_game_add_freeze(game, 100u); }
    else if (strcmp(weapon->projectile_symbol, "LightningBall") == 0) { p->special_kind = 10u; p->lifetime_ticks = 120u; }
    else if (strcmp(weapon->projectile_symbol, "Devastator") == 0) {
        /* Devastator/Create_0.gml:6-12: PortalClear (0.5x), alarm[1]=180 */
        p->special_kind = 11u;
        p->lifetime_ticks = 180u;
        clear_walls_box(game, player->x, player->y, 16.0f);
    }
    else if (strcmp(weapon->projectile_symbol, "BloodBall") == 0) { p->special_kind = 12u; p->lifetime_ticks = 120u; }
    else if (strcmp(weapon->projectile_symbol, "BloodGrenade") == 0) { p->special_kind = 18u; p->lifetime_ticks = 30u; }
    else if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->special_kind = 19u; p->lifetime_ticks = 14u; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->special_kind = 20u; p->lifetime_ticks = 14u; }
    if (strstr(weapon->projectile_symbol, "Slash") != NULL ||
        strstr(weapon->projectile_symbol, "Shank") != NULL) {
        const bool lb = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN);
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
        if (strcmp(weapon->projectile_symbol, "EnergyShank") == 0) {
            p->special_kind = 13u;
            p->lifetime_ticks = lb ? 5u : 3u; /* EnergyShank/Create_0.gml:2 */
        } else if (strstr(weapon->projectile_symbol, "Shank") != NULL) {
            p->special_kind = 13u;
            p->lifetime_ticks = 5u; /* Shank: 2 frames / 0.4 = 5 ticks */
        } else if (strcmp(weapon->projectile_symbol, "BloodSlash") == 0) {
            p->special_kind = 14u;
        } else if (strcmp(weapon->projectile_symbol, "LightningSlash") == 0) {
            p->special_kind = 15u;
            p->lifetime_ticks = 10u; /* sprLightningSlash: 4 frames / 0.4 = 10 ticks */
        } else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0) {
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergySlash/Create_0.gml:2 */
        } else if (strcmp(weapon->projectile_symbol, "EnergyHammerSlash") == 0) {
            p->special_kind = 21u;
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergyHammerSlash/Create_0.gml:2 */
        }
    }
    /* Grenade/Create_0.gml:8 (Alarm_1 changes it to .4). Slugs, shells and flak keep their own. */
    if (p->grenade || (p->friction == 0.0f && !p->bouncing)) p->friction = 0.1f;
    if (weapon->ammo_type == 5u && !p->plasma && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN))
        p->damage *= 1.4f; /* Laser Brain: energy weapons deal more damage */
    if (p->bouncing && weapon->ammo_type == 2u && nt_game_has_mutation(game, NT_MUT_SHOTGUN_SHOULDERS))
        p->wallbounce += 2.0f; /* Shotgun Shoulders (Bullet2/Create_0.gml:8) */
    if (nt_game_has_mutation(game, NT_MUT_SHOTGUN_SHOULDERS)) {
        if (strcmp(weapon->projectile_symbol, "Slug") == 0) p->wallbounce = 4.0f;
        else if (strcmp(weapon->projectile_symbol, "HeavySlug") == 0) p->wallbounce = 6.0f;
        else if (strcmp(weapon->projectile_symbol, "HyperSlug") == 0) p->wallbounce = 5.0f;
    }
    {
        const float base_acc = (game->players[0].active && game->players[0].accuracy > 0.0f) ?
            game->players[0].accuracy : nt_base_character.accuracy;
        const float acc = base_acc *
            (nt_game_has_mutation(game, NT_MUT_EAGLE_EYES) ? 0.4f : 1.0f); /* scrSkills.gml:308 */
        theta = (game->aim_degrees + angle_offset + rng_range(&game->rng,
            -weapon->spread_degrees * acc,
            weapon->spread_degrees * acc)) * NT_PI / 180.0f;
    }
    speed = rng_range(&game->rng, weapon->projectile_speed_min,
        weapon->projectile_speed_max);
    if (p->special_kind == 11u && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN))
        speed *= 0.6f; /* Devastator/Alarm_0.gml:2 */
    if (p->slash && nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) {
        /* scr_projectile_create.gml:69-70 + SawBurst/Other_11.gml:10-13 */
        if (weapon->id != 45u) speed += 3.0f; /* Jackhammer already has speed=4 with Long Arms */
    }
    p->x = player->x; p->y = player->y;
    /* 1:1 GML center-forward offset: (width*0.5 - xorigin) + (LongArms ? 20 : 0). */
    {
        /* scr_projectile_create spawns at the shooter; only flames jump 14 px ahead. */
        float off = strcmp(weapon->projectile_symbol, "Flame") == 0 ? 14.0f : 0.0f;
        const float off_rad = p->slash ? theta : (game->aim_degrees * NT_PI / 180.0f);
        if (p->slash) {
            if (p->special_kind == 13u) off = 21.0f; /* sprShank/sprEnergyShank 32x16 origin=(-5,8) */
            else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0 ||
                     p->special_kind == 21u || p->special_kind == 15u) off = 32.0f; /* 48x48 origin=(-8,24) */
            else off = 24.0f; /* sprSlash/HeavySlash/BloodSlash/UltraSlash 48x48 origin=(0,24) */
            if (black_sword_mega(game, weapon, player)) off = 36.0f; /* sprMegaSlash 72x72 origin=(0,36) */
            if (nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) off += 20.0f;
        }
        {
            const float ox = player->x + cosf(off_rad) * off;
            const float oy = player->y - sinf(off_rad) * off;
            if (p->slash || !projectile_wall_at(game, ox, oy, nt_bullet_mask_extents[0])) {
                p->x = ox;
                p->y = oy;
            }
        }
    }
    p->vx = cosf(theta) * speed;
    p->vy = -sinf(theta) * speed;
    p->angle_degrees = theta * 180.0f / NT_PI;
    return true;
}

/* Distance test between a beam piece and an enemy's collision box. */
static bool segment_hits_enemy(const NtGameEnemy *en, const NtEntity *te,
    float ax, float ay, float bx, float by, float thick)
{
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    float t = len2 > 0.0f ? ((te->x - ax) * dx + (te->y - ay) * dy) / len2 : 0.0f;
    float px, py;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    px = ax + dx * t; py = ay + dy * t;
    return px >= te->x - en->mask_left - thick && px <= te->x + en->mask_right + thick &&
        py >= te->y - en->mask_top - thick && py <= te->y + en->mask_bottom + thick;
}

/* scrLightningCreate.gml: jagged chain that bends towards enemies and bounces off walls. */
static void spawn_bolt(NtGame *game, float x, float y, float dir, unsigned length, bool hostile)
{
    float idx = 0.0f, last_x = x, last_y = y;
    const float speed = !hostile && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 0.3f : 0.4f;
    unsigned ammo;
    spawn_weapon_fx(game, 53u, x + cosf(dir * NT_PI / 180.0f) * 8.0f,
        y - sinf(dir * NT_PI / 180.0f) * 8.0f, 0.0f, 0.0f, dir, 10u);
    for (ammo = length; ammo > 0u; --ammo) {
        const float dst = 8.0f + rng_range(&game->rng, 0.0f, 4.0f);
        const float probe_x = x + cosf(dir * NT_PI / 180.0f) * 80.0f;
        const float probe_y = y - sinf(dir * NT_PI / 180.0f) * 80.0f;
        float best = 1.0e12f, tx = 0.0f, ty = 0.0f, nx, ny, nd, vx, vy;
        const float ox = x, oy = y;
        size_t i, slot = 0u;
        uint8_t oldest = 0u;
        if (hostile) { /* EnemyLightning seeks the player */
            const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
            if (pl) { best = 0.0f; tx = pl->x; ty = pl->y; }
        } else
        for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *en = &game->enemy_storage[i];
            const NtEntity *te;
            float d;
            if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            d = hypotf(te->x - probe_x, te->y - probe_y);
            if (d < best) { best = d; tx = te->x; ty = te->y; }
        }
        nd = dir + rng_range(&game->rng, -15.0f, 15.0f);
        vx = cosf(nd * NT_PI / 180.0f) * 4.0f; vy = -sinf(nd * NT_PI / 180.0f) * 4.0f;
        if (best < 1.0e11f) {
            const float d = hypotf(tx - x, ty - y);
            if (d > 0.01f && d < 120.0f) { vx += (tx - x) / d; vy += (ty - y) / d; }
        }
        dir = atan2f(-vy, vx) * 180.0f / NT_PI;
        nx = x + cosf(dir * NT_PI / 180.0f) * dst;
        ny = y - sinf(dir * NT_PI / 180.0f) * dst;
        if (game->debug_map_active != 1u &&
            projectile_wall_at(game, nx, ny, nt_bullet_mask_extents[0])) {
            nx = x; ny = y; dir += 180.0f;
        }
        x = nx; y = ny; last_x = x; last_y = y;
        idx += 0.4f / (float)ammo;
        if (idx >= 4.0f) break;
        for (i = 0u; i < NT_GAME_ZAP_CAPACITY; ++i) {
            if (!game->zaps[i].life) { slot = i; break; }
            if (game->zaps[i].age >= oldest) { oldest = game->zaps[i].age; slot = i; }
        }
        game->zaps[slot].x = x; game->zaps[slot].y = y;
        game->zaps[slot].ox = ox; game->zaps[slot].oy = oy;
        game->zaps[slot].age = 0u;
        game->zaps[slot].hostile = hostile ? 1u : 0u;
        game->zaps[slot].life = (uint8_t)ceilf((4.0f - idx) / speed);
        if (!hostile && game->current_area_id == 101) {
            /* Lightning/Create_0.gml: underwater it shocks everything on screen. */
            const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
            if (pl) {
                for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
                    const NtGameEnemy *en = &game->enemy_storage[i];
                    const NtEntity *te;
                    if (!game->enemy_used[i] || !en->active || en->dead) continue;
                    te = nt_entity_get_const(&game->entities, en->entity);
                    if (te && fabsf(te->x - pl->x) < 160.0f && fabsf(te->y - pl->y) < 120.0f)
                        (void)nt_game_damage_enemy(game, en->entity, 2.0f, 0.0f, 0.0f);
                }
                (void)nt_game_damage_player(game, 2.0f, 0.0f);
            }
        }
    }
    spawn_weapon_fx(game, 54u, last_x, last_y, 0.0f, 0.0f, 0.0f, 10u);
}

static void spawn_lightning(NtGame *game, float x, float y, float dir, unsigned length)
{
    spawn_bolt(game, x, y, dir, length, false);
}

/* The boss a beam from a to b touches, or -1. Bosses are hitme like any enemy. */
static int beam_boss(const NtGame *game, float ax, float ay, float bx, float by, float pad)
{
    const float len = hypotf(bx - ax, by - ay);
    const unsigned n = (unsigned)(len / 4.0f) + 1u;
    size_t i;
    unsigned s;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        for (s = 0u; s <= n; ++s) {
            const float t = (float)s / (float)n;
            if (boss_point_in_hitbox(b, ax + (bx - ax) * t, ay + (by - ay) * t, pad))
                return (int)i;
        }
    }
    return -1;
}

/* Laser/Alarm_0.gml: 2 px steps until an enemy (after 32 px), a wall or 320 px. */
static void spawn_beam(NtGame *game, float x, float y, float angle, bool hostile)
{
    const float dx = cosf(angle * NT_PI / 180.0f), dy = -sinf(angle * NT_PI / 180.0f);
    /* EnemyLaser: image_yscale 1.25, no Laser Brain. */
    const uint8_t life = !hostile && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 7u : 5u;
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    float px = x, py = y;
    unsigned steps = 0u;
    size_t i, slot = 0u;
    bool stop = false;
    while (!stop) {
        px += dx * 2.0f; py += dy * 2.0f; ++steps;
        if (hostile) {
            if (steps > 16u && pl && hypotf(pl->x - px, pl->y - py) < 8.0f) stop = true;
        } else if (steps > 16u && beam_boss(game, px, py, px, py, 1.0f) >= 0)
            stop = true;
        else if (steps > 16u)
            for (i = 0u; i < NT_GAME_ENEMY_CAPACITY && !stop; ++i) {
                const NtGameEnemy *en = &game->enemy_storage[i];
                const NtEntity *te;
                if (!game->enemy_used[i] || !en->active || en->dead) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (te && te->state == NT_ENTITY_ALIVE &&
                    segment_hits_enemy(en, te, px, py, px, py, 1.0f)) stop = true;
            }
        if (steps > 160u || (game->debug_map_active != 1u &&
            projectile_wall_at(game, px, py, nt_bullet_mask_extents[0]))) stop = true;
    }
    for (i = 0u; i < NT_GAME_LASER_CAPACITY; ++i)
        if (!game->lasers[i].life) { slot = i; break; }
    game->lasers[slot].x = x; game->lasers[slot].y = y; game->lasers[slot].angle = angle;
    game->lasers[slot].len = hypotf(px - x, py - y);
    game->lasers[slot].life = game->lasers[slot].total = life;
    game->lasers[slot].hostile = hostile ? 1u : 0u;
    spawn_weapon_fx(game, 16u, px, py, 0.0f, 0.0f, 0.0f, 10u);
}

static void spawn_laser(NtGame *game, float x, float y, float angle)
{
    spawn_beam(game, x, y, angle, false);
}

typedef struct { float ax, ay, bx, by, damage; const char *cause; } BeamHit;

static void beam_hit_player_one(NtGame *game, void *arg)
{
    const BeamHit *bh = (const BeamHit *)arg;
    const float ax = bh->ax, ay = bh->ay, bx = bh->bx, by = bh->by, damage = bh->damage;
    const char *cause = bh->cause;
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    float t;
    if (!pl || game->debug_map_active) return;
    t = len2 > 0.0f ? ((pl->x - ax) * dx + (pl->y - ay) * dy) / len2 : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    if (hypotf(pl->x - ax - dx * t, pl->y - ay - dy * t) > 8.0f) return;
    game->damage_source = cause;
    (void)nt_game_damage_player(game, damage, atan2f(-dy, dx) * 180.0f / NT_PI);
}

static void beam_hit_player(NtGame *game, float ax, float ay, float bx, float by,
    float damage, const char *cause)
{
    BeamHit bh;
    bh.ax = ax; bh.ay = ay; bh.bx = bx; bh.by = by; bh.damage = damage; bh.cause = cause;
    for_each_player(game, beam_hit_player_one, &bh);
    { /* enemy beams and lightning cross allies too */
        const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
        size_t i;
        for (i = 0u; i < NT_GAME_ALLY_CAPACITY; ++i) {
            NtGameAlly *al = &game->allies[i];
            float t = len2 > 0.0f ? ((al->x - ax) * dx + (al->y - ay) * dy) / len2 : 0.0f;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            if (hypotf(al->x - ax - dx * t, al->y - ay - dy * t) <= 8.0f) ally_hurt(game, al, damage);
        }
    }
}

/* Curse/Create_0.gml: a purple wisp rising off cursed things. */
static void spawn_curse(NtGame *game, float x, float y)
{
    spawn_weapon_fx(game, 58u, x, y, rng_range(&game->rng, -0.2f, 0.2f),
        -rng_range(&game->rng, 0.5f, 1.0f), rng_range(&game->rng, 0.0f, 360.0f), 17u);
}

void nt_game_place_proto_chest(NtGame *game, float x, float y)
{
    if (!game) return;
    /* scrPopChests: the ProtoChest only exists while a crown follows; with no crown the vault has no chest at all
       (the main loop then removes the ProtoChest prop). */
    if (!game->players[0].active || game->players[0].crown_id <= NT_CROWN_NONE) {
        game->proto_chest_active = 0u;
        return;
    }
    game->proto_chest_active = 1u;
    game->proto_chest_open = 0u;
    game->proto_chest_x = x;
    game->proto_chest_y = y;
    if (!game->proto_wep) game->proto_wep = 56u; /* wep_rusty_revolver */
    /* ProtoChest/Other_5: a Frog Pistol left when the room ended comes back golden. */
    if (game->proto_wep == 120u) game->proto_wep = 127u;
}

/* ProtoChest/Collision_Player, Collision_WepPickup and Other_5 (frog pistol turns golden). */
static void update_proto_chest(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    const float x = game->proto_chest_x, y = game->proto_chest_y;
    float dist;
    size_t i;
    if (!game->proto_chest_active || !pl) return;
    dist = hypotf(pl->x - x, pl->y - y);
    if (!game->proto_chest_open) {
        if (dist > 16.0f) return;
        if (!spawn_weapon_pickup(game, x, y, game->proto_wep, true, game->proto_curse != 0u, false))
            return;
        game->proto_chest_open = 1u;
        if (nt_game_has_crown(game, NT_CROWN_HATRED)) { /* ProtoChest/Collision_Player.gml */
            (void)nt_game_damage_player(game, 1.0f, 0.0f);
            (void)nt_game_spawn_rads_ex(game, x, y, 16u, 0.0f, 0.0f, false, false, 0u);
        }
        game->proto_wep = 56u;
        game->proto_curse = 0u;
        return;
    }
    if (dist <= 32.0f) return;
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        NtGamePickup *p = &game->pickup_storage[i];
        if (!game->pickup_used[i] || p->type != NT_PICKUP_WEAPON || !p->active ||
            hypotf(p->x - x, p->y - y) > 16.0f) continue;
        game->proto_wep = p->weapon_id;
        game->proto_curse = p->cursed;
        game->proto_chest_open = 0u;
        p->active = 0u;
        return;
    }
}

static void update_curses(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    size_t i;
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) { /* WepPickup/Step_0.gml:13 */
        const NtGamePickup *p = &game->pickup_storage[i];
        if (!game->pickup_used[i] || !p->cursed) continue;
        if (nt_rng_bounded(&game->rng, p->type == NT_PICKUP_AMMO ? 4u : 6u) == 0u)
            spawn_curse(game, p->x + rng_range(&game->rng, -4.0f, 4.0f),
                p->y + rng_range(&game->rng, -4.0f, 4.0f));
    }
    if (pl && pl->hp > 0 && game->primary_cursed && nt_rng_bounded(&game->rng, 6u) == 0u) {
        const float r = game->aim_degrees * NT_PI / 180.0f; /* Player/Step_0.gml:633 */
        spawn_curse(game, pl->x + cosf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f),
            pl->y - sinf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f));
    }
    if (game->active_player_count > 1u && game->partner.primary_cursed) {
        const NtEntity *other = nt_entity_get_const(&game->entities, game->partner.player);
        if (other && other->hp > 0 && nt_rng_bounded(&game->rng, 6u) == 0u) {
            const float r = game->partner.aim_degrees * NT_PI / 180.0f;
            spawn_curse(game, other->x + cosf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f),
                other->y - sinf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f));
        }
    }
}

/* CrownObject (Create_0, Alarm_0, Alarm_1, Step_0). */
static void update_crown_pet(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    float speed, dist;
    if (!pl || game->players[0].crown_id < (uint8_t)NT_CROWN_DEATH) {
        game->crown_pet.active = 0u;
        return;
    }
    if (!game->crown_pet.active) {
        memset(&game->crown_pet, 0, sizeof(game->crown_pet));
        game->crown_pet.active = 1u;
        game->crown_pet.x = game->crown_pet.tx = pl->x;
        game->crown_pet.y = game->crown_pet.ty = pl->y;
        game->crown_pet.retarget = 30u;
        game->crown_pet.think = 10u;
    }
    if (pl->vx != 0.0f || pl->vy != 0.0f) game->crown_pet.pdir = atan2f(pl->vy, pl->vx);
    if (game->crown_pet.retarget) --game->crown_pet.retarget;
    if (!game->crown_pet.retarget) {
        game->crown_pet.tx = pl->x + rng_range(&game->rng, -32.0f, 32.0f);
        game->crown_pet.ty = pl->y + rng_range(&game->rng, -32.0f, 32.0f);
        game->crown_pet.retarget = (uint16_t)(10u + nt_rng_bounded(&game->rng, 40u));
    }
    dist = hypotf(game->crown_pet.tx - game->crown_pet.x, game->crown_pet.ty - game->crown_pet.y);
    if (game->crown_pet.think) --game->crown_pet.think;
    if (!game->crown_pet.think) {
        const float to = atan2f(game->crown_pet.ty - game->crown_pet.y,
            game->crown_pet.tx - game->crown_pet.x);
        bool push = false;
        float dir = 0.0f;
        game->crown_pet.think = (uint16_t)(20u + nt_rng_bounded(&game->rng, 20u));
        if (dist > 24.0f + rng_range(&game->rng, 0.0f, 48.0f) && nt_rng_bounded(&game->rng, 5u) < 4u) {
            dir = to + rng_range(&game->rng, -45.0f, 45.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.think /= 2u;
            game->crown_pet.walk = (uint16_t)(10u + nt_rng_bounded(&game->rng, 20u));
        } else if (dist < 24.0f && nt_rng_bounded(&game->rng, 5u) < 4u) {
            dir = to + NT_PI + rng_range(&game->rng, -45.0f, 45.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.walk = (uint16_t)(5u + nt_rng_bounded(&game->rng, 20u));
        } else if (nt_rng_bounded(&game->rng, 2u) == 0u) {
            dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.walk = (uint16_t)(5u + nt_rng_bounded(&game->rng, 10u));
        }
        if (push) {
            game->crown_pet.vx += cosf(dir) * 2.0f;
            game->crown_pet.vy += sinf(dir) * 2.0f;
            game->crown_pet.dir = dir;
        }
        /* Alarm_0.gml: while moving it shies from enemies and is pushed the way you head. */
        if (game->crown_pet.vx != 0.0f || game->crown_pet.vy != 0.0f) {
            size_t i;
            float best = 56.0f, ax = 0.0f, ay = 0.0f;
            for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
                const NtGameEnemy *en = &game->enemy_storage[i];
                const NtEntity *te;
                float d;
                if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (!te) continue;
                d = hypotf(game->crown_pet.x - te->x, game->crown_pet.y - te->y);
                if (d > 0.0f && d < best) {
                    best = d;
                    ax = (game->crown_pet.x - te->x) / d;
                    ay = (game->crown_pet.y - te->y) / d;
                }
            }
            game->crown_pet.vx += ax * 2.0f + cosf(game->crown_pet.pdir);
            game->crown_pet.vy += ay * 2.0f + sinf(game->crown_pet.pdir);
        }
    }
    if (game->crown_pet.walk) {
        game->crown_pet.vx += cosf(game->crown_pet.dir);
        game->crown_pet.vy += sinf(game->crown_pet.dir);
        --game->crown_pet.walk;
    }
    speed = hypotf(game->crown_pet.vx, game->crown_pet.vy);
    if (speed > 0.0f) {
        const bool far = hypotf(pl->x - game->crown_pet.x, pl->y - game->crown_pet.y) > 96.0f;
        const float cap = far ? 3.0f : 2.0f;
        float next = speed > cap ? cap : speed;
        next = next > 0.2f ? next - 0.2f : 0.0f; /* friction */
        game->crown_pet.vx *= next / speed;
        game->crown_pet.vy *= next / speed;
    }
    /* Step_0.gml: past 96 px it also walks 1 px a tick to its target (mp_potential_step). */
    dist = hypotf(game->crown_pet.tx - game->crown_pet.x, game->crown_pet.ty - game->crown_pet.y);
    if (dist > 1.0f && hypotf(pl->x - game->crown_pet.x, pl->y - game->crown_pet.y) > 96.0f) {
        const float sx = (game->crown_pet.tx - game->crown_pet.x) / dist;
        const float sy = (game->crown_pet.ty - game->crown_pet.y) / dist;
        if (!blocked(game, game->crown_pet.x + sx, game->crown_pet.y)) game->crown_pet.x += sx;
        if (!blocked(game, game->crown_pet.x, game->crown_pet.y + sy)) game->crown_pet.y += sy;
    }
    /* Collision_Wall.gml: bounce. */
    if (blocked(game, game->crown_pet.x + game->crown_pet.vx, game->crown_pet.y))
        game->crown_pet.vx = -game->crown_pet.vx;
    if (blocked(game, game->crown_pet.x, game->crown_pet.y + game->crown_pet.vy))
        game->crown_pet.vy = -game->crown_pet.vy;
    game->crown_pet.x += game->crown_pet.vx;
    game->crown_pet.y += game->crown_pet.vy;
}

static void queue_beam_prop(NtGame *game, float x0, float y0, float x1, float y1, float r, int dmg)
{
    if (game->beam_prop_count >= 12u) return;
    game->beam_props[game->beam_prop_count].x0 = x0; game->beam_props[game->beam_prop_count].y0 = y0;
    game->beam_props[game->beam_prop_count].x1 = x1; game->beam_props[game->beam_prop_count].y1 = y1;
    game->beam_props[game->beam_prop_count].r = r;
    game->beam_props[game->beam_prop_count].dmg = (int16_t)dmg;
    ++game->beam_prop_count;
}

static void update_beams(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    size_t i, e;
    for (i = 0u; i < NT_GAME_ZAP_CAPACITY; ++i) {
        NtGameZap *z = &game->zaps[i];
        if (!z->life) continue;
        if (z->hostile)
            beam_hit_player(game, z->ox, z->oy, z->x, z->y, 2.0f, "LightningCrystal");
        else
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) {
            NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            /* hurt_ticks is GML nexthurt (6 frames). */
            if (!game->enemy_used[e] || !en->active || en->dead || en->hurt_ticks) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE ||
                !segment_hits_enemy(en, te, z->ox, z->oy, z->x, z->y, 1.0f)) continue;
            spawn_weapon_fx(game, 16u, te->x, te->y, 0.0f, 0.0f, 0.0f, 10u);
            emit_sfx(game, NT_SND_sndLightningHit, NT_SFX_PLAY);
            (void)nt_game_damage_enemy(game, en->entity, 7.0f, 4.0f,
                atan2f(-(z->y - z->oy), z->x - z->ox) * 180.0f / NT_PI);
        }
        if (!z->hostile) {
            const int bi = beam_boss(game, z->ox, z->oy, z->x, z->y, 1.0f);
            queue_beam_prop(game, z->ox, z->oy, z->x, z->y, 1.0f, 7);
            if (bi >= 0 && !game->boss_storage[bi].hurt_ticks) {
                spawn_weapon_fx(game, 16u, game->boss_storage[bi].x, game->boss_storage[bi].y,
                    0.0f, 0.0f, 0.0f, 10u);
                emit_sfx(game, NT_SND_sndLightningHit, NT_SFX_PLAY);
                (void)nt_game_damage_boss(game, (size_t)bi, 7.0f);
            }
        }
        ++z->age;
        --z->life;
    }
    for (i = 0u; i < NT_GAME_LASER_CAPACITY; ++i) {
        NtGameLaser *l = &game->lasers[i];
        if (!l->life) continue;
        if (l->hostile)
            beam_hit_player(game, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 1.0f, "LaserCrystal");
        else
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) {
            const NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            if (!game->enemy_used[e] || !en->active || en->dead) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE || !segment_hits_enemy(en, te, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f)) continue;
            /* scr_projectile_generic_laser_hit: ignores i-frames. */
            (void)nt_game_damage_enemy(game, en->entity, 2.0f, 4.0f, l->angle);
        }
        if (!l->hostile) {
            const int bi = beam_boss(game, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f);
            if (bi >= 0) (void)nt_game_damage_boss(game, (size_t)bi, 2.0f);
            queue_beam_prop(game, l->x, l->y, l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f, 2);
        }
        --l->life;
    }
    /* LaserCannon: 15 frames of charge, then one laser per frame. */
    if (game->cannon_charge && pl) {
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        const float bx = pl->x + cosf(rad) * 16.0f, by = pl->y - sinf(rad) * 16.0f;
        const float r = 12.0f * (0.2f + 0.02f * (float)(15u - game->cannon_charge));
        --game->cannon_charge;
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) { /* LaserCannon/Collision_hitme.gml */
            const NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            if (!game->enemy_used[e] || !en->active || en->dead || en->hurt_ticks) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (te && te->state == NT_ENTITY_ALIVE && segment_hits_enemy(en, te, bx, by, bx, by, r))
                (void)nt_game_damage_enemy(game, en->entity, 2.0f, 4.0f, game->aim_degrees);
        }
        {
            const int bi = beam_boss(game, bx, by, bx, by, r);
            if (bi >= 0 && !game->boss_storage[bi].hurt_ticks)
                (void)nt_game_damage_boss(game, (size_t)bi, 2.0f);
            queue_beam_prop(game, bx, by, bx, by, r, 2);
        }
    } else if (game->cannon_shots && pl) {
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        --game->cannon_shots;
        emit_sfx(game, nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ?
            NT_SND_sndLaserCannonUpg : NT_SND_sndLaserCannon, NT_SFX_PLAY);
        spawn_laser(game, pl->x + cosf(rad) * 16.0f, pl->y - sinf(rad) * 16.0f, game->aim_degrees);
        game->weapon_recoil = 5.0f;
    }
}

/* scrFire.gml:528-537 (wep_smart_gun): _gunangle and gunangle turn toward instance_nearest(enemy),
   walls ignored; the 5-degree spread is applied afterwards. */
static void smart_gun_aim(NtGame *game, const NtEntity *player)
{
    float best = 1e30f, ang = game->aim_degrees;
    bool found = false;
    size_t i;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        const NtEntity *ee;
        float d;
        if (!game->enemy_used[i] || !e->active || e->dead) continue;
        ee = nt_entity_get_const(&game->entities, e->entity);
        if (!ee) continue;
        d = (ee->x - player->x) * (ee->x - player->x) + (ee->y - player->y) * (ee->y - player->y);
        if (d < best) { best = d; found = true; ang = atan2f(-(ee->y - player->y), ee->x - player->x) * 180.0f / NT_PI; }
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        float d;
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        d = (b->x - player->x) * (b->x - player->x) + (b->y - player->y) * (b->y - player->y);
        if (d < best) { best = d; found = true; ang = atan2f(-(b->y - player->y), b->x - player->x) * 180.0f / NT_PI; }
    }
    if (found) game->aim_degrees = ang;
}

static void fire_weapon_volley(NtGame *game, const NtWeaponData *weapon, NtEntity *player)
{
    if (weapon->symbol && strcmp(weapon->symbol, "wep_smart_gun") == 0) smart_gun_aim(game, player);
    {
        /* scrFire.gml: per-weapon snd_play* calls (data/nt_sound_data.c). */
        const NtWeaponSound *ws = game && weapon ? nt_weapon_sound(weapon->id) : NULL;
        size_t si;
        for (si = 0u; ws && si < 3u; ++si)
            emit_sfx(game, si == 0u && black_sword_mega(game, weapon, player) ? NT_SND_sndBlackSwordMega :
                ws->sound[si], (NtSfxMode)ws->mode[si]);
        if (ws) nt_game_camera_kick(game, game->aim_degrees, (float)ws->shift, (float)ws->shake);
    }
    if (weapon->ammo_type == 5u && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN)) {
        unsigned lb; /* scrFire.gml: one LaserBrain flash per ammo used */
        for (lb = 0u; lb < weapon->ammo_cost; ++lb)
            spawn_weapon_fx(game, 56u, player->x, player->y, 0.0f, 0.0f,
                rng_range(&game->rng, 0.0f, 360.0f), 18u);
    }
    size_t i;
    if (strcmp(weapon->projectile_symbol, "Laser") == 0 ||
        strcmp(weapon->projectile_symbol, "Lightning") == 0) {
        const bool is_light = strcmp(weapon->projectile_symbol, "Lightning") == 0;
        const float aim = game->aim_degrees;
        if (strcmp(weapon->symbol, "wep_laser_cannon") == 0) {
            game->cannon_charge = 15u;
            game->cannon_shots = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 5u : 3u;
        } else if (is_light) { /* scrFire.gml:488-501, 523-527 */
            if (strcmp(weapon->symbol, "wep_lightning_shotgun") == 0) {
                for (i = 0u; i < 8u; ++i)
                    spawn_lightning(game, player->x, player->y, aim,
                        9u + (unsigned)rng_range(&game->rng, 0.0f, 3.999f));
            } else {
                const bool smg = strcmp(weapon->symbol, "wep_lightning_smg") == 0;
                const bool rifle = strcmp(weapon->symbol, "wep_lightning_rifle") == 0;
                const float sp = smg ? 30.0f : 15.0f;
                spawn_lightning(game, player->x, player->y,
                    aim + rng_range(&game->rng, -sp, sp), rifle ? 30u : 14u);
            }
        } else if (strcmp(weapon->symbol, "wep_ultra_laser_pistol") == 0) {
            int k;
            for (k = -2; k <= 2; ++k)
                spawn_laser(game, player->x, player->y,
                    aim + (float)k * 8.0f + rng_range(&game->rng, -1.0f, 1.0f));
        } else { /* scrFire.gml:253-275 */
            const float sp = strcmp(weapon->symbol, "wep_laser_rifle") == 0 ? 3.0f :
                (strcmp(weapon->symbol, "wep_laser_minigun") == 0 ? 12.0f : 1.0f);
            spawn_laser(game, player->x, player->y, aim + rng_range(&game->rng, -sp, sp));
        }
        if (weapon->player_knockback != 0.0f) {
            const float back_rad = (aim + 180.0f) * NT_PI / 180.0f;
            player->vx += cosf(back_rad) * weapon->player_knockback;
            player->vy -= sinf(back_rad) * weapon->player_knockback;
        }
        game->weapon_recoil = weapon->recoil;
        game->shots_fired++;
        game->debug_last_shot_proj = weapon->pellets;
        game->debug_last_shot_speed = 0.0f;
        game->debug_last_shot_life = 6u;
        game->debug_last_shot_children = 0u;
        return;
    }
    if (!pool_has_room(game, weapon->pellets)) {
        game->shots_blocked_by_pool++;
        return;
    }
    {
        NtWeaponData shot = *weapon;
        size_t n = weapon->pellets;
        const char *s = weapon->symbol;
        /* scrFire.gml: Crown of Death adds one grenade. */
        if (strstr(s, "grenade_shotgun") && nt_game_has_crown(game, NT_CROWN_DEATH)) ++n;
        for (i = 0; i < n; ++i) {
            const float half = (float)(n - 1u) * 0.5f;
            float angle_offset = weapon->fan_step_deg > 0.0f && n > 1u ?
                ((float)i - half) * weapon->fan_step_deg : 0.0f;
            shot.spread_degrees = weapon->spread_degrees;
            if (strcmp(s, "wep_quadruple_machinegun") == 0) {
                static const float q[4] = {-17.0f, -7.0f, 6.0f, 17.0f};
                angle_offset = q[i & 3u];
            } else if (strcmp(s, "wep_double_flame_shotgun") == 0) {
                angle_offset = i < 7u ? -15.0f : 15.0f;
            } else if (strcmp(s, "wep_splinter_gun") == 0 ||
                       strcmp(s, "wep_golden_splinter_gun") == 0) {
                if (i >= 3u) shot.spread_degrees = 5.0f;
            } else if (strcmp(s, "wep_wave_gun") == 0) {
                /* WaveBurst: shift = sin(ammo / 2) * 16, ammo counts down from 7. */
                unsigned left = 7u;
                size_t bi;
                for (bi = 0u; bi < NT_GAME_BURST_CAPACITY; ++bi)
                    if (game->weapon_bursts[bi].active && game->weapon_bursts[bi].weapon_id == weapon->id)
                        left = game->weapon_bursts[bi].remaining;
                angle_offset = sinf((float)left * 0.5f) * 16.0f * (i ? 1.0f : -1.0f);
            } else if (strcmp(s, "wep_dragon") == 0 && i >= 2u) {
                shot.spread_degrees = 8.0f;
                angle_offset = i == 2u ? 8.0f : -8.0f;
            }
            if (!allocate_projectile(game, &shot, player, angle_offset)) return;
        }
    }
    game->debug_last_shot_proj = weapon->pellets;
    game->debug_last_shot_speed = (weapon->projectile_speed_min + weapon->projectile_speed_max) * 0.5f;
    game->debug_last_shot_life = weapon->is_melee ? 8u : 120u;
    game->debug_last_shot_children = 0u;
    if (weapon->is_melee) {
        game->player_melee_flip = game->player_melee_flip < 0 ? 1 : -1;
        spawn_weapon_fx(game, 19u, player->x, player->y, 0.0f, 0.0f, 0.0f, 12u); /* Dust */
    }
    if (weapon->player_knockback != 0.0f) {
        const float back_rad = (game->aim_degrees + 180.0f) * NT_PI / 180.0f;
        player->vx += cosf(back_rad) * weapon->player_knockback;
        player->vy -= sinf(back_rad) * weapon->player_knockback;
    }
    game->weapon_recoil = weapon->recoil;
    game->shots_fired++;
    spawn_fire_casing(game, weapon, player);
}

static void update_weapon_bursts(NtGame *game)
{
    size_t i;
    NtEntity *player;
    if (!game) return;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return;
    for (i = 0; i < NT_GAME_BURST_CAPACITY; ++i) {
        NtGameBurst *b = &game->weapon_bursts[i];
        if (!b->active || !b->remaining) continue;
        if (b->timer > 0u) { --b->timer; continue; }
        {
            const NtWeaponData *w = nt_weapon_by_id(b->weapon_id);
            if (w) fire_weapon_volley(game, w, player);
        }
        --b->remaining;
        if (b->remaining == 0u) b->active = 0u;
        else b->timer = b->interval;
    }
}

/* Timed bursts (Assault Rifle, Pop Rifle, Heavy Assault, Hyper Rifle, Assault Slugger). */
static void start_burst(NtGame *game, const NtWeaponData *weapon)
{
    size_t bi;
    if (weapon->fire_pattern != NT_WEP_PAT_BURST || weapon->burst_count <= 1u) return;
    for (bi = 0; bi < NT_GAME_BURST_CAPACITY; ++bi) {
        if (!game->weapon_bursts[bi].active) {
            game->weapon_bursts[bi].weapon_id = weapon->id;
            game->weapon_bursts[bi].remaining = (uint8_t)(weapon->burst_count - 1u);
            if (strcmp(weapon->symbol, "wep_grenade_rifle") == 0 &&
                nt_game_has_crown(game, NT_CROWN_DEATH)) /* scrFire: ammo = 3 + crown */
                ++game->weapon_bursts[bi].remaining;
            game->weapon_bursts[bi].interval = weapon->burst_interval ? weapon->burst_interval : 2u;
            game->weapon_bursts[bi].timer = game->weapon_bursts[bi].interval;
            game->weapon_bursts[bi].active = 1u;
            return;
        }
    }
}

/* scrRobotEat: ammo, or health when hurt and without Crown of Life. */
static void robot_drops(NtGame *game, const NtEntity *player, unsigned count)
{
    unsigned i;
    for (i = 0u; i < count; ++i) {
        const float x = player->x + rng_range(&game->rng, -8.0f, 8.0f);
        const float y = player->y + rng_range(&game->rng, -8.0f, 8.0f);
        if (game->player_max_hp > 0.0f && !nt_game_has_crown(game, NT_CROWN_LIFE) &&
            rng_range(&game->rng, 0.0f, game->player_max_hp) > (float)player->hp) {
            (void)add_pickup_typed(game, NT_PICKUP_HEALTH, x, y, 14.0f, 0u, 2, 0u);
        } else {
            const uint8_t at = decide_ammo_type(game, true);
            (void)add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 14.0f, 0u,
                (int16_t)nt_game_ammo_pickup_amount(game, at), at);
        }
    }
}

/* scrFire.gml:22-30, Steroids Throne Butt: chance to get back ammo for the weapon just fired. */
static void steroids_refund(NtGame *game, const NtWeaponData *weapon)
{
    uint16_t amount;
    if (game->player_race_id != NT_RACE_STEROIDS ||
        !nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ||
        weapon->ammo_type < 1u || weapon->ammo_type > 5u) return;
    amount = nt_game_ammo_pickup_amount(game, weapon->ammo_type);
    if (amount == 0u || nt_rng_bounded(&game->rng, amount) >= weapon->ammo_cost) return;
    if (!(nt_rng_bounded(&game->rng, 2u) == 0u || game->secondary_reload_frames != 0u)) return;
    if (nt_rng_bounded(&game->rng, 3u) >= 2u) return;
    grant_ammo_amount(game, weapon->ammo_type, (uint16_t)((amount + 1u) / 2u));
}

static void try_fire(NtGame *game)
{
    const NtWeaponData *weapon = current_weapon(game);
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    NtPlayerState *ps = &game->players[0];
    bool auto_fire;
    if (!player) return;
    /* Crystal cannot fire while Shield is active; Chicken cannot fire while unarmed. */
    if (ps->active && (ps->unarmed ||
        (ps->race_id == NT_RACE_CRYSTAL && game->input.ability_held))) return;
    /* Y.V. Pop-Pop (scrPowers.gml:132-173). */
    if (ps->active && ps->race_id == NT_RACE_VENUZ && game->input.ability_pressed &&
        weapon && !game->reload_frames) {
        const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
        const unsigned count = tb ? 4u : 2u;
        const unsigned bonus = nt_game_has_ultra(game, NT_RACE_VENUZ, 2u) ? (tb ? 2u : 1u) : 0u;
        const bool free_ammo = game->debug_map_active || game->debug_run_godmode;
        const uint16_t cost = (uint16_t)(weapon->ammo_cost * count);
        /* scrYVCanPopPop: needs an ammo type, and not these three. */
        const bool can_pop = weapon->ammo_type != 0u && !(weapon->symbol &&
            (strcmp(weapon->symbol, "wep_energy_sword") == 0 ||
             strcmp(weapon->symbol, "wep_energy_screwdriver") == 0 ||
             strcmp(weapon->symbol, "wep_jackhammer") == 0));
        if (!can_pop) {
            emit_sfx(game, NT_SND_sndMutant6No, NT_SFX_PLAY);
        } else if (!free_ammo && (weapon->ammo_type >= 6u || game->ammo[weapon->ammo_type] < cost)) {
            emit_sfx(game, NT_SND_sndEmpty, NT_SFX_PLAY);
        } else if (pool_has_room(game, (size_t)weapon->pellets * (count + bonus))) {
            const float kr = game->aim_degrees * NT_PI / 180.0f;
            unsigned vi;
            float spd;
            for (vi = 0u; vi < bonus; ++vi) fire_weapon_volley(game, weapon, player); /* Back 2 Bizniz */
            player->vx -= cosf(kr) * 8.0f;
            player->vy += sinf(kr) * 8.0f;
            for (vi = 0u; vi < count; ++vi) {
                fire_weapon_volley(game, weapon, player);
                start_burst(game, weapon);
            }
            spd = hypotf(player->vx, player->vy);
            if (spd > 14.0f) { player->vx *= 14.0f / spd; player->vy *= 14.0f / spd; }
            if (!free_ammo) game->ammo[weapon->ammo_type] -= cost;
            game->reload_frames = (uint16_t)(weapon->reload_frames * (tb ? 3u : 2u));
            if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u))
                game->reload_frames = (uint16_t)(game->reload_frames * 0.7f); /* Ima Gun God */
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 10u;
            ++ps->ability_uses;
            if (bonus) spawn_weapon_fx(game, 32u, player->x, player->y, 0.0f, 0.0f, 0.0f, 16u); /* sprMoney */
            return;
        }
    }
    /* Robot Eat Weapon (scrPowers.gml:174-217 + scrRobotEat). */
    if (ps->active && ps->race_id == NT_RACE_ROBOT && game->input.ability_pressed &&
        weapon && game->secondary_weapon_id != 0u) {
        const bool was_gold = weapon->is_golden;
        const bool was_cursed = game->primary_cursed != 0u;
        const bool has_rads = weapon->rad_cost > 0u;
        const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
        int next_idx = weapon_index_by_id(game->secondary_weapon_id);
        if (next_idx >= 0) {
            game->weapon_index = (size_t)next_idx;
            game->secondary_weapon_id = 0u;
            game->primary_cursed = game->secondary_cursed;
            game->secondary_cursed = 0u;
            game->reload_frames = 0u;
            game->secondary_reload_frames = 0u;
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 12u;
            ++ps->ability_uses;
            ++game->events.uniq; /* EATEN */
            /* scr_weapon_is_hyper: Hyper Launcher, Rifle and Slugger. */
            if (weapon->name && strncmp(weapon->name, "HYPER", 5u) == 0)
                game->events.flags |= NT_EV_HYPER_EATEN;
            spawn_weapon_fx(game, 31u, player->x, player->y, 0.0f, 0.0f, 0.0f, 15u); /* sprRobotEat */
            spawn_weapon_fx(game, 16u, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u); /* Smoke */
            if (was_gold) robot_drops(game, player, tb ? 5u : 4u);
            /* Regurgitate: 43% of an extra chest. */
            if (nt_game_has_ultra(game, NT_RACE_ROBOT, 2u) && nt_rng_bounded(&game->rng, 100u) < 43u) {
                NtPickupType ct;
                if (nt_game_has_crown(game, NT_CROWN_LOVE)) ct = NT_PICKUP_AMMO_CHEST;
                else if (rng_range(&game->rng, 0.0f, game->player_max_hp) > (float)player->hp &&
                         nt_rng_bounded(&game->rng, 3u) < 2u) ct = NT_PICKUP_HEALTH_CHEST;
                else ct = nt_rng_bounded(&game->rng, 3u) == 0u ? NT_PICKUP_WEAPON_CHEST : NT_PICKUP_AMMO_CHEST;
                (void)add_pickup_typed(game, ct, player->x, player->y, 16.0f, 0u, 0, 0u);
            }
            robot_drops(game, player, tb ? 2u : 1u);
            if (has_rads) (void)nt_game_spawn_rads(game, player->x, player->y, 15u);
            if (was_cursed) {
                /* scr_hit_self(7): ignores invulnerability frames. */
                const uint16_t saved = game->player_invulnerability_ticks;
                game->player_invulnerability_ticks = 0u;
                (void)nt_game_damage_player(game, 7.0f, 0.0f);
                if (game->player_invulnerability_ticks < saved) game->player_invulnerability_ticks = saved;
            }
            return;
        }
    }
    /* Steroids Dual Wield (Player/Step_0.gml:418-440): fire secondary weapon on L hold. */
    if (ps->active && ps->race_id == NT_RACE_STEROIDS &&
        (game->input.ability_pressed || game->input.ability_held) &&
        game->secondary_weapon_id != 0u && !game->secondary_reload_frames) {
        const NtWeaponData *sec = nt_weapon_by_id(game->secondary_weapon_id);
        if (sec && (game->debug_map_active || game->debug_run_godmode ||
            (sec->ammo_type < 6u && game->ammo[sec->ammo_type] >= sec->ammo_cost)) &&
            pool_has_room(game, sec->pellets)) {
            {
                /* The volley sets weapon_recoil: move that kick to the second gun. */
                const float kick = game->weapon_recoil;
                fire_weapon_volley(game, sec, player);
                game->secondary_recoil = game->weapon_recoil;
                game->weapon_recoil = kick;
            }
            start_burst(game, sec);
            if (!game->debug_map_active && !game->debug_run_godmode && sec->ammo_type < 6u)
                game->ammo[sec->ammo_type] -= sec->ammo_cost;
            game->secondary_reload_frames = sec->reload_frames;
            steroids_refund(game, sec);
        }
    }
    if (!weapon || game->reload_frames) return;
    /* Steroids passive (scrPlayerFiring.gml:39): all weapons fire automatically while held! */
    auto_fire = weapon->automatic || (game->player_race_id == NT_RACE_STEROIDS);
    if (!(game->input.fire_pressed || (auto_fire && game->input.fire_held))) return;
    {
        const bool free_ammo = game->debug_map_active || game->debug_run_godmode ||
            (ps->active && ps->gun_warrant_ticks > 0u); /* Fish Gun Warrant (GenCont/Destroy_0.gml:31) */
        if (!free_ammo && (weapon->ammo_type >= 6 ||
            game->ammo[weapon->ammo_type] < weapon->ammo_cost)) {
            if (game->input.fire_pressed) {
                emit_sfx(game, NT_SND_sndEmpty, NT_SFX_PLAY); /* scrEmpty.gml:20 */
                if (weapon->ammo_type >= 1u && weapon->ammo_type <= 5u)
                    nt_game_popup(game, game->ammo[weapon->ammo_type] > 0u ? NT_POPUP_LOW_AMMO : NT_POPUP_EMPTY,
                        weapon->ammo_type, 0);
            }
            return;
        }
        if (!pool_has_room(game, weapon->pellets)) {
            game->shots_blocked_by_pool++;
            return;
        }
        fire_weapon_volley(game, weapon, player);
        if (!free_ammo)
            game->ammo[weapon->ammo_type] -= weapon->ammo_cost;
        steroids_refund(game, weapon);
    }
    game->reload_frames = weapon->reload_frames;
    /* Y.V. Ultra A: Ima Gun God (Player/Step_0.gml:475): +40% fire rate! */
    if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u) && game->reload_frames > 1u)
        game->reload_frames = (uint16_t)(game->reload_frames * 0.71f);
    start_burst(game, weapon);
}

static void ai_pre_update(NtEntityWorld *world, const NtEntity *entity, void *context);

void nt_game_init(NtGame *game, uint32_t seed)
{
    NtEntityOps ops;
    if (!game) return;
    memset(game, 0, sizeof(*game));
    nt_entity_world_init(&game->entities);
    game->entities.pre_update = ai_pre_update;
    ops.update = player_update; ops.draw = player_draw; ops.destroy = player_destroy;
    (void)nt_entity_register_type(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER, ops);
    game->player = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER);
    if (game->player.index != UINT16_MAX) {
        NtEntity *p = nt_entity_get(&game->entities, game->player);
        p->hp = (int16_t)nt_base_character.max_hp;
        game->player_max_hp = nt_base_character.max_hp;
        game->player_last_hp = nt_base_character.max_hp;
        game->player_melee_flip = 1;
    }
    (void)nt_pool_init(&game->projectile_pool, game->projectile_storage,
        game->projectile_generations, game->projectile_used,
        NT_GAME_PROJECTILE_CAPACITY, sizeof(game->projectile_storage[0]));
    (void)nt_ring_init(&game->decor_ring, game->decor_storage,
        NT_GAME_DECOR_CAPACITY, sizeof(game->decor_storage[0]));
    (void)nt_pool_init(&game->pickup_pool, game->pickup_storage,
        game->pickup_generations, game->pickup_used, NT_GAME_PICKUP_CAPACITY,
        sizeof(game->pickup_storage[0]));
    (void)nt_pool_init(&game->portal_pool, game->portal_storage,
        game->portal_generations, game->portal_used, NT_GAME_PORTAL_CAPACITY,
        sizeof(game->portal_storage[0]));
    (void)nt_pool_init(&game->rad_pool, game->rad_storage,
        game->rad_generations, game->rad_used, NT_GAME_RAD_CAPACITY,
        sizeof(game->rad_storage[0]));
    nt_game_reset_progression(game, seed ^ 0x51A7BEEFu);
    game->current_area_id = 1;
    (void)nt_pool_init(&game->enemy_pool, game->enemy_storage,
        game->enemy_generations, game->enemy_used, NT_GAME_ENEMY_CAPACITY,
        sizeof(game->enemy_storage[0]));
    (void)nt_pool_init(&game->boss_pool, game->boss_storage,
        game->boss_generations, game->boss_used, NT_GAME_BOSS_CAPACITY,
        sizeof(game->boss_storage[0]));
    (void)nt_ring_init(&game->corpse_ring, game->corpse_storage,
        NT_GAME_CORPSE_CAPACITY, sizeof(game->corpse_storage[0]));
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    nt_rng_seed(&game->rng, seed);
    game->aim_degrees = 0.0f;
    game->player_animation_state = NT_GAME_STATE_IDLE;
    nt_game_set_character(game, 1u); /* Fish default + populates players[0], active_player_count=1 */
    /* Starting bullets: 3x pickup amount (120 for Fish, 96 for non-Fish; scrAmmoInit.gml:105-128). */
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    game->ammo[2] = 0;
}

static size_t find_weapon_index_by_id(uint16_t weapon_id)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == weapon_id) return i;
    return 0u;
}

void nt_game_set_character(NtGame *game, uint8_t race_id)
{
    const NtPlayableCharacter *ch;
    NtPlayerState *ps;
    NtEntity *player;
    if (!game) return;
    if (!nt_playable_character_by_id(race_id)) race_id = 1u;
    ch = nt_playable_character_by_id(race_id);
    if (!ch) return;
    game->player_race_id = ch->race_id;
    game->active_player_count = 1u;
    memset(game->players, 0, sizeof(game->players));
    ps = &game->players[0];
    ps->active = 1u;
    ps->race_id = ch->race_id;
    ps->max_hp = ch->max_hp;
    ps->max_speed = ch->max_speed;
    ps->accuracy = ch->accuracy;
    ps->reload_scale = ch->reload_scale;
    ps->starter_weapon_id = ch->starter_weapon_id;
    ps->starter_bwep_id = ch->starter_bwep_id;
    ps->ability_is_hold = ch->ability_is_hold;
    ps->ability_state = NT_ABILITY_READY;
    ps->rogue_ammo = (ch->race_id == NT_RACE_ROGUE) ? 1u : 0u;
    ps->rogue_ammo_max = (ch->race_id == NT_RACE_ROGUE) ? 3u : 0u;
    game->player_max_hp = (float)ch->max_hp +
        (nt_game_has_mutation(game, NT_MUT_RHINO_SKIN) ? 4.0f : 0.0f);
    game->player_last_hp = game->player_max_hp;
    player = nt_entity_get(&game->entities, game->player);
    if (player) player->hp = (int16_t)game->player_max_hp;
    game->weapon_index = find_weapon_index_by_id(ch->starter_weapon_id);
    game->secondary_weapon_id = ch->starter_bwep_id;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    game->reload_frames = 0u;
    game->secondary_reload_frames = 0u;
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
}

const NtPlayerState *nt_game_player_state(const NtGame *game, uint8_t player_index)
{
    if (!game || player_index >= NT_MAX_PLAYERS) return NULL;
    return &game->players[player_index];
}

size_t nt_game_format_ability_hud(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtPlayerState *ps;
    const NtPlayableCharacter *ch;
    const char *label;
    const char *state_txt;
    int n;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!game) return 0u;
    ps = &game->players[0];
    ch = nt_playable_character_by_id(game->player_race_id);
    if (!ch) return 0u;
    label = english ? ch->active_label_en : ch->active_label_es;
    if (ch->race_id == NT_RACE_ROGUE) {
        n = snprintf(out, out_size, "L: %s %u/%u",
            label, (unsigned)ps->rogue_ammo, (unsigned)ps->rogue_ammo_max);
    } else {
        if (ps->ability_state == NT_ABILITY_ACTIVE)
            state_txt = english ? "ACTIVE" : "ACTIVA";
        else if (ps->ability_state == NT_ABILITY_COOLDOWN)
            state_txt = english ? "WAIT" : "ESPERA";
        else if (ps->ability_state == NT_ABILITY_EMPTY)
            state_txt = english ? "EMPTY" : "VACIA";
        else
            state_txt = english ? "READY" : "LISTA";
        n = snprintf(out, out_size, "L: %s [%s]", label, state_txt);
    }
    return (n > 0 && (size_t)n < out_size) ? (size_t)n : strlen(out);
}
