/* Enemy guns, damage and death.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* Enemy Draw_0.gml: the gun, pushed back by wkick. */
static void draw_enemy_gun(const DrawDispatch *dispatch, const NtGameEnemy *enemy,
    const NtEntity *entity, NtGameDrawState state)
{
    if (enemy->source && !((strcmp(enemy->source->name, "MeleeBandit") == 0 ||
        strcmp(enemy->source->name, "JungleAssassin") == 0) && enemy->rage == 2u)) {
        const char *en = enemy->source->name;
        const char *wep_spr = NULL;
        bool use_melee_flip = false;
        if (strcmp(en, "MeleeBandit") == 0 || strcmp(en, "JungleAssassin") == 0) { wep_spr = "sprPipe"; use_melee_flip = true; }
        else if (strcmp(en, "Bandit") == 0) wep_spr = "sprBanditGun"; /* Jock draws none */
        else if (strcmp(en, "Sniper") == 0) wep_spr = "sprSniperGun";
        else if (strcmp(en, "Gator") == 0) wep_spr = "sprShotgun";
        else if (strcmp(en, "BuffGator") == 0) wep_spr = "sprBuffGatorFlakCannon";
        else if (strcmp(en, "Raven") == 0) wep_spr = "sprRavenGun";
        else if (strcmp(en, "Grunt") == 0) wep_spr = "sprPopoGun";
        else if (strcmp(en, "EliteGrunt") == 0) wep_spr = "sprElitePopoGun";
        else if (strcmp(en, "Inspector") == 0) wep_spr = "sprPopoSlugger";
        else if (strcmp(en, "EliteInspector") == 0) { wep_spr = "sprEnergyBaton"; use_melee_flip = true; }
        else if (strcmp(en, "Shielder") == 0) wep_spr = "sprPopoHeavyGun";
        else if (strcmp(en, "EliteShielder") == 0) wep_spr = "sprPopoPlasmaMinigun";
        else if (strcmp(en, "JungleBandit") == 0) wep_spr = "sprJungleBanditGun";
        else if (strcmp(en, "Molefish") == 0) wep_spr = "sprMolefishGun";
        else if (strcmp(en, "Molesarge") == 0) wep_spr = "sprMolesargeGun";
        else if (strcmp(en, "Necromancer") == 0) wep_spr = "sprNecrogun";
        else if (strcmp(en, "PopoFreak") == 0) wep_spr = "sprPopoFreakGun";
        if (wep_spr) {
            dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, wep_spr,
                state,
                entity->x - cosf(enemy->gun_angle * NT_PI / 180.0f) * (float)enemy->wkick,
                entity->y + sinf(enemy->gun_angle * NT_PI / 180.0f) * (float)enemy->wkick,
                enemy->gun_angle + enemy->weapon_angle_offset,
                (float)(use_melee_flip ? enemy->weapon_flip : enemy->facing * enemy->weapon_flip));
        }
    }
}

static void enemy_draw(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    DrawDispatch *dispatch = (DrawDispatch *)context;
    const NtEntity *entity = nt_entity_get_const(world, handle);
    const NtGameEnemy *enemy = enemy_from_entity_const(dispatch ? dispatch->game : NULL, entity);
    NtGameDrawState state;
    if (!dispatch || !dispatch->draw || !entity || !enemy ||
        enemy->cull_state == NT_CULL_FROZEN) return;
    const NtGame *game = dispatch->game;
    /* Bandit/Draw_0.gml:4-8: aiming up (gunangle <= 180) puts the gun behind the body. */
    const float gun_norm = fmodf(fmodf(enemy->gun_angle, 360.0f) + 360.0f, 360.0f);
    const bool gun_behind = gun_norm > 0.0f && gun_norm <= 180.0f;
    state = (NtGameDrawState)enemy->animation_state;
    if (enemy->flight_phase > 0u && enemy->source && strcmp(enemy->source->name, "Raven") == 0) {
        const char *fspr = enemy->flight_phase == 1u ? "sprRavenLift" :
            (enemy->flight_phase == 2u ? "sprRavenFly" : "sprRavenLand");
        dispatch->draw(dispatch->user, NT_GAME_DRAW_RAVEN_FLIGHT, fspr, state,
            entity->x, entity->y + enemy->flight_z,
            enemy->facing < 0 ? 180.0f : 0.0f, enemy->image_index);
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, "sprRavenGun",
            state, entity->x, entity->y + 2.0f + enemy->flight_z,
            enemy->gun_angle, (float)enemy->facing);
        return;
    }
    if (enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0 && enemy->flight_phase == 2u)
        return; /* BigMaggotBurrow/Other_7.gml:5: visible = 0 while underground. */
    if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
        return; /* BecomeTurret is invisible while underground (BecomeTurret.yy visible=false). */
    {
        const char *draw_name = enemy->source ? enemy->source->name : "Maggot";
        /* SnowBot/Collision_Car.gml:12-23: red Car uses sprSnowBotRedCarLift/Walk/Hurt/Throw. */
        if (enemy->source && strcmp(enemy->source->name, "SnowBotCar") == 0 && enemy->variant == 1u)
            draw_name = "SnowBotRedCar";
        /* Bandit/Create_0.gml:23,34-39: 10% at Halloween; snow bandits win in City. */
        if (game->halloween && game->current_area_id != 5 && strcmp(draw_name, "Bandit") == 0 &&
            (enemy->drop_seed >> 8) % 10u == 0u)
            draw_name = "SpookyBandit";
        float image = enemy->image_index;
        NtGameDrawState body_state = state;
        const bool dog = strcmp(draw_name, "DogGuardian") == 0;
        if (enemy->anim_extra_ticks) { /* plays once */
            body_state = NT_GAME_STATE_EXTRA;
            image = (float)((dog ? 8u : 10u) - enemy->anim_extra_ticks) * 0.4f;
        } else if (dog && enemy->rage == 2u && enemy->alarm2_ticks > 8u) {
            body_state = NT_GAME_STATE_EXTRA; /* DogGuardian/Other_10.gml: rising half */
            image = 0.0f;
        } else if (is_fake_corpse(enemy)) {
            body_state = NT_GAME_STATE_TELL; /* sprMeleeFake / sprJungleAssassinHide */
        } else if (ai_is_guardian(draw_name) && enemy->rage == 2u) {
            body_state = NT_GAME_STATE_EXTRA; /* sprGuardianAppear */
            if (image > 20.0f) image = 20.0f;
        } else if (strcmp(draw_name, "ExploGuardian") == 0 && enemy->rage == 1u &&
            state == NT_GAME_STATE_HURT) {
            body_state = NT_GAME_STATE_EXTRA; /* sprExploGuardianChargeHurt */
        }
        if (gun_behind) draw_enemy_gun(dispatch, enemy, entity, state);
        if (enemy->roll_ticks && strcmp(draw_name, "EliteGrunt") == 0) /* EliteGrunt/Draw_0.gml:9 */
            dispatch->draw(dispatch->user, NT_GAME_DRAW_ELITE_FLAME, "sprEliteGruntFlame",
                NT_GAME_STATE_IDLE, entity->x, entity->y, enemy->body_angle, enemy->image_index);
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY,
            draw_name, body_state, entity->x, entity->y,
            enemy->roll_ticks ? (1000.0f + enemy->body_angle) : (enemy->facing < 0 ? 180.0f : 0.0f),
            image);
        if (game->current_area_id == 101 && has_player_bubble(draw_name))
            dispatch->draw(dispatch->user, NT_GAME_DRAW_PLAYER_BUBBLE, "sprPlayerBubble",
                NT_GAME_STATE_IDLE, entity->x, entity->y, 0.0f, (float)game->run_ticks * 0.4f);
    }
    if (!gun_behind) draw_enemy_gun(dispatch, enemy, entity, state);
    if (enemy->source && (strcmp(enemy->source->name, "MeleeBandit") == 0 ||
        strcmp(enemy->source->name, "JungleAssassin") == 0 ||
        strcmp(enemy->source->name, "EliteInspector") == 0 ||
        strcmp(enemy->source->name, "Gator") == 0 ||
        strcmp(enemy->source->name, "BuffGator") == 0) &&
        enemy->fire_ticks && enemy->alarm2_ticks)
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_WEAPON, "sprAssassinNotice",
            NT_GAME_STATE_FIRE, entity->x, entity->y - 16.0f, 0.0f,
            (float)enemy->alarm2_ticks);
    if (enemy->source && (strcmp(enemy->source->name, "Inspector") == 0 ||
        strcmp(enemy->source->name, "EliteInspector") == 0) && enemy->aiming)
        dispatch->draw(dispatch->user, NT_GAME_DRAW_INSPECTOR_CONTROL,
            "sprInspectorControl", NT_GAME_STATE_IDLE, entity->x, entity->y,
            0.0f, enemy->image_index);
    if (enemy->source && (strcmp(enemy->source->name, "Shielder") == 0 ||
        strcmp(enemy->source->name, "EliteShielder") == 0) && enemy->rage)
        dispatch->draw(dispatch->user,
            strcmp(enemy->source->name, "EliteShielder") == 0 ?
                NT_GAME_DRAW_ELITE_SHIELD : NT_GAME_DRAW_POPO_SHIELD,
            enemy->source->name, NT_GAME_STATE_IDLE, entity->x, entity->y,
            0.0f, enemy->image_index);
    if (enemy->source && (strcmp(enemy->source->name, "Sniper") == 0 ||
        strcmp(enemy->source->name, "GoldSnowTank") == 0 ||
        strcmp(enemy->source->name, "SnowTank") == 0) && enemy->aiming) {
        static const float point_extent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float distance;
        for (distance = 0.0f; distance <= 1000.0f; distance += 2.0f) {
            const float x = entity->x + cosf(enemy->gun_angle * NT_PI / 180.0f) * distance;
            const float y = entity->y - sinf(enemy->gun_angle * NT_PI / 180.0f) * distance;
            if (projectile_wall_at(dispatch->game, x, y, point_extent)) break;
        }
        dispatch->draw(dispatch->user, NT_GAME_DRAW_ENEMY_SIGHT, "sprLaserSight",
            state, entity->x, entity->y, enemy->gun_angle, distance);
    }
}

static void kill_rewards(NtGame *game, void *arg)
{
    (void)arg;
            /* Trigger Fingers (enemy/Destroy_0.gml:76): kills cut current reload_frames by 40%! */
            if (nt_game_has_mutation(game, NT_MUT_TRIGGER_FINGERS) && game->reload_frames > 0u)
                game->reload_frames = (uint16_t)(game->reload_frames * 0.6f);
            /* Lucky Shot (enemy/Destroy_0.gml:45): 10% chance to grant 1 pickup pack of random ammo */
            if (nt_game_has_mutation(game, NT_MUT_LUCKY_SHOT) && nt_rng_bounded(&game->rng, 10u) == 0u) {
                const uint8_t at = (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
                const NtEntity *pl_ls = nt_entity_get_const(&game->entities, game->player);
                grant_ammo_amount(game, at, nt_game_ammo_pickup_amount(game, at));
                if (pl_ls) spawn_player_fx(game, NT_PFX_LUCKY_SHOT, true, pl_ls->x, pl_ls->y, 7u);
            }
            /* Bloodlust (enemy/Destroy_0.gml:62): incremental chance on kill to heal +1 HP */
            if (nt_game_has_mutation(game, NT_MUT_BLOODLUST)) {
                NtEntity *pl = nt_entity_get(&game->entities, game->player);
                const uint32_t denom = game->bloodlust_kills >= 10u ? 3u : (uint32_t)(13u - game->bloodlust_kills);
                if (pl && pl->hp > 0 && pl->hp < (int16_t)game->player_max_hp) {
                    if (nt_rng_bounded(&game->rng, denom) == 0u) {
                        ++pl->hp;
                        game->bloodlust_kills = 0u;
                        spawn_player_fx(game, NT_PFX_BLOODLUST, true, pl->x, pl->y, 11u);
                    } else if (game->bloodlust_kills < 10u) {
                        ++game->bloodlust_kills;
                    }
                }
            }
            /* Chicken Ultra A: Harder to Kill (Player/Step_0.gml:510): kills extend headless time +2s (60 ticks)! */
            if (game->players[0].active && game->players[0].headless &&
                nt_game_has_ultra(game, NT_RACE_CHICKEN, 1u)) {
                game->players[0].bleed_ticks = game->players[0].bleed_ticks > 60u ?
                    (uint16_t)(game->players[0].bleed_ticks - 60u) : 0u;
            }
}

static void enemy_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtGame *game = (NtGame *)context;
    NtEntity *entity = nt_entity_get(world, handle);
    NtGameEnemy *enemy = enemy_from_entity(game, entity);
    if (!game || !entity || !enemy) return;
    if (enemy->dead && !game->clearing_enemies) {
        game->acting_source = enemy->source ? enemy->source->name : NULL; /* death shots are this enemy's */
        if (enemy->source && (strcmp(enemy->source->name, "Sniper") == 0 ||
            strcmp(enemy->source->name, "Barrel") == 0 ||
            strcmp(enemy->source->name, "GoldBarrel") == 0 ||
            strcmp(enemy->source->name, "ExploFreak") == 0)) {
            NtGameShell *explosion = (NtGameShell *)nt_ring_push(&game->decor_ring);
            memset(explosion, 0, sizeof(*explosion));
            explosion->x = entity->x; explosion->y = entity->y;
            explosion->life_frames = 23u; /* sprExplosion has 9 frames; image_speed=.4 => ceil(9/.4). */
            explosion->bullet_hit = 3u;
            clear_walls_radius(game, entity->x, entity->y, 28.0f, true);
        } else if (enemy->source && (strcmp(enemy->source->name, "SnowTank") == 0 ||
            strcmp(enemy->source->name, "GoldSnowTank") == 0)) {
            /* SnowTank/Destroy_0.gml:8, GoldSnowTank/Destroy_0.gml:5-12, SnowTankExplode/Create_0.gml:1-2:
               15-tick animated pre-explosion warning (image_speed=0.4) before 3x Explosion + Corpse! */
            NtGameShell *ste = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ste) {
                memset(ste, 0, sizeof(*ste));
                ste->x = entity->x; ste->y = entity->y;
                ste->rotation = enemy->facing < 0 ? 180.0f : 0.0f;
                ste->life_frames = 15u;
                ste->bullet_hit = strcmp(enemy->source->name, "GoldSnowTank") == 0 ? 15u : 14u;
            }
        } else if (enemy->source && (strcmp(enemy->source->name, "RadChest") == 0 ||
            strcmp(enemy->source->name, "RadChestBig") == 0 ||
            strcmp(enemy->source->name, "RadMaggotChest") == 0 ||
            strcmp(enemy->source->name, "Exploder") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0 ||
            strcmp(enemy->source->name, "ExploGuardian") == 0)) {
            if (strcmp(enemy->source->name, "RadChest") == 0 ||
                strcmp(enemy->source->name, "RadChestBig") == 0 ||
                strcmp(enemy->source->name, "RadMaggotChest") == 0) {
                game->noradch = 0u; /* RadChest/Destroy_0.gml:14 & Collision_Player.gml:2 */
            }
            /* ExploderExplo: visual pop FX only, 0 damage (NO orange Explosion!).
               SuperFrog/Destroy_0.gml:24-28 -> 5; Exploder/Destroy_0.gml:21-23 -> 3. */
            const size_t pop_count = strcmp(enemy->source->name, "SuperFrog") == 0 ? 5u :
                (strcmp(enemy->source->name, "Exploder") == 0 ? 3u : 1u);
            size_t pi;
            for (pi = 0; pi < pop_count; ++pi) {
                NtGameShell *pop = (NtGameShell *)nt_ring_push(&game->decor_ring);
                if (!pop) break;
                memset(pop, 0, sizeof(*pop));
                pop->x = entity->x; pop->y = entity->y;
                if (pop_count > 1u) {
                    const float pa = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    const float ps = rng_range(&game->rng, 2.0f, 4.0f);
                    pop->x += cosf(pa) * ps * 2.0f;
                    pop->y -= sinf(pa) * ps * 2.0f;
                }
                pop->life_frames = 12u;
                pop->bullet_hit = 4u;
            }
            if (strcmp(enemy->source->name, "SuperFrog") == 0)
                clear_walls_box(game, entity->x, entity->y, 32.0f); /* SuperFrog/Destroy_0.gml:32 (PortalClear) */
        }
        if (enemy->source && strcmp(enemy->source->name, "ExploGuardian") == 0 && enemy->rage == 1u) {
            /* ExploGuardian/Destroy_0.gml:11-15: if killed while charging, 14 bolts (spd 4, dmg 2, random_angle). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 14u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 24.0f, 4.0f, 2.0f, 15u);
        }
        if (enemy->source && strcmp(enemy->source->name, "WaterMine") == 0)
            nt_game_water_mine(game, entity->x, entity->y);
        if (enemy->source && strcmp(enemy->source->name, "PopoFreak") == 0 &&
            team_race(game, NT_RACE_ROGUE) && (enemy->drop_seed % 4u) == 0u) {
            /* PopoFreak/Destroy_0.gml: 1/4 chance (always in Debug) drops 3 PopoNades! */
            size_t n;
            for (n = 0; n < 3u; ++n)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 2.0f, 4.0f), 0.0f, 19u);
        }
        if (enemy->source && (strcmp(enemy->source->name, "ExploGuardian") == 0 ||
            strcmp(enemy->source->name, "DogGuardian") == 0 ||
            strcmp(enemy->source->name, "Guardian") == 0 ||
            strcmp(enemy->source->name, "CrownGuardian") == 0)) {
            /* Guardian/DogGuardian/ExploGuardian/CrownGuardian Destroy: PortalClear!
               TODO(source): LaserCrystal/LightningCrystal/InvLaserCrystal Alarm_4 (4x PortalClear +
               radial beam) is ONLY triggered by boss HyperCrystal/Alarm_2.gml:6-9 (bosses out of scope). */
            clear_walls_box(game, entity->x, entity->y, 32.0f);
        }
        if (enemy->source && (strcmp(enemy->source->name, "Barrel") == 0 ||
            strcmp(enemy->source->name, "GoldBarrel") == 0 ||
            strcmp(enemy->source->name, "ToxicBarrel") == 0))
            spawn_ground_flames(game, entity->x, entity->y, 4u); /* Destroy_0.gml */
        if (enemy->source && strcmp(enemy->source->name, "Sniper") == 0)
            spawn_ground_flames(game, entity->x, entity->y,
                2u + nt_rng_bounded(&game->rng, 4u)); /* Sniper/Destroy_0.gml */
        if (enemy->rage) spawn_shield_end(game, enemy, entity); /* Shielder/Destroy_0.gml */
        if (enemy->source && (strcmp(enemy->source->name, "Shielder") == 0 ||
            strcmp(enemy->source->name, "Mimic") == 0 ||
            strcmp(enemy->source->name, "WepMimic") == 0))
            spawn_bubble_pop(game, entity->x, entity->y); /* Destroy_0.gml */
        if (enemy->source && strcmp(enemy->source->name, "Raven") == 0)
            spawn_death_debris(game, 40u, 6u + nt_rng_bounded(&game->rng, 5u),
                entity->x, entity->y); /* Raven/Destroy_0.gml: 6 + irandom(4) feathers */
        if (enemy->source && strcmp(enemy->source->name, "JungleAssassin") == 0)
            spawn_death_debris(game, 41u, 5u + nt_rng_bounded(&game->rng, 4u),
                entity->x, entity->y); /* JungleAssassin/Destroy_0.gml: 5..8 leaves */
        if (enemy->source && strcmp(enemy->source->name, "BuffGator") == 0)
            spawn_death_debris(game, 42u, 18u, entity->x, entity->y); /* BuffGator/Destroy_0.gml */
        if (enemy->source && strcmp(enemy->source->name, "ToxicBarrel") == 0) {
            /* ToxicBarrel/Destroy_0.gml:1-9: Explosion + 25 ToxicGas! */
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = entity->x; ex->y = entity->y;
                ex->life_frames = 23u;
                ex->bullet_hit = 3u;
            }
            clear_walls_radius(game, entity->x, entity->y, 28.0f, true);
        }
        if (enemy->source && (strcmp(enemy->source->name, "ToxicBarrel") == 0 ||
            strcmp(enemy->source->name, "SuperFrog") == 0)) {
            /* ToxicBarrel/Destroy_0.gml:4 (25) & SuperFrog/Destroy_0.gml:5 (40, adapted to 20
               for 64-slot decor_ring budget). */
            const size_t gas_count = strcmp(enemy->source->name, "ToxicBarrel") == 0 ? 25u :
                (strcmp(enemy->source->name, "SuperFrog") == 0 ? 20u : 10u);
            size_t g;
            for (g = 0; g < gas_count; ++g) {
                NtGameShell *gas = (NtGameShell *)nt_ring_push(&game->decor_ring);
                const float ga = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float gs = rng_range(&game->rng, 0.2f, 1.7f);
                if (!gas) break;
                memset(gas, 0, sizeof(*gas));
                gas->x = entity->x; gas->y = entity->y;
                gas->vx = cosf(ga) * gs; gas->vy = -sinf(ga) * gs;
                gas->rotation = rng_range(&game->rng, 0.0f, 360.0f);
                gas->life_frames = 90u;
                gas->bullet_hit = 10u; /* ToxicGas */
            }
        }
        if (enemy->source && strcmp(enemy->source->name, "SuperFrog") == 0) {
            /* SuperFrog/Destroy_0.gml:9-15: 20 radial EnemyBullet2 (random_angle + i*18 deg, spd 4, dmg 2). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 20u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 18.0f, 4.0f, 2.0f, 4u);
        }
        if (enemy->source && strcmp(enemy->source->name, "Exploder") == 0) {
            /* Exploder/Destroy_0.gml:4-12: 8 radial EnemyBullet2 (random_angle + i*45 deg, spd 4, dmg 2). */
            const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
            size_t shot;
            for (shot = 0; shot < 8u; ++shot)
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    base_ang + (float)shot * 45.0f, 4.0f, 2.0f, 4u);
        }
        if (enemy->source && strcmp(enemy->source->name, "RatkingRage") == 0) {
            size_t r;
            for (r = 0; r < 5u; ++r)
                (void)spawn_enemy_with_flags(game, "FastRat", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)r * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "InvSpider") == 0 &&
            game->enemy_pool.live < 48u &&
            ((game->debug_map_active && game->enemy_pool.live <= 1u) ||
             (!game->debug_map_active && (enemy->drop_seed % 5u) == 0u))) {
            /* InvSpider/Destroy_0.gml:1-12: 1/5 chance (even for clones) spawns 2 InvSpiders with givekill=0. */
            size_t c;
            for (c = 0; c < 2u; ++c)
                (void)spawn_enemy_with_flags(game, "InvSpider", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)(c + 1u) * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "SnowMan") == 0) {
            /* SnowMan/Destroy_0.gml:1-2: repeat(3) instance_create(x + random(8) - 4, y + random(8) - 4, Bandit). */
            size_t b;
            for (b = 0; b < 3u; ++b)
                (void)spawn_enemy_with_flags(game, "Bandit",
                    entity->x + rng_range(&game->rng, -4.0f, 4.0f),
                    entity->y + rng_range(&game->rng, -4.0f, 4.0f),
                    enemy->drop_seed + (uint32_t)(b + 1u) * 0x9E3779B9u,
                    NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source && strcmp(enemy->source->name, "RadMaggotChest") == 0) {
            /* RadMaggotExplosion/Alarm_0.gml:1-4: spawns 20 RadMaggots (capped in Debug). */
            const size_t count = game->debug_map_active ? 8u : 20u;
            size_t rm;
            for (rm = 0; rm < count; ++rm)
                (void)spawn_enemy_with_flags(game, "RadMaggot", entity->x, entity->y,
                    enemy->drop_seed + (uint32_t)rm * 0x9E3779B9u, NT_SPAWN_FLAG_NO_KILL_CREDIT);
        }
        if (enemy->source) {
            const char *dn = enemy->source->name;
            if (strcmp(dn, "RadChest") == 0 || strcmp(dn, "RadMaggotChest") == 0)
                emit_sfx(game, NT_SND_sndEXPChest, NT_SFX_PLAY);
            if (strcmp(dn, "ToxicBarrel") == 0 || strcmp(dn, "SuperFrog") == 0)
                emit_sfx(game, NT_SND_sndToxicBarrelGas, NT_SFX_PLAY);
            if (strcmp(dn, "ExploGuardian") == 0 && enemy->rage == 1u)
                emit_sfx(game, NT_SND_sndExploGuardianDeadCharge, NT_SFX_PLAY);
        }
        if (enemy->source) { /* Destroy_0: the AcidStreak splash */
            static const struct { const char *name; uint8_t count; } splash[] = {
                {"Crab", 3u}, {"Scorpion", 3u}, {"GoldScorpion", 5u}, {"Ratking", 5u},
                {"Exploder", 8u}, {"SuperFrog", 20u}, {"FastRat", 1u}};
            size_t k;
            for (k = 0u; k < sizeof(splash) / sizeof(splash[0]); ++k)
                if (strcmp(enemy->source->name, splash[k].name) == 0)
                    spawn_acid_streaks(game, entity->x, entity->y,
                        (float)(enemy->drop_seed % 360u), splash[k].count, 360.0f / (float)splash[k].count);
        }
        if (enemy->source && strcmp(enemy->source->name, "GoldScorpion") == 0) {
            size_t shot;
            NtRng death_rng;
            nt_rng_seed(&death_rng, enemy->drop_seed ^ 0x60D5C0F1u);
            for (shot = 0; shot < 60u; ++shot) {
                const float angle = (float)nt_rng_bounded(&death_rng, 36000u) / 100.0f;
                const float speed = 3.0f + (float)nt_rng_bounded(&death_rng, 200u) / 100.0f;
                (void)queue_hostile_projectile(game, entity->x, entity->y,
                    angle, speed, 2.0f, 4u);
            }
        }
        if (enemy->source && (strcmp(enemy->source->name, "MaggotSpawn") == 0 ||
            strcmp(enemy->source->name, "BigMaggot") == 0 ||
            (strcmp(enemy->source->name, "JungleFly") == 0 && (enemy->drop_seed % 5u) == 0u))) {
            /* BigMaggot/Destroy_0.gml:2, MaggotSpawn/Destroy_0.gml, JungleFly/Destroy_0.gml:3-6 (20%). */
            size_t i;
            for (i = 0; i < NT_GAME_SPAWN_QUEUE_CAPACITY; ++i)
                if (!game->pending_maggot_bursts[i].active) {
                    NtGamePendingMaggotBurst *burst = &game->pending_maggot_bursts[i];
                    burst->x = entity->x; burst->y = entity->y;
                    burst->seed = enemy->drop_seed ^ 0xA511E9B3u;
                    burst->ticks = 2u; /* BigMaggot/Destroy_0.gml:2; MaggotExplosion alarm. */
                    burst->active = 1u;
                    break;
                }
        }
        NtGameCorpse *corpse = (enemy->source && (strcmp(enemy->source->name, "SnowTank") == 0 ||
            strcmp(enemy->source->name, "GoldSnowTank") == 0)) ?
            NULL : (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
        if (corpse) {
            corpse->x = entity->x; corpse->y = entity->y;
            corpse->vx = entity->vx; corpse->vy = entity->vy;
            if (enemy->is_prop || (enemy->source && strcmp(enemy->source->name, "Sniper") == 0))
                corpse->vx = corpse->vy = 0.0f; /* Props & Sniper stay anchored at Destroy x/y. */
            {
                float corpse_speed = hypotf(corpse->vx, corpse->vy);
                if (corpse_speed > 5.0f) {
                    corpse->vx *= 5.0f / corpse_speed;
                    corpse->vy *= 5.0f / corpse_speed;
                }
            }
            corpse->name = enemy->source ? enemy->source->name : "Maggot";
            if (game->halloween && game->current_area_id != 5 && strcmp(corpse->name, "Bandit") == 0 &&
                (enemy->drop_seed >> 8) % 10u == 0u)
                corpse->name = "SpookyBandit";
            corpse->image_index = 0.0f;
            corpse->frame_count = enemy->source ? enemy->source->dead_frame_count : 0u;
            corpse->animation_done = 0u;
            corpse->still = 0u;
            corpse->active = 1;
        }
        if (enemy->give_kill && !enemy->is_prop) {
            ++game->enemies_killed;
            if (team_race(game, NT_RACE_PLANT)) { /* SNARE KILLS */
                size_t sn;
                for (sn = 0u; sn < NT_GAME_SNARE_CAPACITY; ++sn)
                    if (game->snares[sn].active && game->snares[sn].bloomed &&
                        hypotf(entity->x - game->snares[sn].x, entity->y - game->snares[sn].y) <= 56.0f) {
                        ++game->events.uniq;
                        break;
                    }
            }
            if (team_race(game, NT_RACE_ROGUE) && enemy->source && /* IDPD KILLS */
                    (strstr(enemy->source->name, "Grunt") || strstr(enemy->source->name, "Inspector") ||
                     strstr(enemy->source->name, "Shielder") || strcmp(enemy->source->name, "PopoFreak") == 0))
                ++game->events.uniq;
            if (enemy->source && (strstr(enemy->source->name, "Grunt") ||
                    strstr(enemy->source->name, "Inspector") || strstr(enemy->source->name, "Shielder") ||
                    strcmp(enemy->source->name, "PopoFreak") == 0))
                game->want_van_canspawn = 1u; /* scrOnPopoKill.gml */
            if (enemy->source && strcmp(enemy->source->name, "PopoFreak") == 0) {
                size_t pr; /* PopoFreak/Destroy_0.gml:25 */
                for (pr = 0u; pr < 4u; ++pr) {
                    if (game->popo_revive[pr].active) continue;
                    game->popo_revive[pr].active = 1u;
                    game->popo_revive[pr].phase = 0u;
                    game->popo_revive[pr].ticks = 800u;
                    game->popo_revive[pr].x = entity->x;
                    game->popo_revive[pr].y = entity->y;
                    break;
                }
            }
            /* enemy/Destroy_0.gml:32: sleep(20 + size * 15) */
            nt_game_add_freeze(game, 20u + 15u * enemy_size(enemy->source ? enemy->source->name : NULL));
            if (game->active_player_count > 1u) ++game->pending_kill_rewards;
            else kill_rewards(game, NULL);
            /* Fish Ultra A: Confiscate (scrDrop.gml:32): 20% chance to drop an extra chest! */
            if (!game->debug_map_active && team_ultra(game, NT_RACE_FISH, 1u) &&
                nt_rng_bounded(&game->rng, 5u) == 0u) {
                const NtPickupType ct = (nt_rng_bounded(&game->rng, 2u) == 0u) ?
                    NT_PICKUP_AMMO_CHEST : NT_PICKUP_WEAPON_CHEST;
                (void)add_pickup_typed(game, ct, entity->x, entity->y, 16.0f, 0u, 0, 0u);
            }
            /* Plant Ultra B: Killer (enemy/Destroy_0.gml:116): snared kills spawn friendly Saplings! */
            if (team_ultra(game, NT_RACE_PLANT, 2u)) {
                size_t si, ai;
                for (si = 0; si < NT_GAME_SNARE_CAPACITY; ++si) {
                    if (game->snares[si].active && game->snares[si].bloomed &&
                        hypotf(entity->x - game->snares[si].x, entity->y - game->snares[si].y) <= 56.0f) {
                        for (ai = 0; ai < NT_GAME_ALLY_CAPACITY; ++ai) {
                            if (!game->allies[ai].active) {
                                NtGameAlly *al = &game->allies[ai];
                                memset(al, 0, sizeof(*al));
                                al->x = entity->x; al->y = entity->y;
                                al->hp = 12; al->max_hp = 12;
                                al->appear_ticks = 8u; al->fire_cd = 6u; al->decay_ticks = 140u;
                                al->active = 1u;
                                al->owner = 0u;
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        }
        /* RadChest (25, _high=26), RadChestBig (45, _high=26), RadMaggotChest (0 direct, 20x2 via RadMaggots!) */
        if (enemy->source && !game->debug_map_active) {
            uint16_t rdrop = (uint16_t)(enemy->source->rad_drop > 0 ? enemy->source->rad_drop : 0);
            bool is_radchest = false;
            uint8_t src_kind = enemy->is_prop ? 2u : 0u;
            if (strcmp(enemy->source->name, "RadChest") == 0) {
                rdrop = 25u; /* RadChest/Create_0.gml:20 */
                is_radchest = true; src_kind = 1u;
            } else if (strcmp(enemy->source->name, "RadChestBig") == 0) {
                rdrop = 45u; /* RadChestBig/Create_0.gml:19 */
                is_radchest = true; src_kind = 1u;
            } else if (strcmp(enemy->source->name, "SnowMan") == 0) {
                rdrop = 6u; /* SnowMan/Destroy_0.gml */
            } else if (strcmp(enemy->source->name, "RadMaggotChest") == 0) {
                rdrop = 0u; /* RadMaggotChest/Create_0.gml: no direct raddrop; Destroy_0.gml spawns 20 RadMaggots (2 rads each). */
                src_kind = 1u;
            } else if (!enemy->is_prop && team_race(game, NT_RACE_MELTING)) {
                rdrop += 1u; /* objects/enemy/Destroy_0.gml:34: Melting +1 rad per enemy kill */
            }
            if (!enemy->is_prop && !is_radchest && rdrop > 0u &&
                nt_game_has_crown(game, NT_CROWN_BLOOD)) --rdrop; /* creation effects :30 */
            rdrop = (uint16_t)(rdrop + enemy->extra_raddrop); /* HorrorBullet/Collision_hitme.gml:9 */
            if (rdrop > 0u) {
                (void)nt_game_spawn_rads_ex(game, entity->x, entity->y, rdrop,
                    entity->vx, entity->vy, enemy->is_prop != 0u || is_radchest,
                    is_radchest, src_kind);
            }
        }
        if (enemy->source && !enemy->is_prop && !game->debug_map_active) {
            const char *name = enemy->source->name;
            (void)nt_game_spawn_enemy_drop(game, name, entity->x, entity->y,
                enemy->drop_seed);
            {
                NtRng mimic_rng;
                nt_rng_seed(&mimic_rng, enemy->drop_seed ^ 0x4D1C5u);
            if (strcmp(name, "YVBoss") == 0) { /* YVBoss/Destroy_0.gml */
                unsigned n;
                for (n = 0u; n < 3u; ++n)
                    (void)spawn_weapon_pickup(game, entity->x, entity->y,
                        nt_game_decide_wep_gold(game, game->want_boss_loops), true, false, true);
            }
            if (strcmp(name, "WepMimic") == 0) {
                /* WepMimic/Destroy_0.gml:4: scrWeaponPickupCreate(x, y, scrDecideWep(1), true) */
                const uint16_t wid = nt_game_decide_weapon(game, 1, false);
                (void)spawn_weapon_pickup(game, entity->x, entity->y, wid, true, false, true);
            } else if (strcmp(name, "SuperMimic") == 0) {
                const float ox = (float)nt_rng_bounded(&mimic_rng, 400u) / 100.0f - 2.0f;
                const float oy = (float)nt_rng_bounded(&mimic_rng, 400u) / 100.0f - 2.0f;
                (void)add_pickup_typed(game, NT_PICKUP_HEALTH, entity->x + ox,
                    entity->y + oy, 32.0f, 0u, (int16_t)nt_area1_hp_pickup, 0u);
            }
            }
        }
        if (!enemy->is_prop) nt_spawn_queue_enemy_removed(&game->enemy_spawn_queue);
    }
    {
        uint16_t index, generation;
        NtHandle pool_handle;
        memcpy(&index, entity->user.bytes, sizeof(index));
        memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
        pool_handle.index = index; pool_handle.generation = generation;
        (void)nt_pool_release(&game->enemy_pool, pool_handle);
    }
}
