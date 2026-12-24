/* Bosses: Throne II, the van, the Captain and the boss dispatcher.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* Van/Collision_enemy: floor(meleedamage * 0.1) to whatever it drives through. */
static void van_run_over(NtGame *game, const NtGameBoss *b)
{
    size_t i;
    if (game->debug_map_active || ((unsigned)b->image_index % 2u) != 0u) return;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *e;
        if (!game->enemy_used[i] || !en->active || en->dead) continue;
        e = nt_entity_get(&game->entities, en->entity);
        if (e && boss_point_in_hitbox(b, e->x, e->y, 6.0f))
            (void)nt_game_damage_enemy(game, en->entity, 2.0f, 0.0f, 0.0f);
    }
}

static void big_guardian_burst(NtGame *game, float x, float y)
{
    /* BigGuardianBullet/Destroy_0: 4 x (7 + loops) GuardianBullets, speed 2 + 0.5 n. */
    const unsigned count = 7u + (unsigned)game->want_boss_loops;
    float ang = rng_range(&game->rng, 0.0f, 360.0f), spd = 2.0f;
    unsigned r, s;
    clear_walls_box(game, x, y, 32.0f);
    emit_sfx(game, NT_SND_sndBigBallExplo, NT_SFX_PLAY);
    if (game->current_area_id == 7) throne_want_statue(game, x, y, 40.0f);
    for (r = 0u; r < 4u; ++r) {
        for (s = 0u; s < count; ++s) {
            (void)queue_hostile_projectile(game, x, y, ang, spd, 5.0f, 14u);
            ang += 360.0f / (float)count;
        }
        spd += 0.5f;
    }
    nt_game_add_screenshake(game, 5.0f);
    (void)nt_game_spawn_enemy_drop(game, "Bandit", x, y, nt_rng_next(&game->rng));
}

/* GenCont/Destroy_0 + scrCampfireMenuCreate(true): fire out, the other mutants dead. */
static void throne2_campfire(NtGame *game, float x, float y)
{
    static const float fixed[4][2] = {{0.0f, -32.0f}, {0.0f, 32.0f}, {40.0f, 0.0f}, {-40.0f, 0.0f}};
    static const uint8_t fixed_race[4] = {NT_RACE_FISH, NT_RACE_CRYSTAL, NT_RACE_EYES, NT_RACE_MELTING};
    unsigned race, k;
    game->throne2_state = 1u;
    game->throne2_ticks = 0u;
    game->camp_off_x = x; game->camp_off_y = y;
    game->camp_dead_mask = 0u;
    for (race = 1u; race <= 12u; ++race) {
        float cx = x, cy = y, a, d, step;
        int fi = -1;
        if (race == game->player_race_id) continue;
        for (k = 0u; k < 4u; ++k)
            if (fixed_race[k] == race) fi = (int)k;
        if (fi >= 0) {
            cx += fixed[fi][0]; cy += fixed[fi][1];
        } else {
            a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            d = (32.0f + rng_range(&game->rng, 0.0f, 32.0f) +
                rng_range(&game->rng, 0.0f, 64.0f) * rng_range(&game->rng, 0.0f, 1.0f)) * 2.0f;
            for (step = 0.0f; step < d && !blocked(game, cx + cosf(a) * 4.0f, cy - sinf(a) * 4.0f); step += 4.0f) {
                cx += cosf(a) * 4.0f; cy -= sinf(a) * 4.0f;
            }
        }
        a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        d = 64.0f + (float)nt_rng_bounded(&game->rng, 65u);
        for (step = 0.0f; step < d && !blocked(game, cx + cosf(a) * 4.0f, cy - sinf(a) * 4.0f); step += 4.0f) {
            cx += cosf(a) * 4.0f; cy -= sinf(a) * 4.0f;
        }
        game->camp_dead[race - 1u].x = cx;
        game->camp_dead[race - 1u].y = cy;
        game->camp_dead_mask = (uint8_t)1u;
    }
}

/* Corpse/Alarm_0 on the campfire: the last IDPD corpse raises Nuclear Throne II. */
static void step_throne2(NtGame *game)
{
    if (game->throne2_state == 1u) {
        if (game->throne2_ticks < 45u) {
            ++game->throne2_ticks;
        } else if (nt_game_logical_enemies(game) == 0u && nt_game_live_portals(game) == 0u) {
            const NtEntity *pl = nt_game_player(game);
            game->throne2_x = game->portal_candidate_valid ? game->portal_candidate_x :
                (pl ? pl->x : game->camp_off_x);
            game->throne2_y = game->portal_candidate_valid ? game->portal_candidate_y :
                (pl ? pl->y - 96.0f : game->camp_off_y);
            game->throne2_state = 2u;
            game->throne2_ticks = 68u; /* 27 frames at image_speed 0.4 */
            emit_sfx(game, NT_SND_sndNothing2Appear, NT_SFX_PLAY);
        }
    } else if (game->throne2_state == 2u && game->throne2_ticks > 0u && --game->throne2_ticks == 0u) {
        game->throne2_state = 3u;
        (void)nt_game_spawn_boss(game, NT_BOSS_NOTHING2, game->throne2_x, game->throne2_y,
            game->want_boss_loops);
        nt_game_add_screenshake(game, 10.0f);
    }
    if (game->throne2_state == 1u || game->throne2_state == 2u)
        game->portal_candidate_delay = 30u; /* no exit portal while the Throne is due */
}

static void update_boss_nothing2(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Nothing2: alarm0 picks a walk, alarm1 attacks, turn = side, charge = flip. */
    const float tdir = pl ? atan2f(-(pl->y - b->y), pl->x - b->x) * 180.0f / NT_PI : b->aim_deg;

    nt_game_add_screenshake(game, 0.0f);
    if (b->alarm0 > 0u && --b->alarm0 == 0u) {
        b->alarm0 = 30u;
        b->walk_ticks = 60u;
        if (pl) {
            b->move_dir = tdir + (50.0f + rng_range(&game->rng, 0.0f, 20.0f)) * (float)b->charge;
            if (nt_rng_bounded(&game->rng, 10u) == 0u) b->charge = -b->charge;
        } else {
            b->move_dir = rng_range(&game->rng, 0.0f, 360.0f);
        }
    }
    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        const unsigned loops = (unsigned)b->loops;
        bool keep_delay = false;
        b->alarm1 = 10u;
        if (pl && b->attack_mode == 1u) {
            ++b->shots_fired;
            emit_sfx(game, NT_SND_sndBigBallFire, NT_SFX_PLAY);
            b->aim_deg = tdir + (30.0f + rng_range(&game->rng, 0.0f, 10.0f)) * (float)b->turn;
            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg,
                5.0f + rng_range(&game->rng, 0.0f, 1.0f), 12.0f, 21u);
            b->turn = (int8_t)(-b->turn);
            if (b->shots_fired >= 2u + loops) {
                b->shots_fired = 0u;
                b->alarm1 += 100u;
                b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
                keep_delay = true;
            }
        } else if (pl && b->attack_mode == 2u) {
            const unsigned cnt = 10u + loops;
            unsigned k;
            b->x += cosf(tdir * NT_PI / 180.0f) * 1.5f;
            b->y -= sinf(tdir * NT_PI / 180.0f) * 1.5f;
            for (k = 0u; k < cnt; ++k) {
                (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg, 8.0f, 5.0f, 32u);
                b->aim_deg += 360.0f / (float)cnt;
            }
            b->walk_ticks = 0u;
            if (b->shots_fired == 0u) emit_sfx(game, NT_SND_sndExploGuardianFire, NT_SFX_PLAY);
            ++b->shots_fired;
            b->alarm1 = 2u;
            if (b->shots_fired == 15u + loops * 5u) {
                b->shots_fired = 0u;
                b->alarm1 += 40u;
                b->aim_deg = rng_range(&game->rng, 0.0f, 360.0f);
                b->attack_mode = nt_rng_bounded(&game->rng, 2u) ? 3u : 1u;
                keep_delay = true;
            }
        } else if (pl && b->attack_mode == 3u) {
            const unsigned cnt = 4u + loops;
            float ang = rng_range(&game->rng, 0.0f, 360.0f);
            unsigned k;
            emit_sfx(game, NT_SND_sndNothing2Ball, NT_SFX_PLAY);
            for (k = 0u; k < cnt; ++k) {
                (void)queue_hostile_projectile(game, b->x, b->y, ang,
                    4.0f + rng_range(&game->rng, 0.0f, 6.0f), 12.0f, 31u);
                ang += 360.0f / (float)cnt;
            }
            b->turn = (int8_t)(-b->turn);
            b->shots_fired = 0u;
            b->alarm1 += 90u;
            b->attack_mode = (uint8_t)(1u + nt_rng_bounded(&game->rng, 3u));
            keep_delay = true;
        }
        if (!keep_delay && b->max_hp > 0)
            b->alarm1 = (uint16_t)ceilf((float)b->alarm1 / (2.0f - (float)b->hp / (float)b->max_hp));
    }
    { /* Other_10: speed 1.5 + motion_add(walkdir, 4), else 0.5 */
        const float cur = hypotf(b->vx, b->vy);
        float ux = cur > 0.01f ? b->vx / cur : 0.0f, uy = cur > 0.01f ? b->vy / cur : 0.0f;
        if (b->walk_ticks > 0u) {
            --b->walk_ticks;
            b->vx = ux * 1.5f + cosf(b->move_dir * NT_PI / 180.0f) * 4.0f;
            b->vy = uy * 1.5f - sinf(b->move_dir * NT_PI / 180.0f) * 4.0f;
        } else {
            b->vx = ux * 0.5f;
            b->vy = uy * 0.5f;
        }
    }
    boss_move_with_walls(game, b, false);
    b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
}

/* Van/Other_10 + Collision_Wall: the whole mskVan box destroys walls as it moves; wallbreak = 24 GML walls
   (16 px), which is 6 of the port's 32 px tiles. Once spent, or once the doors open, drivespeed drops 1 per step. */
static void van_drive(NtGame *game, NtGameBoss *b)
{
    float nx;
    int tx, ty;
    if (b->phase >= 2u || b->bounces == 0u)
        b->vx = fabsf(b->vx) <= 1.0f ? 0.0f : b->vx - (b->vx > 0.0f ? 1.0f : -1.0f);
    if (b->vx == 0.0f) return;
    nx = b->x + b->vx;
    if (nx < (float)NT_GAME_TILE_SIZE ||
        (game->map_width && nx > (float)(game->map_width - 1u) * NT_GAME_TILE_SIZE)) {
        b->vx = 0.0f;
        return;
    }
    if (game->map_width && game->map_height) {
        for (ty = (int)floorf((b->y - 22.0f) / NT_GAME_TILE_SIZE);
             ty <= (int)floorf((b->y + 21.0f) / NT_GAME_TILE_SIZE); ++ty)
            for (tx = (int)floorf((nx - 37.0f) / NT_GAME_TILE_SIZE);
                 tx <= (int)floorf((nx + 36.0f) / NT_GAME_TILE_SIZE); ++tx) {
                if (tx < 0 || ty < 0 || tx >= (int)game->map_width || ty >= (int)game->map_height ||
                    game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] != NT_TILE_WALL) continue;
                clear_walls_box(game, (float)tx * NT_GAME_TILE_SIZE + 16.0f,
                    (float)ty * NT_GAME_TILE_SIZE + 16.0f, 16.0f);
                if (b->bounces > 0u) --b->bounces;
            }
    }
    b->x = nx;
}

static void update_boss_van(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* Van/Step_0 + Alarm_0..3 + Collision_Wall:
       phase 0 = driving & breaking walls (meleedamage 20)
       phase 1 = decelerating (sprVanDeactivate, meleedamage 0)
       phase 2 = doors open (can_hq = 1 for 45 ticks, deploys 3+loops Grunt + Shielder, press A near Van -> 106-1!)
       phase 3 = deactivated (sprVanDeactivated, can_hq = 0) */
    if (b->loops > 2u && b->phase <= 1u) { /* freak: Smoke + BlueFlame every step */
        NtGameShell *puff = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (puff) {
            memset(puff, 0, sizeof(*puff));
            puff->x = b->x + rng_range(&game->rng, -32.0f, 32.0f);
            puff->y = b->y + rng_range(&game->rng, -32.0f, 32.0f);
            puff->life_frames = 12u;
            puff->bullet_hit = 19u;
        }
        (void)queue_hostile_projectile(game, b->x + rng_range(&game->rng, -32.0f, 32.0f),
            b->y + rng_range(&game->rng, -32.0f, 32.0f), 0.0f, 0.0f, 2.0f, 33u);
    }
    van_drive(game, b);
    if (b->phase == 0u) {
        b->anim_slot = 0u; /* sprVanDrive; Van/Draw_0 never swaps in spr_hurt, it only flashes */
        if (pl && !game->debug_map_active && boss_point_in_hitbox(b, pl->x, pl->y, 8.0f)) {
            game->damage_source = nt_boss_by_id(b->boss_id)->gml_name;
            (void)nt_game_damage_player(game, 20.0f, b->facing_right ? 0.0f : 180.0f);
        }
        if (b->alarm0 > 0u && --b->alarm0 == 0u) {
            b->phase = 1u;
            b->alarm1 = 10u;
        }
    } else if (b->phase == 1u) {
        b->anim_slot = 5u; /* sprVanDeactivate; still moving until Alarm_1 */
        if (b->alarm1 > 0u && --b->alarm1 == 0u) {
            /* Van/Alarm_1.gml: from loop 3 the van is a "freak" one and just blows up. */
            if (b->loops > 2u && !game->debug_map_active) {
                (void)nt_game_damage_boss(game, (size_t)(b - game->boss_storage), 100000.0f);
                return;
            }
            /* Van/Alarm_1.gml:15-33: 3 + loops Grunts and an escort, then the boarding window. */
            unsigned g, gcnt = 3u + (unsigned)b->loops;
            const float dx_back = b->facing_right ? -36.0f : 36.0f;
            b->phase = 2u;
            b->alarm2 = 35u; /* Alarm_2 (15) + Alarm_3 (20): can_hq stays on */
            if (!game->debug_map_active) {
                for (g = 0u; g < gcnt && nt_game_live_enemies(game) < 24u; ++g) {
                    (void)nt_game_spawn_enemy(game, "Grunt",
                        b->x + dx_back, b->y + rng_range(&game->rng, -12.0f, 12.0f), nt_rng_next(&game->rng));
                }
                {
                    static const char *const elite[3] = { "EliteGrunt", "EliteInspector", "EliteShielder" };
                    const bool basic = nt_rng_bounded(&game->rng, 2u) == 0u;
                    const char *escort = basic ?
                        (nt_rng_bounded(&game->rng, 2u) ? "Inspector" : "Shielder") :
                        elite[nt_rng_bounded(&game->rng, 3u)];
                    const unsigned escorts = (basic ? 1u : 0u) + (unsigned)b->loops;
                    for (g = 0u; g < escorts && nt_game_live_enemies(game) < 24u; ++g)
                        (void)nt_game_spawn_enemy(game, escort, b->x + dx_back, b->y, nt_rng_next(&game->rng));
                }
            }
        }
    } else if (b->phase == 2u) {
        b->anim_slot = 5u; /* doors open */
        if (pl && b->loops <= 2u && hypotf(pl->x - b->x, pl->y - b->y) <= 44.0f) {
            game->van_can_board = 1u; /* only while standing on it */
        }
        if (b->alarm2 > 0u && --b->alarm2 == 0u) {
            b->phase = 3u;
        }
    } else {
        b->anim_slot = 6u; /* sprVanDeactivated */
    }
    if (b->hurt_ticks >= 3u) b->anim_slot = (uint8_t)(b->anim_slot + 40u); /* image_index < 1.5: white fog */
}

bool nt_game_try_board_van(NtGame *game)
{
    size_t i;
    const NtEntity *pl;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead || b->boss_id != NT_BOSS_VAN) continue;
        if (b->phase == 2u && b->loops <= 2u && hypotf(pl->x - b->x, pl->y - b->y) <= 44.0f) {
            /* Player/Collision_Van.gml: the HQ can be tried once per run. */
            if (game->tried_hq) {
                (void)nt_game_damage_boss(game, i, 100000.0f);
                return true;
            }
            game->tried_hq = 1u;
            game->van_boarded = 1u;
            game->van_can_board = 0u;
            if (game->current_area_id != 106) game->secret_portal_area = 106; /* IDPD HQ 106-1 */
            b->active = 0u; /* adapted: the Van leaves without its death blasts */
            {
                NtHandle bh = {(uint16_t)i, game->boss_generations[i]};
                (void)nt_pool_release(&game->boss_pool, bh);
            }
            kill_all_enemies_for_secret_portal(game);
            (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_IDPD, pl->x, pl->y, false);
            game->portal_active = true;
            game->portal_x = pl->x;
            game->portal_y = pl->y;
            return true;
        }
    }
    return false;
}

void nt_game_trigger_secret_event(NtGame *game, NtSecretEventKind kind, float x, float y)
{
    if (!game) return;
    switch (kind) {
    case NT_SEVENT_CAN_OASIS:
        game->can_oasis = 1u;
        (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, x, y, 0u);
        break;
    case NT_SEVENT_PIZZA_ENTRANCE:
        game->secret_portal_area = 102;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_CAR_VENUS:
        game->secret_portal_area = 103;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_PROTO_STATUE:
        game->secret_portal_area = 100;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_ICE_FLOWER:
        /* IceFlower/Step_0.gml:4-18: removes Last Wish, +1 skillpoint, opens Portal to 105 Jungle! */
        game->mutations[NT_MUT_LAST_WISH] = 0u;
        ++game->skillpoints;
        game->secret_portal_area = 105;
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_NORMAL, x, y, false);
        game->portal_active = true; game->portal_x = x; game->portal_y = y;
        break;
    case NT_SEVENT_VENUZ_TV:
        /* VenuzTV/Destroy_0.gml:16-23: YungCuz starts crying (sprCuzCry, sndCuzCryNew). */
        if (game->cuz_active && !game->cuz_crying)
            emit_sfx(game, NT_SND_sndCuzCryNew, NT_SFX_PLAY);
        game->cuz_crying = 1u;
        break;
    case NT_SEVENT_THRONE_STATUE:
        /* ThroneStatue/Destroy_0.gml:5-7: repeat(1 + loops) spawn Guardian! */
        {
            uint32_t n, total = 1u + (game->want_boss_loops > 3u ? 3u : game->want_boss_loops);
            for (n = 0u; n < total; ++n)
                (void)nt_game_spawn_enemy(game, "Guardian", x + 4.0f * (float)n, y, nt_rng_next(&game->rng));
        }
        break;
    default:
        break;
    }
}

static void update_boss_last(NtGame *game, NtGameBoss *b, const NtEntity *pl)
{
    /* objects/Last: phases 0 idle, 1 dash (Alarm_4), 2 warp out (Alarm_3),
       3 spin with one of two patterns (Alarm_2), 4 warp in (Alarm_5: LastBall). */
    const float tdir = pl ? atan2f(-(pl->y - b->y), pl->x - b->x) * 180.0f / NT_PI : b->aim_deg;

    if (b->alarm1 > 0u && --b->alarm1 == 0u) {
        if (!pl) {
            b->alarm1 = 30u;
        } else {
            const float dist = hypotf(pl->x - b->x, pl->y - b->y);
            b->facing_right = (pl->x >= b->x) ? 1u : 0u;
            if (!b->intro_done || (nt_rng_bounded(&game->rng, 3u) == 0u &&
                (enemy_line_blocked(game, b->x, b->y, pl->x, pl->y) ||
                 (dist > 90.0f && nt_rng_bounded(&game->rng, 2u) == 0u)))) {
                b->intro_done = 1u;
                b->phase = 1u;
                emit_sfx(game, NT_SND_sndLastMeleeCharge, NT_SFX_PLAY);
                b->charge = 0;
                b->aim_deg = tdir;
                b->alarm4 = 10u;
            } else if ((dist > 120.0f && nt_rng_bounded(&game->rng, 2u) == 0u) ||
                nt_rng_bounded(&game->rng, 4u) == 0u) {
                b->phase = 2u;
                b->alarm3 = 17u;
            } else {
                b->phase = 3u;
                b->attack_mode = (uint8_t)nt_rng_bounded(&game->rng, 2u);
                emit_sfx(game, b->attack_mode ? NT_SND_sndLastPattern2 : NT_SND_sndLastPattern1, NT_SFX_PLAY);
                b->aim_deg = tdir + (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f) *
                    rng_range(&game->rng, 10.0f, 25.0f);
                b->ammo = 30u;
                b->alarm2 = 8u;
                b->alarm5 = 47u;
            }
        }
    }
    if (b->alarm4 > 0u && --b->alarm4 == 0u) {
        if (b->charge == 0) {
            /* The blast is Last's own: it must not hurt him. */
            const int32_t hp = b->hp;
            nt_game_spawn_explosion_typed(game, b->x, b->y, NT_EXPLO_POPO);
            b->hp = hp;
            b->hurt_ticks = 0u;
            b->charge = 1;
            b->alarm4 = 10u;
            emit_sfx(game, NT_SND_sndLastMelee, NT_SFX_PLAY);
            b->aim_deg = tdir + rng_range(&game->rng, -15.0f, 15.0f);
        } else if (b->charge == 1) {
            b->charge = -1;
            b->vx = 0.0f; b->vy = 0.0f;
            b->alarm5 = 12u;
        }
    }
    if (b->alarm3 > 0u && --b->alarm3 == 0u) {
        if (pl) {
            unsigned tries;
            for (tries = 0u; tries < 40u; ++tries) {
                const float wx = pl->x + rng_range(&game->rng, -160.0f, 160.0f);
                const float wy = pl->y + rng_range(&game->rng, -160.0f, 160.0f);
                if (hypotf(wx - pl->x, wy - pl->y) > 80.0f && hypotf(wx - b->x, wy - b->y) > 60.0f &&
                    !blocked(game, wx, wy)) {
                    b->x = wx; b->y = wy;
                    break;
                }
            }
        }
        clear_walls_box(game, b->x, b->y, 32.0f);
        b->phase = 4u;
        b->alarm5 = 20u;
        emit_sfx(game, NT_SND_sndLastTeleport, NT_SFX_PLAY);
    }
    if (b->alarm2 > 0u && --b->alarm2 == 0u && b->ammo > 0u) {
        if (b->attack_mode == 0u) {
            unsigned k;
            b->ammo = b->ammo > 4u ? (uint16_t)(b->ammo - 4u) : 0u;
            emit_sfx(game, NT_SND_sndGruntFire, NT_SFX_PLAY);
            b->alarm2 = 4u;
            b->aim_deg += 9.0f;
            for (k = 0u; k < 4u; ++k) {
                const float a = b->aim_deg + 90.0f * (float)k;
                (void)queue_hostile_projectile(game, b->x, b->y, a, 4.0f, 3.0f, 9u);
                (void)queue_hostile_projectile(game, b->x, b->y, -a, 4.0f, 3.0f, 9u);
            }
        } else {
            const float r = b->aim_deg * NT_PI / 180.0f;
            float spread;
            --b->ammo;
            b->alarm2 = 2u;
            emit_sfx(game, NT_SND_sndGruntFire, NT_SFX_PLAY);
            if (b->alarm5 > 0u) ++b->alarm5;
            spread = (float)b->ammo * 5.0f + 16.0f;
            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg - spread, 12.0f, 3.0f, 9u);
            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg - spread * 0.5f, 12.0f, 3.0f, 9u);
            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg + spread * 0.5f, 12.0f, 3.0f, 9u);
            (void)queue_hostile_projectile(game, b->x, b->y, b->aim_deg + spread, 12.0f, 3.0f, 9u);
            if (!blocked(game, b->x - cosf(r) * 0.5f, b->y + sinf(r) * 0.5f)) { /* recoil */
                b->x -= cosf(r) * 0.5f;
                b->y += sinf(r) * 0.5f;
            }
        }
    }
    if (b->alarm5 > 0u && --b->alarm5 == 0u) {
        if (b->phase == 4u && pl && !game->last_ball_active) {
            const float a = atan2f(-(pl->y - b->y), pl->x - b->x);
            game->last_ball_active = 1u;
            emit_sfx(game, NT_SND_sndLastTeleportShoot, NT_SFX_PLAY);
            emit_sfx(game, NT_SND_sndBigBallFire, NT_SFX_PLAY);
            game->last_ball_x = b->x;
            game->last_ball_y = b->y;
            game->last_ball_vx = cosf(a) * 6.0f;
            game->last_ball_vy = -sinf(a) * 6.0f;
            b->facing_right = (pl->x >= b->x) ? 1u : 0u;
        }
        b->charge = 0;
        b->phase = 0u;
        b->vx = 0.0f; b->vy = 0.0f;
        /* alarm[1] = 10 + (hp / max_hp) * 15 */
        b->alarm1 = (uint16_t)(10 + (b->hp > 0 && b->max_hp > 0 ? (b->hp * 15) / b->max_hp : 0));
    }
    if (b->charge == 1) {
        const float r = b->aim_deg * NT_PI / 180.0f;
        b->vx = cosf(r) * 14.0f;
        b->vy = -sinf(r) * 14.0f;
        boss_move_with_walls(game, b, false);
        if (pl && !game->debug_map_active && boss_point_in_hitbox(b, pl->x, pl->y, 10.0f)) {
            game->damage_source = nt_boss_by_id(b->boss_id)->gml_name;
            (void)nt_game_damage_player(game, 10.0f, b->aim_deg);
        }
    }
    if (b->hurt_ticks > 0u) b->anim_slot = 2u;
    else if (b->phase == 1u) b->anim_slot = b->charge == 1 ? 1u : 5u; /* sprLastDash : sprLastDashStart */
    else if (b->phase == 2u || b->phase == 4u) b->anim_slot = 6u; /* sprLastWarpOut */
    else if (b->phase == 3u) b->anim_slot = 4u; /* sprLastSpin */
    else b->anim_slot = 0u; /* sprLastIdle */
}

static bool find_open_boss_floor(const NtGame *game, float ref_x, float ref_y,
    float min_d, float max_d, float *out_x, float *out_y)
{
    uint16_t gx, gy;
    float best_in_range_score = 1.0e30f, bx = ref_x, by = ref_y;
    bool found = false;
    if (!game || !game->tiles || !game->map_width || !game->map_height || !out_x || !out_y) return false;
    for (gy = 1u; gy + 1u < game->map_height; ++gy) {
        for (gx = 1u; gx + 1u < game->map_width; ++gx) {
            float fx, fy, d, score;
            if (game->tiles[(size_t)gy * game->map_width + gx] != NT_TILE_FLOOR) continue;
            fx = (float)gx * NT_GAME_TILE_SIZE + 16.0f;
            fy = (float)gy * NT_GAME_TILE_SIZE + 16.0f;
            d = hypotf(fx - ref_x, fy - ref_y);
            if (d < 48.0f) continue;
            score = (d >= min_d && d <= max_d) ? fabsf(d - 0.5f * (min_d + max_d)) : (1000.0f + fabsf(d - min_d));
            if (score < best_in_range_score) {
                best_in_range_score = score;
                bx = fx; by = fy;
                found = true;
            }
        }
    }
    *out_x = bx; *out_y = by;
    return found;
}

/* WantBoss/Step_0.gml:15-20: rad chests (enemies in the port) must be gone for CanOasis. */
static bool rad_chest_alive(const NtGame *game)
{
    size_t i;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (!game->enemy_used[i] || !e->active || e->dead || !e->source) continue;
        if (strcmp(e->source->name, "RadChest") == 0 || strcmp(e->source->name, "RadChestBig") == 0 ||
            strcmp(e->source->name, "RadMaggotChest") == 0) return true;
    }
    return false;
}

/* WantBoss/Alarm_0: CanSpawnBoss on walls 100..124 px away, seen, next to a floor. */
static bool find_bandit_wall(NtGame *game, float px, float py, float *ox, float *oy)
{
    unsigned n = 0u;
    int tx, ty;
    for (ty = 0; ty < (int)game->map_height; ++ty)
        for (tx = 0; tx < (int)game->map_width; ++tx) {
            const float x = (float)tx * (float)NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
            const float y = (float)ty * (float)NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
            const float d = hypotf(x - px, y - py);
            const float back = d > 0.0f ? (d - (float)NT_GAME_TILE_SIZE) / d : 0.0f;
            if (d <= 100.0f || d >= 124.0f || !blocked(game, x, y)) continue;
            if (blocked(game, x + 16.0f, y) && blocked(game, x - 16.0f, y) &&
                blocked(game, x, y + 16.0f) && blocked(game, x, y - 16.0f)) continue;
            if (enemy_line_blocked(game, px, py, px + (x - px) * back, py + (y - py) * back)) continue;
            if (nt_rng_bounded(&game->rng, ++n) == 0u) { *ox = x; *oy = y; }
        }
    return n != 0u;
}

static void update_want_boss(NtGame *game, const NtEntity *pl)
{
    /* WantBoss/Step_0.gml:9-23 + Alarm_0.gml:
       every desert level: enemies above the threshold + all chests opened -> CanOasis -> BanditBoss.
       The threshold is 0.98, or 0.90 in 1-3, where dropping below it also summons him after 120 ticks. */
    size_t live, pi;
    bool last_sub;
    float threshold;
    if (!game || !game->want_boss_active) return;
    live = nt_game_live_enemies(game);
    if (live == 0u && game->want_boss_initial_enemies == 0u) {
        game->want_boss_active = 0u;
    game->lil_hunter_wait = 0u;
        return;
    }
    last_sub = !(game->current_area_id == 1 && game->current_subarea < 3u);
    threshold = (float)game->want_boss_initial_enemies * (last_sub ? 0.90f : 0.98f);
    if (game->current_area_id == 1 && !game->can_oasis && (float)live > threshold) {
        bool unopened_chest = false;
        for (pi = 0u; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
            if (game->pickup_used[pi] && game->pickup_storage[pi].active &&
                is_chest_pickup(game->pickup_storage[pi].type)) {
                unopened_chest = true;
                break;
            }
        }
        if (!unopened_chest && game->opened_chest_count > 0u && pl && !rad_chest_alive(game)) {
            float sx = pl->x + 112.0f, sy = pl->y;
            (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 160.0f, &sx, &sy);
            (void)find_bandit_wall(game, pl->x, pl->y, &sx, &sy); /* WantBoss/Alarm_0: from a Wall (CanSpawnBoss) */
            game->can_oasis = 1u;
            game->want_boss_active = 0u;
    game->lil_hunter_wait = 0u;
            clear_walls_radius(game, sx, sy, 36.0f, false);
            (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, sx, sy, game->want_boss_loops);
            return;
        }
    }
    if ((float)live <= threshold || live == 0u) {
        if (!last_sub) {
            game->want_boss_active = 0u; /* Lost hope for the Oasis: no Big Bandit outside 1-3 */
            return;
        }
        if (game->want_boss_timer > 0u) --game->want_boss_timer;
        if (game->want_boss_timer == 0u && pl) {
            float sx = pl->x + 112.0f, sy = pl->y;
            (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 160.0f, &sx, &sy);
            (void)find_bandit_wall(game, pl->x, pl->y, &sx, &sy);
            clear_walls_radius(game, sx, sy, 36.0f, false);
            (void)nt_game_spawn_boss(game, NT_BOSS_BANDIT, sx, sy, game->want_boss_loops);
            if (game->want_boss_count > 1u) {
                --game->want_boss_count;
                game->want_boss_timer = 15u;
            } else {
                game->want_boss_active = 0u;
    game->lil_hunter_wait = 0u;
                game->want_boss_count = 0u;
            }
        }
    }
}

/* LastBall: damage 12; on hitting anything it opens the walls and throws 8 rings of 10 bullets. */
static void update_last_ball(NtGame *game, const NtEntity *pl)
{
    float nx, ny, base;
    bool hit_player;
    unsigned ring, k;
    if (!game->last_ball_active) return;
    nx = game->last_ball_x + game->last_ball_vx;
    ny = game->last_ball_y + game->last_ball_vy;
    hit_player = pl && !game->debug_map_active && hypotf(pl->x - nx, pl->y - ny) <= 16.0f;
    if (!hit_player && !blocked(game, nx, ny)) {
        game->last_ball_x = nx;
        game->last_ball_y = ny;
        return;
    }
    game->last_ball_active = 0u;
    emit_sfx(game, NT_SND_sndBigBallExplo, NT_SFX_PLAY);
    if (hit_player) {
        game->damage_source = "Last";
        (void)nt_game_damage_player(game, 12.0f,
            atan2f(-game->last_ball_vy, game->last_ball_vx) * 180.0f / NT_PI);
    }
    clear_walls_box(game, game->last_ball_x, game->last_ball_y, 32.0f);
    base = rng_range(&game->rng, 0.0f, 360.0f);
    for (ring = 0u; ring < 8u; ++ring)
        for (k = 0u; k < 10u; ++k)
            (void)queue_hostile_projectile(game, game->last_ball_x, game->last_ball_y,
                base + 36.0f * (float)k, 4.0f + 0.6f * (float)ring, 3.0f, 9u);
}

/* The knockback of a blast carries a boss out of it, as fast as its Other_10.gml speed cap
   allows (friction 0.4 afterwards). Fixed bosses ignore it, as their own events reset speed. */
static void boss_apply_push(NtGame *game, NtGameBoss *b)
{
    float cap, speed, left;
    if (b->push_x == 0.0f && b->push_y == 0.0f) return;
    switch (b->boss_id) {
    case NT_BOSS_BANDIT: cap = b->charge > 0 ? 5.0f : 3.0f; break;
    case NT_BOSS_SCRAP: cap = b->sleeping == 1u ? 0.0f : 3.0f; break;
    case NT_BOSS_LIL_HUNTER: cap = 4.0f; break;
    case NT_BOSS_FROG_QUEEN: cap = 1.5f + (float)b->loops * 0.5f; break;
    case NT_BOSS_HYPER_CRYSTAL: cap = 1.5f; break;
    case NT_BOSS_HOSTILE_HORROR: cap = 4.5f; break;
    case NT_BOSS_LAST: cap = 3.0f; break;
    default: cap = 0.0f; break; /* Nothing, Nothing II, Van, Technomancer */
    }
    speed = hypotf(b->push_x, b->push_y);
    if (cap <= 0.0f || speed <= 0.0f) { b->push_x = b->push_y = 0.0f; return; }
    if (speed > cap) { b->push_x *= cap / speed; b->push_y *= cap / speed; speed = cap; }
    if (!blocked(game, b->x + b->push_x, b->y)) b->x += b->push_x; else b->push_x = 0.0f;
    if (!blocked(game, b->x, b->y + b->push_y)) b->y += b->push_y; else b->push_y = 0.0f;
    left = speed > 0.4f ? (speed - 0.4f) / speed : 0.0f;
    b->push_x *= left;
    b->push_y *= left;
}

static void update_bosses(NtGame *game)
{
    step_throne2(game);
    size_t i;
    const NtEntity *pl = nt_game_player(game);
    if (!game) return;
    game->van_can_board = 0u;
    update_last_ball(game, pl);
    if (game->cuz_active) step_cuz(game);
    /* WantVan/Step_0.gml: few enemies left and canspawn (an IDPD died). */
    if (game->want_van_active && game->want_van_canspawn && pl && nt_game_live_enemies(game) <=
            (size_t)game->want_van_enemies * game->want_van_pct / 100u) {
        float vx = pl->x + 112.0f, vy = pl->y;
        (void)find_open_boss_floor(game, pl->x, pl->y, 96.0f, 120.0f, &vx, &vy);
        (void)nt_game_portal_spawn(game, NT_PORTAL_VAN_SPAWN, vx, vy, false);
        game->want_van_canspawn = 0u;
        if (game->want_van_remaining > 1u) {
            --game->want_van_remaining;
            game->want_van_enemies = (uint16_t)nt_game_live_enemies(game);
            game->want_van_pct = (uint8_t)(20u + nt_rng_bounded(&game->rng, 41u));
        } else {
            game->want_van_active = 0u;
            game->want_van_remaining = 0u;
        }
    }
    update_want_boss(game, pl);
    update_want_lil_hunter(game, pl);
    update_popo_revive(game);
    step_revive_areas(game);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        const NtBossData *bd;
        if (!game->boss_used[i] || !b->active) continue;
        bd = nt_boss_by_id(b->boss_id);
        game->acting_source = bd ? bd->gml_name : NULL;
        if (b->dead) {
            b->image_index += 0.4f;
            b->anim_slot = (b->boss_id == NT_BOSS_SCRAP && b->dead_ticks > 1u) ? 31u : 3u;
            if (b->boss_id == NT_BOSS_TECHNOMANCER) b->anim_slot = (uint8_t)(20u + b->phase);
            if (b->boss_id == NT_BOSS_NOTHING) { /* NothingDeath/Step_0 + Alarm_0 */
                b->anim_slot = b->dead_ticks > 20u ? 23u : 24u;
                if (b->dead_ticks == 21u) b->image_index = 0.0f;
                if (b->dead_ticks > 25u && b->dead_ticks % 3u == 0u)
                    nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -80.0f, 80.0f),
                        b->y + rng_range(&game->rng, -50.0f, 70.0f),
                        nt_rng_bounded(&game->rng, 3u) ? NT_EXPLO_NORMAL : NT_EXPLO_GREEN);
                if (b->dead_ticks == 20u) {
                    unsigned ek;
                    emit_sfx(game, NT_SND_sndExplosionXL, NT_SFX_PLAY);
                    emit_sfx(game, NT_SND_sndNothingDeath2, NT_SFX_PLAY);
                    for (ek = 0u; ek < 12u; ++ek) /* GML 30; pool budget */
                        nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -80.0f, 80.0f),
                            b->y + rng_range(&game->rng, -50.0f, 70.0f),
                            ek % 3u == 2u ? NT_EXPLO_GREEN : NT_EXPLO_NORMAL);
                    spawn_ground_flames(game, b->x, b->y, 20u);
                    (void)nt_game_spawn_rads(game, b->x, b->y, 200u); /* 20 BigRad */
                }
                /* NothingDeath/Alarm_0: with a generator left standing you take the throne. */
                if (b->dead_ticks == 20u && !game->debug_map_active && game->throne_generators_broken < 4u)
                    win_begin(game, NT_WIN_THRONE, NT_WIN_SEAT, b->x, b->y + 8.0f, 900u);
                if (b->dead_ticks == 1u) /* NothingDeath/Alarm_1 */
                    if (!game->debug_map_active && game->win_state == NT_WIN_NONE) {
                    (void)nt_game_portal_spawn(game, NT_PORTAL_BIG, b->x + 16.0f, b->y + 16.0f, false);
                    game->portal_active = true;
                    game->portal_x = b->x + 16.0f;
                    game->portal_y = b->y + 16.0f;
                }
            }
            if (b->boss_id == NT_BOSS_SCRAP && b->dead_ticks > 0u) {
                /* BigDogExplo/Step_0 + Alarm_0: 50 ticks of random blasts, then the big one. */
                if (nt_rng_bounded(&game->rng, 8u) == 0u) {
                    nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -24.0f, 24.0f),
                        b->y + rng_range(&game->rng, -24.0f, 24.0f), NT_EXPLO_NORMAL);
                    if (nt_rng_bounded(&game->rng, 4u) == 0u)
                        nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -12.0f, 12.0f),
                            b->y + rng_range(&game->rng, -12.0f, 12.0f), NT_EXPLO_SMALL);
                }
                if (b->dead_ticks == 1u) {
                    unsigned ek;
                    for (ek = 0u; ek < 32u; ++ek) {
                        nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -32.0f, 32.0f),
                            b->y + rng_range(&game->rng, -32.0f, 32.0f), NT_EXPLO_SMALL);
                        nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -48.0f, 48.0f),
                            b->y + rng_range(&game->rng, -48.0f, 48.0f), NT_EXPLO_NORMAL);
                    }
                    for (ek = 0u; ek < 20u; ++ek)
                        spawn_ground_flames(game, b->x + rng_range(&game->rng, -64.0f, 64.0f),
                            b->y + rng_range(&game->rng, -64.0f, 64.0f), 1u);
                    emit_sfx(game, NT_SND_sndExplosionXL, NT_SFX_PLAY);
                    for (ek = 0u; ek < 6u; ++ek) {
                        NtGameCorpse *piece = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                        const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                        const float s = rng_range(&game->rng, 10.0f, 16.0f);
                        if (!piece) break;
                        memset(piece, 0, sizeof(*piece));
                        piece->x = b->x; piece->y = b->y;
                        piece->vx = cosf(a) * s; piece->vy = -sinf(a) * s;
                        piece->name = "ScrapBoss";
                        piece->frame_count = 6u;
                        piece->image_index = (float)ek;
                        piece->still = nt_rng_bounded(&game->rng, 2u) ? 2u : 1u; /* xscale -1 */
                        piece->active = 1u;
                        /* Corpse/Create_0 alarm[0] = 90, then the portal at the piece. */
                        game->portal_candidate_valid = true;
                        game->portal_candidate_x = piece->x;
                        game->portal_candidate_y = piece->y;
                        game->portal_candidate_delay = 90u;
                        game->portal_candidate_corpse_index =
                            (uint8_t)(piece - game->corpse_storage);
                    }
                    b->active = 0u; /* corpse = false: only the pieces remain */
                }
            }
            if (b->boss_id == NT_BOSS_LIL_HUNTER) {
                lilhunter_step_death(game, b);
                /* LilHunterDie: sprLilHunterHurt, image_angle = direction - 90, Smoke each step. */
                b->anim_slot = 30u;
                if (b->dead_ticks > 1u)
                    spawn_weapon_fx(game, 19u, b->x, b->y, 0.0f, 0.0f, 0.0f, 10u);
                else {
                    /* Destroy: a Corpse with sprLilHunterDead stays. */
                    NtGameCorpse *body = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                    if (body) {
                        memset(body, 0, sizeof(*body));
                        body->x = b->x; body->y = b->y;
                        body->name = "LilHunterDead";
                        body->frame_count = 3u;
                        body->active = 1u;
                    }
                    b->active = 0u;
                    b->dead_ticks = 0u;
                    continue;
                }
            }
            if (b->boss_id == NT_BOSS_NOTHING2 && b->dead_ticks > 0u) { /* Nothing2Death */
                b->anim_slot = 3u;
                if (b->dead_ticks > 5u && nt_rng_bounded(&game->rng, 3u) == 0u) {
                    static const NtExplosionKind kinds[3] = {NT_EXPLO_NORMAL, NT_EXPLO_GREEN, NT_EXPLO_SMALL};
                    nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -100.0f, 100.0f),
                        b->y + rng_range(&game->rng, -100.0f, 100.0f), kinds[nt_rng_bounded(&game->rng, 3u)]);
                }
                if (b->dead_ticks == 1u) {
                    unsigned ek;
                    emit_sfx(game, NT_SND_sndNothingDeath2, NT_SFX_PLAY);
                    emit_sfx(game, NT_SND_sndExplosionL, NT_SFX_PLAY);
                    emit_sfx(game, NT_SND_sndNothing2Dead, NT_SFX_PLAY);
                    for (ek = 0u; ek < 30u; ++ek)
                        nt_game_spawn_explosion_typed(game, b->x + rng_range(&game->rng, -64.0f, 64.0f),
                            b->y + rng_range(&game->rng, -50.0f, 50.0f), NT_EXPLO_GREEN);
                    (void)nt_game_spawn_rads_ex(game, b->x, b->y, 100u, 0.0f, 0.0f, true, false, 0u);
                    for (ek = 0u; ek < 5u; ++ek) {
                        NtGameCorpse *part = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                        const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                        const float s = rng_range(&game->rng, 10.0f, 16.0f);
                        if (!part) break;
                        memset(part, 0, sizeof(*part));
                        part->x = b->x; part->y = b->y;
                        part->vx = cosf(a) * s; part->vy = -sinf(a) * s;
                        part->name = "Nothing2Part";
                        part->frame_count = 5u;
                        part->image_index = (float)ek;
                        part->still = 1u;
                        part->active = 1u;
                    }
                    if (!game->debug_map_active) {
                        (void)nt_game_portal_spawn(game, NT_PORTAL_BIG, b->x, b->y, false);
                        game->portal_active = true;
                        game->portal_x = b->x;
                        game->portal_y = b->y;
                    }
                    b->active = 0u;
                }
            }
            if (b->boss_id == NT_BOSS_FROG_QUEEN) { /* FrogQueenDeath */
                b->anim_slot = 23u;
                if (b->dead_ticks == 1u) {
                    const float a0 = rng_range(&game->rng, 0.0f, 360.0f);
                    unsigned k;
                    emit_sfx(game, NT_SND_sndBallMamaDead2, NT_SFX_PLAY);
                    spawn_acid_streaks(game, b->x, b->y, a0, 40u, 9.0f); /* GML 80; ring budget */
                    for (k = 0u; k < 80u; ++k)
                        (void)queue_hostile_projectile(game, b->x, b->y, a0 + 4.5f * (float)k, 4.0f, 2.0f, 4u);
                    for (k = 0u; k < 4u; ++k)
                        clear_walls_box(game, b->x + (k & 1u ? 32.0f : -32.0f), b->y + (k & 2u ? 32.0f : -32.0f), 32.0f);
                    /* FrogQueenDeath/Other_7: a Corpse with the grey sprFrogQueenDead stays. */
                    {
                        NtGameCorpse *body = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
                        if (body) {
                            memset(body, 0, sizeof(*body));
                            body->x = b->x; body->y = b->y;
                            body->name = "FrogQueenDead";
                            body->frame_count = 3u;
                            body->active = 1u;
                            game->portal_candidate_valid = true;
                            game->portal_candidate_x = b->x;
                            game->portal_candidate_y = b->y;
                            game->portal_candidate_delay = 30u;
                            game->portal_candidate_corpse_index =
                                (uint8_t)(body - game->corpse_storage);
                        }
                    }
                    b->active = 0u;
                    b->dead_ticks = 0u;
                    continue;
                }
            }
            if (b->dead_ticks > 0u) --b->dead_ticks;
            continue;
        }
        if (b->hurt_ticks > 0u) --b->hurt_ticks;
        if (b->wkick > 0u) --b->wkick;
        if (b->boss_id == NT_BOSS_VAN && b->phase == 0u) van_run_over(game, b);
        if (game->debug_map_active && game->debug_boss_frozen) continue;
        /* BecomeNothing: drawimg is held (0, then 1) until Alarm_6; update_boss_nothing steps it itself. */
        if (!(b->boss_id == NT_BOSS_NOTHING && b->phase == 2u)) b->image_index += 0.4f;
        if (pl) {
            const float dx = pl->x - b->x;
            const float dy = pl->y - b->y;
            if (b->boss_id != NT_BOSS_VAN && b->boss_id != NT_BOSS_LIL_HUNTER) /* set by their own events */
                b->facing_right = (dx >= 0.0f) ? 1u : 0u;
            if (b->boss_id != NT_BOSS_SCRAP && b->boss_id != NT_BOSS_BANDIT && b->boss_id != NT_BOSS_HYPER_CRYSTAL &&
                b->boss_id != NT_BOSS_LIL_HUNTER)
                b->aim_deg = atan2f(-dy, dx) * 180.0f / NT_PI;
            if (bd && bd->contact_damage > 0u && !game->debug_map_active &&
                b->boss_id != NT_BOSS_BANDIT && !(b->boss_id == NT_BOSS_VAN && b->phase != 0u) &&
                !b->sleeping && b->z >= -8.0f &&
                boss_point_in_hitbox(b, pl->x, pl->y, 6.0f)) {
                nt_game_set_death_cause(game, bd->name_en);
                game->damage_source = bd->gml_name;
                (void)nt_game_damage_player(game, (float)bd->contact_damage,
                    atan2f(-dy, dx) * 180.0f / NT_PI);
            }
        }
        const size_t queued_before = game->pending_hostile_projectile_count;
        if (b->boss_id == NT_BOSS_BANDIT) {
            update_boss_bandit(game, b, pl);
        } else if (b->boss_id == NT_BOSS_SCRAP) {
            update_boss_scrap(game, b, pl);
        } else if (b->boss_id == NT_BOSS_LIL_HUNTER) {
            update_boss_lilhunter(game, b, pl);
        } else if (b->boss_id == NT_BOSS_FROG_QUEEN) {
            update_boss_frog_queen(game, b, pl);
        } else if (b->boss_id == NT_BOSS_HYPER_CRYSTAL) {
            update_boss_hyper_crystal(game, b, pl);
        } else if (b->boss_id == NT_BOSS_TECHNOMANCER) {
            update_boss_technomancer(game, b, pl);
        } else if (b->boss_id == NT_BOSS_NOTHING) {
            update_boss_nothing(game, b, pl);
        } else if (b->boss_id == NT_BOSS_NOTHING2) {
            update_boss_nothing2(game, b, pl);
        } else if (b->boss_id == NT_BOSS_VAN) {
            update_boss_van(game, b, pl);
        } else if (b->boss_id == NT_BOSS_LAST) {
            update_boss_last(game, b, pl);
        } else {
            b->anim_slot = b->hurt_ticks > 0u ? 2u : 0u;
            if (b->alarm0 > 0u) --b->alarm0;
            if (b->alarm1 > 0u) --b->alarm1;
            if (b->alarm2 > 0u) --b->alarm2;
            if (b->alarm3 > 0u) --b->alarm3;
        }
        if (!b->dead) boss_apply_push(game, b);
        if (game->pending_hostile_projectile_count > queued_before)
            emit_sfx(game, boss_fire_sound(b->boss_id), NT_SFX_PLAY);
    }
}

bool nt_game_debug_boss_room_start(NtGame *game, uint8_t boss_id, uint32_t seed)
{
    unsigned x, y;
    const uint16_t width = NT_GAME_DEBUG_CELL_W;
    const uint16_t height = NT_GAME_DEBUG_CELL_H;
    const NtBossData *bd;
    if (!game) return false;
    boss_id = (uint8_t)(boss_id % (uint8_t)NT_BOSS_COUNT);
    bd = nt_boss_by_id(boss_id);
    if (!bd) return false;
    memset(game->debug_tiles, NT_TILE_WALL, sizeof(game->debug_tiles));
    for (y = 1u; y + 1u < height; ++y)
        for (x = 1u; x + 1u < width; ++x)
            game->debug_tiles[(size_t)y * width + x] = NT_TILE_FLOOR;
    game->debug_map_active = 0u;
    nt_game_set_level(game, game->debug_tiles, width, height, 3u, 6u);
    game->debug_map_active = 1u;
    game->debug_boss_room_active = 1u;
    game->debug_boss_id = boss_id;
    game->debug_enemy_name = bd->gml_name;
    game->debug_dummy_x = 0.0f;
    game->debug_dummy_y = 0.0f;
    nt_game_reseed(game, seed);
    (void)nt_game_spawn_boss(game, boss_id, 11.5f * (float)NT_GAME_TILE_SIZE,
        6.0f * (float)NT_GAME_TILE_SIZE, 0u);
    return true;
}

size_t nt_game_format_boss_debug_indicator(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtBossData *bd;
    const NtGameBoss *b;
    int written;
    if (!game || !out || !out_size) return 0u;
    out[0] = '\0';
    bd = nt_boss_by_id(game->debug_boss_id);
    if (!bd) return 0u;
    b = nt_game_active_boss(game);
    written = snprintf(out, out_size, "%s %u/%u HP:%ld/%ld",
        english ? bd->name_en : bd->name_es,
        (unsigned)(game->debug_boss_id + 1u), (unsigned)NT_BOSS_COUNT,
        (long)(b ? b->hp : 0), (long)(b ? b->max_hp : bd->base_hp));
    return written > 0 ? (size_t)written : 0u;
}
