/* Pickups, chests, drops and portals.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

size_t nt_game_memory_footprint_bytes(void)
{
    return sizeof(NtGame);
}

size_t nt_game_spawn_stress_area(NtGame *game, int16_t area_id, size_t count, uint32_t seed)
{
    size_t i, requested = 0;
    const char *enemy_name = "Maggot";
    if (!game || !game->map_width || !game->map_height) return 0;
    /* Pick a native enemy for area_id so stress-spawned enemies draw real sprites. */
    for (i = 0; i < nt_world_spawn_choice_count; ++i) {
        if (nt_world_spawn_choices[i].area_id == area_id &&
            !nt_world_spawn_choices[i].is_loop &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "Barrel") != 0 &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "GoldBarrel") != 0) {
            enemy_name = nt_world_spawn_choices[i].enemy_name;
            break;
        }
    }
    for (i = 0; i < count; ++i) {
        const size_t cell = (i * 17u + (seed % (game->map_width * game->map_height))) %
            ((size_t)game->map_width * game->map_height);
        const float x = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float y = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        if (game->tiles[cell] != NT_TILE_FLOOR) continue;
        if (nt_game_spawn_enemy(game, enemy_name, x, y, seed + (uint32_t)i)) ++requested;
    }
    game->enemy_stress_spawn_count += (uint16_t)(requested > UINT16_MAX ? UINT16_MAX : requested);
    return requested;
}

size_t nt_game_spawn_stress(NtGame *game, size_t count, uint32_t seed)
{
    return nt_game_spawn_stress_area(game, 1, count, seed);
}

static int weapon_index_by_id(uint16_t id)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == id) return (int)i;
    return -1;
}

static NtGamePickup *add_pickup_typed_ptr(NtGame *game, NtPickupType type,
    float x, float y, float interaction_radius, uint16_t weapon_id,
    int16_t amount, uint8_t ammo_type)
{
    NtGamePickup *pickup = NULL;
    NtHandle h;
    if (!game || type < NT_PICKUP_WEAPON || type > NT_PICKUP_ROGUE_AMMO ||
        interaction_radius < 0.0f) return NULL;
    h = nt_pool_alloc(&game->pickup_pool, (void **)&pickup);
    if (h.index == UINT16_MAX || !pickup) {
        size_t tail;
        if (game->pending_pickup_count >= NT_GAME_PENDING_PICKUP_CAPACITY) return NULL;
        tail = (game->pending_pickup_head + game->pending_pickup_count) %
            NT_GAME_PENDING_PICKUP_CAPACITY;
        pickup = &game->pending_pickup_storage[tail];
        ++game->pending_pickup_count;
    }
    memset(pickup, 0, sizeof(*pickup));
    pickup->x = x; pickup->y = y; pickup->type = (uint8_t)type;
    pickup->interaction_radius = interaction_radius;
    pickup->weapon_id = weapon_id; pickup->amount = amount; pickup->active = 1u;
    pickup->ammo_type = ammo_type;
    pickup->visible = 1u;
    if (type == NT_PICKUP_AMMO || type == NT_PICKUP_HEALTH) {
        /* AmmoPickup/HPPickup Create + Alarm_0: initial alarm 200..230 at
           loop 0, followed by 31 two-tick blink alarms before destruction.
           Loop/custom-mode multipliers are not active in this build. */
        {
            float alarm = (200.0f + (float)(game->rng.state % 31u)) /
                ((5.0f + (float)game->want_boss_loops) / 5.0f);
            if (nt_game_has_crown(game, NT_CROWN_HASTE)) alarm /= 3.0f;
            pickup->lifetime_ticks = (uint16_t)(ceilf(alarm) + 62.0f);
        }
        /* AmmoPickup/Create_0.gml: with two cursed weapons in the team, half turn into CursedPickup. */
        if (type == NT_PICKUP_AMMO && game->primary_cursed + game->secondary_cursed +
                (game->active_player_count > 1u ?
                    game->partner.primary_cursed + game->partner.secondary_cursed : 0) >= 2 &&
            nt_rng_bounded(&game->rng, 2u) == 0u) {
            float alarm = 200.0f + (float)nt_rng_bounded(&game->rng, 31u);
            if (nt_game_has_crown(game, NT_CROWN_HASTE)) alarm /= 3.0f;
            pickup->cursed = 1u;
            pickup->amount = (int16_t)((pickup->amount * 3 + 1) / 2);
            pickup->lifetime_ticks = (uint16_t)(ceilf(alarm) + 62.0f);
            emit_sfx(game, NT_SND_sndCursedPickup, NT_SFX_HIT);
        }
        pickup->blink_ticks = 2u;
    }
    return pickup;
}

static bool add_pickup_typed(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount, uint8_t ammo_type)
{
    return add_pickup_typed_ptr(game, type, x, y, interaction_radius,
        weapon_id, amount, ammo_type) != NULL;
}

static bool spawn_weapon_pickup(NtGame *game, float x, float y,
    uint16_t weapon_id, bool has_ammo, bool cursed, bool scatter)
{
    NtGamePickup *p = add_pickup_typed_ptr(game, NT_PICKUP_WEAPON, x, y, 0.0f,
        weapon_id, 0, 0u);
    if (!p) return false;
    p->has_ammo = has_ammo ? 1u : 0u;
    p->cursed = cursed ? 1u : 0u;
    /* WepPickup/Create_0.gml:4-8: random angle, rotspeed, and scatter motion. */
    p->angle = rng_range(&game->rng, 0.0f, 360.0f);
    p->rotspeed = (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f) *
        rng_range(&game->rng, 1.0f, 3.0f);
    if (scatter) {
        const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float spd = rng_range(&game->rng, 2.0f, 4.0f);
        p->vx = cosf(dir) * spd;
        p->vy = -sinf(dir) * spd;
    }
    return true;
}

uint16_t nt_game_decide_weapon(NtGame *game, int extra, bool curse)
{
    /* scripts/scrDecideWep/scrDecideWep.gml:1-60: full 117-weapon GML drop table
       filtered by drop_area <= level_hard + extra, curse tier_min and held weapons.
       Golden weapons follow their own drop_area like any other. */
    uint16_t candidates[128];
    size_t count = 0, i;
    const NtWeaponData *primary = game ? current_weapon(game) : NULL;
    const uint16_t held_a = primary ? primary->id : 0u;
    const uint16_t held_b = game ? game->secondary_weapon_id : 0u;
    const bool hardmode = game && game->hardmode;
    const int base = game ? (int)game->level_hard + extra : extra;
    int tier_max = (hardmode ? (base - 13) / 3 : base) +
        (game && team_race(game, NT_RACE_ROBOT) ? 1 : 0); /* scrDecideWep.gml:13-17 */
    int tier_min = -1;
    const bool allow_dup = (game && team_race(game, NT_RACE_STEROIDS)); /* scrDecideWep.gml:34 */
    if (curse) /* median(3, 1, tier_max + extra) */
        tier_min = tier_max + extra < 1 ? 1 : (tier_max + extra > 3 ? 3 : tier_max + extra);
    if (game && team_ultra(game, NT_RACE_ROBOT, 1u)) /* Refined Taste: median(6, 1, ...) */
        tier_min = tier_max + extra < 1 ? 1 : (tier_max + extra > 6 ? 6 : tier_max + extra);
    if (tier_min > tier_max) tier_max = tier_min + 1;
    for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
        const NtWeaponData *w = &nt_arsenal_weapons[i];
        if (!w->implemented) continue;
        if (game && game->tutorial_hold && /* scrDecideWep.gml:38 */
            (w->ammo_type == 0u || w->ammo_type == 4u)) continue;
        if (w->drop_area < 0) continue;
        if (w->drop_area < tier_min || w->drop_area > tier_max) continue;
        if (w->id == 104u && !curse) continue; /* wep_super_disc_gun: cursed only */
        if ((w->id == 122u || w->id == 123u) && !hardmode) continue; /* golden nuke/disc */
        if (w->id == 125u && !nt_game_has_crown(game, NT_CROWN_GUNS)) continue; /* wep_gun_gun */
        if (!allow_dup && (w->id == held_a || w->id == held_b)) continue;
        candidates[count++] = w->id;
    }
    if (!count) {
        for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
            const NtWeaponData *w = &nt_arsenal_weapons[i];
            if (!w->implemented || w->drop_area < 0 || w->is_golden) continue;
            if (w->id == held_a || w->id == held_b) continue;
            candidates[count++] = w->id;
        }
    }
    if (!count) return nt_slice_weapons[0].id;
    return candidates[game ? nt_rng_bounded(&game->rng, (uint32_t)count) : 0u];
}

void nt_game_cycle_arsenal_weapon(NtGame *game, int delta)
{
    size_t n;
    if (!game || nt_arsenal_weapon_count == 0u) return;
    n = nt_arsenal_weapon_count;
    if (delta >= 0) game->weapon_index = (game->weapon_index + (size_t)delta) % n;
    else game->weapon_index = (game->weapon_index + n - ((size_t)(-delta) % n)) % n;
    game->reload_frames = 0u;
}

static uint16_t decide_slice_weapon(NtGame *game, int extra)
{
    return nt_game_decide_weapon(game, extra, false);
}

static uint8_t decide_ammo_type(NtGame *game, bool prioritize_primary)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:34-66 (scrAmmoDecideType). */
    const NtWeaponData *w1 = current_weapon(game);
    const NtWeaponData *w2 = game && game->secondary_weapon_id ?
        nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    const uint8_t t1 = (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u) ? w1->ammo_type : 0u;
    const uint8_t t2 = (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u) ? w2->ammo_type : 0u;
    if (t1 && t2 && t1 != t2) {
        const float r1 = nt_ammo_type_capacity[t1] ?
            (float)game->ammo[t1] / (float)nt_ammo_type_capacity[t1] : 1.0f;
        const float r2 = nt_ammo_type_capacity[t2] ?
            (float)game->ammo[t2] / (float)nt_ammo_type_capacity[t2] : 1.0f;
        if (prioritize_primary && nt_rng_bounded(&game->rng, 2u) == 0u) return t1;
        return r1 <= r2 ? t1 : t2;
    }
    if (t1) return t1;
    if (t2) return t2;
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

static uint8_t decide_ammo_type_mystery(NtGame *game)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:68-82 (scrAmmoDecideTypeMystery). */
    uint8_t types[5];
    size_t count = 0, t;
    for (t = 1u; t <= 5u; ++t)
        if (game->ammo[t] < nt_ammo_type_capacity[t]) types[count++] = (uint8_t)t;
    if (count) return types[nt_rng_bounded(&game->rng, (uint32_t)count)];
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

uint16_t nt_game_ammo_cap(const NtGame *game, uint8_t ammo_type)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:131: Back Muscle raises cap (255->555 Bullets, 55->99 others). */
    if (ammo_type < 1u || ammo_type > 5u) return 0u;
    if (game && nt_game_has_mutation(game, NT_MUT_BACK_MUSCLE))
        return ammo_type == 1u ? 555u : 99u;
    return nt_ammo_type_capacity[ammo_type];
}

static bool find_free_spot(const NtGame *game, float *x, float *y)
{
    unsigned ring, step;
    if (!blocked(game, *x, *y)) return true;
    for (ring = 1u; ring <= 24u; ++ring) {
        const float radius = (float)ring * 4.0f;
        for (step = 0u; step < 12u; ++step) {
            const float ang = ((float)step * 30.0f) * 0.01745329252f;
            const float nx = *x + cosf(ang) * radius, ny = *y - sinf(ang) * radius;
            if (!blocked(game, nx, ny)) { *x = nx; *y = ny; return true; }
        }
    }
    return false;
}

/* GenCont/Destroy_0.gml:226-228: at Halloween a wolf howls on subarea 1 if there are Bandits. */
void nt_game_halloween_howl(NtGame *game, unsigned subarea)
{
    size_t i;
    if (!game || !game->halloween || subarea != 1u) return;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (!game->enemy_used[i] || !e->active || !e->source || strcmp(e->source->name, "Bandit")) continue;
        emit_sfx(game, NT_SND_sndHalloweenWolf, NT_SFX_PLAY);
        return;
    }
}

void nt_game_level_arrival(NtGame *game, unsigned subarea)
{
    const NtEntity *pl = game ? nt_game_player(game) : NULL;
    unsigned n = 0u, k;
    if (!pl || game->debug_map_active) return;
    emit_sfx(game, NT_SND_sndPortalOpen, NT_SFX_PLAY); /* GenCont/Destroy_0.gml:93 */
    for (k = 0u; k < 4u; ++k) spawn_portal_spark(game, pl->x, pl->y, 2.0f); /* :90 */
    /* Destroy_0.gml:85-87: Palace (not the throne room), half of the time, 4 IDPDSpawn. */
    if (game->current_area_id == 7 && subarea < 3u && nt_rng_bounded(&game->rng, 2u) == 0u) n += 4u;
    /* Alarm_0.gml:36-42: campfire with a loop: IDPD portals up to 5 + loops. */
    if (game->current_area_id == 0 && game->want_boss_loops)
        n += 5u + (game->want_boss_loops > 4u ? 4u : game->want_boss_loops);
    /* Alarm_1.gml:6-12: a crown just taken. */
    if (game->crown_is_new && !(game->current_area_id == 7 && subarea >= 3u)) {
        game->crown_is_new = 0u;
        ++n;
    }
    for (k = 0u; k < n; ++k)
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
    {
        /* GenCont/Destroy_0.gml:169-184. The electric guitar needs skin C, which the port does not have. */
        const int loops = (int)game->want_boss_loops - (game->hardmode ? 1 : 0);
        if (game->current_area_id == 0 && loops == 1) {
            const unsigned seats = game->active_player_count > 1u ? 2u : 1u;
            for (k = 0u; k < seats; ++k)
                if ((seats > 1u ? game->seat_race[k] : game->player_race_id) == 1u)
                    (void)spawn_weapon_pickup(game, pl->x, pl->y, 115u, true, false, false);
        }
        if (game->current_area_id == 1 && loops > 0) {
            for (; game->black_swords; --game->black_swords)
                (void)spawn_weapon_pickup(game, pl->x, pl->y, 121u, true, false, false);
        }
    }
}

unsigned nt_game_unstick_entities(NtGame *game)
{
    unsigned moved = 0u;
    size_t i;
    NtEntity *pl;
    if (!game || !game->tiles) return 0u;
    pl = nt_entity_get(&game->entities, game->player);
    if (pl) {
        float x = pl->x, y = pl->y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) { pl->x = x; pl->y = y; ++moved; }
    }
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtEntity *ent;
        float x, y;
        if (!game->enemy_used[i] || !game->enemy_storage[i].active) continue;
        ent = nt_entity_get(&game->entities, game->enemy_storage[i].entity);
        if (!ent) continue;
        x = ent->x; y = ent->y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) { ent->x = x; ent->y = y; ++moved; }
    }
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        float x, y;
        if (!game->pickup_used[i]) continue;
        x = game->pickup_storage[i].x; y = game->pickup_storage[i].y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) {
            game->pickup_storage[i].x = x; game->pickup_storage[i].y = y; ++moved;
        }
    }
    return moved;
}

void nt_game_popup(NtGame *game, uint8_t kind, uint8_t arg, int value)
{
    const NtEntity *pl = game ? nt_game_player(game) : NULL;
    size_t i, slot = 0u;
    uint16_t oldest = 0xFFFFu;
    if (!pl) return;
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) {
        if (!game->popups[i].active) { slot = i; oldest = 0u; break; }
        if (oldest == 0xFFFFu || game->popups[i].order < oldest) { oldest = game->popups[i].order; slot = i; }
    }
    game->popups[slot].x = pl->x;
    game->popups[slot].y = pl->y - 8.0f;
    game->popups[slot].value = (int16_t)value;
    game->popups[slot].kind = kind;
    game->popups[slot].arg = arg;
    game->popups[slot].age = 0u;
    game->popups[slot].active = 1u;
    game->popups[slot].order = ++game->popup_counter;
}

bool nt_game_popup_visible(const NtGamePopup *popup)
{
    return popup && popup->active && (popup->age < 30u || (((popup->age - 30u) / 2u) & 1u) != 0u);
}

static void update_popups(NtGame *game)
{
    size_t i, j;
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) {
        NtGamePopup *p = &game->popups[i];
        if (!p->active) continue;
        if (p->age < 30u) p->y -= 2.0f; /* vspeed = -2 until Alarm_1 */
        ++p->age;
        if (p->age >= 50u) p->active = 0u; /* time 10 -> -1 on 2-tick blinks */
    }
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) /* Collision_PopupText.gml: the older one makes room */
        for (j = 0u; j < NT_GAME_POPUP_CAPACITY; ++j) {
            NtGamePopup *a = &game->popups[i], *b = &game->popups[j];
            if (i == j || !a->active || !b->active || a->order >= b->order) continue;
            if (fabsf(a->x - b->x) < 40.0f && fabsf(a->y - b->y) < 9.0f) a->y -= 2.0f;
        }
}

static void grant_ammo_popup(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    const bool was_full = ammo_type >= 1u && ammo_type <= 5u &&
        game->ammo[ammo_type] >= nt_game_ammo_cap(game, ammo_type);
    grant_ammo_amount(game, ammo_type, amount);
    if (ammo_type < 1u || ammo_type > 5u || !amount) return;
    if (was_full || game->ammo[ammo_type] >= nt_game_ammo_cap(game, ammo_type))
        nt_game_popup(game, NT_POPUP_AMMO_MAX, ammo_type, 0);
    else
        nt_game_popup(game, NT_POPUP_AMMO, ammo_type, amount);
}

static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    uint16_t capacity;
    unsigned total;
    if (!game || ammo_type < 1u || ammo_type > 5u) return;
    capacity = nt_game_ammo_cap(game, ammo_type);
    if (!capacity) return;
    total = (unsigned)game->ammo[ammo_type] + (unsigned)amount;
    game->ammo[ammo_type] = (uint16_t)(total > capacity ? capacity : total);
}

/* GenCont/Destroy_0.gml and Player/Other_4.gml: what each player gets on a new level. */
static void level_start_player(NtGame *game, void *arg)
{
    (void)arg;
    /* Crown of Luck (scrCrowns.gml:71-73): start every area at 1 HP! */
    if (nt_game_has_crown(game, NT_CROWN_LUCK)) {
        NtEntity *pl_lk = nt_entity_get(&game->entities, game->player);
        if (pl_lk && pl_lk->hp > 1) { pl_lk->hp = 1; game->player_last_hp = 1.0f; }
    }
    /* Fish Ultra B: Gun Warrant (GenCont/Destroy_0.gml:31): 7s (210 ticks) infinite ammo on level start! */
    if (nt_game_has_ultra(game, NT_RACE_FISH, 2u)) {
        game->players[0].gun_warrant_ticks = 210u;
    }
    /* Rebel Ultra A: Personal Guard (GenCont/Destroy_0.gml:36, Ally/Create_0.gml:11): start with 2 allies of 30 HP! */
    if (nt_game_has_ultra(game, NT_RACE_REBEL, 1u)) {
        const NtEntity *pl_pg = nt_game_player(game);
        if (pl_pg) {
            uint8_t gi, spawned_pg = 0u;
            for (gi = 0u; gi < NT_GAME_ALLY_CAPACITY && spawned_pg < 2u; ++gi) {
                if (!game->allies[gi].active) {
                    NtGameAlly *al = &game->allies[gi];
                    memset(al, 0, sizeof(*al));
                    al->x = pl_pg->x + (spawned_pg == 0u ? -14.0f : 14.0f);
                    al->y = pl_pg->y;
                    al->hp = 30; al->max_hp = 30;
                    al->appear_ticks = 12u; al->fire_cd = 10u; al->decay_ticks = 220u;
                    al->active = 1u;
                    al->owner = game->partner_in_turn;
                    al->voice = spawned_pg;
                    al->voice_ticks = spawned_pg ? 25u : 10u;
                    ++spawned_pg;
                }
            }
        }
    }
    /* Rebel passive (Player/Other_4.gml:54-55): portals heal half of missing HP! */
    if (game->player_race_id == NT_RACE_REBEL) {
        NtEntity *pl_reb = nt_entity_get(&game->entities, game->player);
        if (pl_reb && pl_reb->hp > 0 && pl_reb->hp < (int16_t)game->player_max_hp) {
            int16_t heal = (int16_t)(((int16_t)game->player_max_hp - pl_reb->hp) / 2);
            pl_reb->hp = (int16_t)(pl_reb->hp + heal);
            if (pl_reb->hp > (int16_t)game->player_max_hp) pl_reb->hp = (int16_t)game->player_max_hp;
        }
    }
    if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD)) {
        game->hammerhead_charges = 25u;
        game->hammerhead_hold = 0.0f;
    }
        if (nt_game_has_mutation(game, NT_MUT_STRONG_SPIRIT)) {
        const NtEntity *pl = nt_game_player(game);
        game->strong_spirit_can_refill = 1u; /* GenCont/Destroy_0.gml: can_spirit = 1 on new level */
        if (pl && !game->strong_spirit_ready && pl->hp >= (int16_t)game->player_max_hp &&
            game->player_max_hp > 1.0f) {
            game->strong_spirit_ready = 1u;
            game->strong_spirit_can_refill = 0u;
            game->strong_spirit_index = 0.0f;
            spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, pl->x, pl->y, 12u);
        }
    }
}

void nt_game_on_level_advance(NtGame *game, uint16_t next_area_id, uint16_t next_subarea)
{
    /* objects/GameCont/Other_5.gml:1-24 tracks nochest, same_weapons_for, hard. */
    size_t i;
    bool unopened_weapon_chest = false;
    const NtWeaponData *primary;
    uint16_t sig_a, sig_b;
    if (!game) return;
    game->proto_chest_active = 0u;
    /* Portal/Alarm_1.gml:6-12: a chicken sword left on the floor of 1-1. */
    if (game->current_area_id == 1 && game->current_subarea == 1u) {
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game->pickup_used[i] && game->pickup_storage[i].type == NT_PICKUP_WEAPON &&
                game->pickup_storage[i].weapon_id == 46u && game->black_swords < 8u) ++game->black_swords;
    }
    if (game->current_area_id == 100 && next_area_id != 100u) {
        ++game->crown_visits;
    }
    nt_game_record_waypoint(game, (int16_t)next_area_id, (uint8_t)next_subarea, (uint8_t)game->want_boss_loops);
    game->current_area_id = (int16_t)next_area_id;
    if (next_area_id == 106u) game->tried_hq = 1u; /* Player/Collision_Van: GameCont.triedhq; a Van in the HQ only dies */
    /* GameCont/Other_5.gml:136: hard += scrGameIsHardmode() ? 2 : 1 */
    game->level_hard = (uint16_t)(game->level_hard + (game->hardmode ? 2u : 1u));
    /* Hito 7 Etapa D: Patience (+1 skillpoint next level), Hammerhead (25 walls), Strong Spirit (recharge at full HP). */
    if (game->patience_pending) {
        ++game->skillpoints;
        game->patience_pending = 0u;
        game->patience_pick = 1u;
    }
    for_each_player(game, level_start_player, NULL);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const uint8_t t = game->pickup_storage[i].type;
        if (t == NT_PICKUP_WEAPON_CHEST || t == NT_PICKUP_BIG_WEAPON_CHEST ||
            t == NT_PICKUP_CURSED_CHEST || t == NT_PICKUP_CURSED_BIG_CHEST) {
            unopened_weapon_chest = true;
            break;
        }
    }
    if (unopened_weapon_chest && !(next_area_id == 1u && next_subarea == 1u))
        ++game->nochest;
    /* GameCont/Other_5.gml:148-151: unbroken RadChest/RadChestBig/RadMaggotChest increments noradch! */
    {
        bool unbroken_rad = false;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *en = &game->enemy_storage[i];
            if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
            if (strcmp(en->source->name, "RadChest") == 0 ||
                strcmp(en->source->name, "RadChestBig") == 0 ||
                strcmp(en->source->name, "RadMaggotChest") == 0) {
                unbroken_rad = true;
                break;
            }
        }
        if (unbroken_rad) ++game->noradch;
        else game->noradch = 0u;
    }
    primary = current_weapon(game);
    sig_a = primary ? primary->id : 0u;
    sig_b = game->secondary_weapon_id;
    if (sig_a > sig_b) { uint16_t tmp = sig_a; sig_a = sig_b; sig_b = tmp; }
    if (sig_a == game->last_weapon_sig_a && sig_b == game->last_weapon_sig_b)
        ++game->same_weapons_for;
    else {
        game->same_weapons_for = 0u;
        game->last_weapon_sig_a = sig_a;
        game->last_weapon_sig_b = sig_b;
    }
}

bool nt_game_add_pickup(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount)
{
    return add_pickup_typed(game, type, x, y, interaction_radius,
        weapon_id, amount, 0u);
}

/* scrPopChests.gml:29-55: of a chest type's makers, repeatedly drop the one
   nearest to a random point within 250px of the start until one is left. */
static bool pick_maker_chest(const NtGame *game, const uint8_t *flags, size_t limit,
    uint8_t mark, const size_t *used_cells, size_t used_count, NtRng *rng, size_t *out_cell)
{
    const NtEntity *player = nt_game_player(game);
    uint16_t cells[64];
    size_t n = 0u, i, u;
    for (i = 0; i < limit && n < 64u; ++i) {
        const uint8_t f = flags[i];
        const uint8_t kind = (uint8_t)(f & (NT_CANDIDATE_MARK_WEAPON | NT_CANDIDATE_MARK_AMMO));
        if (!(f & NT_CANDIDATE_CHEST) || (mark ? !(kind & mark) : kind != 0u)) continue;
        for (u = 0; u < used_count; ++u) if (used_cells[u] == i) break;
        if (u == used_count) cells[n++] = (uint16_t)i;
    }
    if (!n) return false;
    while (n > 1u) {
        const float ox = (player ? player->x : 0.0f) + (float)nt_rng_bounded(rng, 501u) - 250.0f;
        const float oy = (player ? player->y : 0.0f) + (float)nt_rng_bounded(rng, 501u) - 250.0f;
        size_t worst = 0u;
        float best = -1.0f;
        for (i = 0; i < n; ++i) {
            const float dx = (float)(cells[i] % game->map_width) * NT_GAME_TILE_SIZE + 16.0f - ox;
            const float dy = (float)(cells[i] / game->map_width) * NT_GAME_TILE_SIZE + 16.0f - oy;
            const float d = dx * dx + dy * dy;
            if (best < 0.0f || d < best) { best = d; worst = i; }
        }
        cells[worst] = cells[--n];
    }
    *out_cell = cells[0];
    return true;
}

static bool pick_chest_cell(const NtGame *game, const uint8_t *flags, size_t count,
    uint8_t mark, const size_t *used_cells, size_t used_count, NtRng *rng, size_t *out_cell)
{
    const NtEntity *player = nt_game_player(game);
    const size_t limit = count < (size_t)game->map_width * game->map_height ?
        count : (size_t)game->map_width * game->map_height;
    int pass;
    if (pick_maker_chest(game, flags, limit, mark, used_cells, used_count, rng, out_cell))
        return true;
    /* No maker of that type: the port still places the chest (the GML fallback,
       scrReplacePropWithChest, compares against infinity and never runs). */
    for (pass = 0; pass < 3; ++pass) {
        size_t i, best_count = 0, selected = limit;
        uint32_t best_distance = 0u;
        for (i = 0; i < limit; ++i) {
            uint32_t x, y, distance;
            size_t u;
            bool taken = false;
            if (pass == 0 && !(flags[i] & NT_CANDIDATE_CHEST)) continue;
            if (pass == 1 && !(flags[i] & NT_CANDIDATE_PROP)) continue;
            if (pass == 2 && (!game->tiles || game->tiles[i] != NT_TILE_FLOOR)) continue;
            for (u = 0; u < used_count; ++u) if (used_cells[u] == i) { taken = true; break; }
            if (taken) continue;
            x = (uint32_t)(i % game->map_width);
            y = (uint32_t)(i / game->map_width);
            for (u = 0; u < NT_GAME_PICKUP_CAPACITY; ++u) {
                const NtGamePickup *p = &game->pickup_storage[u];
                if (game->pickup_used[u] &&
                    fabsf(p->x - ((float)x * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f &&
                    fabsf(p->y - ((float)y * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f) {
                    taken = true; break;
                }
            }
            if (taken) continue;
            if (player && player->x >= 0.0f && player->y >= 0.0f) {
                const uint32_t px = (uint32_t)(player->x / NT_GAME_TILE_SIZE);
                const uint32_t py = (uint32_t)(player->y / NT_GAME_TILE_SIZE);
                const uint32_t dx = x > px ? x - px : px - x;
                const uint32_t dy = y > py ? y - py : py - y;
                distance = dx + dy;
            } else distance = (uint32_t)(i & 0xffffu);
            if (pass > 0 && distance <= 5u) continue;
            if (pass == 0) {
                if (distance > best_distance) {
                    best_distance = distance;
                    selected = i;
                    best_count = 1u;
                } else if (distance == best_distance &&
                    nt_rng_bounded(rng, (uint32_t)(++best_count)) == 0u) {
                    selected = i;
                }
            } else {
                if (distance >= best_distance) {
                    best_distance = distance;
                    selected = i;
                }
            }
        }
        if (selected < limit) {
            *out_cell = selected;
            return true;
        }
    }
    return false;
}

size_t nt_game_spawn_level_chests(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t area_id, uint16_t subarea, uint16_t max_subarea,
    uint16_t loops, uint32_t seed)
{
    size_t used_cells[4] = {0};
    size_t used_count = 0, spawned = 0, cell = 0;
    NtRng rng;
    const NtEntity *player;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    /* scrPopChests.gml:9-23 + GenCont/Alarm_0.gml:21,45-48 suppresses normal chests in
       Vault, Campfire, and HQ final subarea. Palace 7-3 spawns fixed Weapon+Ammo chests below. */
    if (area_id == nt_chest_area_vault || area_id == nt_chest_area_campfire ||
        (area_id == nt_chest_area_hq && subarea >= max_subarea)) return 0;
    nt_rng_seed(&rng, seed);
    player = nt_game_player(game);
    /* GenCont/Destroy_0.gml:141-166: Palace 7-3 spawns WeaponChest at (10016-32, 10000)
       and AmmoChest at (10016+32, 10000) relative to Player spawn (10016, 10016). */
    if (area_id == nt_chest_area_palace && subarea >= max_subarea) {
        const float base_x = player ? player->x - 16.0f :
            (float)(game->map_width / 2u) * NT_GAME_TILE_SIZE;
        const float base_y = player ? player->y - 32.0f :
            (float)(game->map_height / 2u) * NT_GAME_TILE_SIZE;
        if (add_pickup_typed(game, NT_PICKUP_WEAPON_CHEST, base_x - 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, base_x + 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        return spawned;
    }
    /* GenCont/Alarm_2.gml:68-69 spawns GiantWeaponChests in area_crib. */
    if (area_id == nt_chest_area_crib) {
        size_t k;
        for (k = 0; k < 2u; ++k) {
            if (!pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_WEAPON, used_cells, used_count, &rng, &cell))
                break;
            used_cells[used_count++] = cell;
            /* GenCont/Alarm_2.gml:63-69: crwn_love turns them into GiantAmmoChests. */
            if (add_pickup_typed(game, nt_game_has_crown(game, NT_CROWN_LOVE) ?
                NT_PICKUP_GIANT_AMMO_CHEST : NT_PICKUP_GIANT_WEAPON_CHEST,
                (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                0.0f, 0u, 0, 0u)) ++spawned;
        }
        return spawned;
    }
    /* 1) WeaponChest slot (scrPopChests.gml:3-69, 157-189). */
    if (pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_WEAPON, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if (nt_game_has_crown(game, NT_CROWN_LOVE)) { /* scrPopChests.gml:125-137 */
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (area_id == nt_chest_area_cursed_caves) {
            if (add_pickup_typed(game, NT_PICKUP_CURSED_BIG_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->players[0].crown_id >= (uint8_t)NT_CROWN_DEATH && area_id != 101 &&
            area_id != 103 &&
            nt_rng_bounded(&rng, 7u) < (nt_game_has_crown(game, NT_CROWN_CURSES) ? 4u : 1u)) {
            /* WeaponChest/Create_0.gml:6-13 */
            if (add_pickup_typed(game, NT_PICKUP_CURSED_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->nochest > 0u && nt_rng_bounded(&rng, 4u) < game->nochest) {
            if (add_pickup_typed(game, NT_PICKUP_BIG_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->same_weapons_for > 4u &&
            nt_rng_bounded(&rng, 100u) < (uint32_t)(game->same_weapons_for - 4u)) {
            if (nt_game_spawn_enemy(game, "WepMimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else {
            /* GenCont/Alarm_1.gml:88-93: the Mansion turns WeaponChests gold. */
            if (add_pickup_typed(game, area_id == 103u ? NT_PICKUP_GOLD_CHEST :
                    NT_PICKUP_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 2) AmmoChest slot (scrPopChests.gml:3-69; AmmoChest/Create_0.gml:10-13). */
    if (pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_AMMO, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if ((area_id >= 4u || loops > 0u) && nt_rng_bounded(&rng, 41u) == 0u) {
            /* AmmoChest/Create_0.gml: !irandom(40) */
            if (add_pickup_typed(game, NT_PICKUP_IDPD_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if ((area_id >= nt_chest_area_sewers || loops > 0u) &&
            nt_rng_bounded(&rng, 11u) == 0u) {
            if (nt_game_spawn_enemy(game, "Mimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else if (!(area_id == nt_chest_area_palace && subarea == max_subarea) &&
            nt_rng_bounded(&rng, 4u) == 0u) {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST_MYSTERY, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 3b) Open Mind (scrPopChests.gml:25): +1 extra Weapon/Ammo chest per level! */
    if (nt_game_has_mutation(game, NT_MUT_OPEN_MIND) &&
        pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_AMMO, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if (add_pickup_typed(game, (nt_rng_bounded(&rng, 2u) == 0u) ? NT_PICKUP_WEAPON_CHEST : NT_PICKUP_AMMO_CHEST,
            cx, cy, 0.0f, 0u, 0, 0u))
            ++spawned;
    }
    /* 4) RadChest and its permutations (scrPopChests.gml:66-121). */
    if (pick_chest_cell(game, flags, count, 0u, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const char *canister = "RadChest";
        bool health = false;
        if (team_race(game, NT_RACE_ROGUE)) {
            if (add_pickup_typed(game, NT_PICKUP_ROGUE_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
            return spawned;
        }
        if (game->noradch >= 2u && !game->horror_spawned) {
            game->horror_spawned = 1u;
            canister = "HostileHorror";
        } else if (game->noradch > 0u) {
            canister = "RadChestBig";
        } else if (player && (float)player->hp < game->player_max_hp * 0.5f &&
                   nt_rng_bounded(&rng, 2u) == 0u) {
            health = true;
        } else if (area_id == 1u && (flags[cell] & NT_CANDIDATE_STYLEB) &&
                   nt_rng_bounded(&rng, 3u) == 0u) {
            canister = "RadMaggotChest";
        }
        if (nt_game_has_crown(game, NT_CROWN_LOVE)) {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (health || (nt_game_has_crown(game, NT_CROWN_LIFE) &&
                   strcmp(canister, "HostileHorror") != 0)) {
            if ((area_id >= nt_chest_area_sewers || loops >= 1u) &&
                nt_rng_bounded(&rng, 51u) == 0u) {
                if (nt_game_spawn_enemy(game, "SuperMimic", cx, cy, nt_rng_next(&rng)))
                    ++spawned;
            } else if (add_pickup_typed(game, NT_PICKUP_HEALTH_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
            (void)nt_game_spawn_enemy(game, canister, cx, cy, nt_rng_next(&rng));
        }
    }
    /* scrPopChests.gml:162-164: hard mode opens the run with a BigWeaponChest. */
    if (game->hardmode && loops <= game->hardmode && area_id == 1u && subarea == 1u && player &&
        add_pickup_typed(game, NT_PICKUP_BIG_WEAPON_CHEST, player->x, player->y, 0.0f, 0u, 0, 0u))
        ++spawned;
    return spawned;
}

static bool spawn_drop_roll(NtGame *game, const NtEnemyDropData *drop,
    float x, float y, uint32_t seed)
{
    const NtWeaponData *w1, *w2;
    NtRng rng;
    float need = 0.0f, chance;
    uint8_t ammo_type;
    uint16_t ammo_amount, capacity;
    NtEntity *player;
    player = nt_entity_get(&game->entities, game->player);
    if (!player) return false;
    w1 = current_weapon(game);
    w2 = game->secondary_weapon_id ? nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    /* scrDrop.gml:35-56 sums ammo need across both weapon slots. */
    if (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u && nt_ammo_type_capacity[w1->ammo_type]) {
        const float cap = (float)nt_ammo_type_capacity[w1->ammo_type];
        if ((float)game->ammo[w1->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w1->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    if (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u && nt_ammo_type_capacity[w2->ammo_type]) {
        const float cap = (float)nt_ammo_type_capacity[w2->ammo_type];
        if ((float)game->ammo[w2->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w2->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    chance = drop->pickup_chance * need; /* scrDrop.gml:58 */
    if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW)) chance *= 1.4f; /* scrDrop.gml:27-28 */
    if (nt_game_has_crown(game, NT_CROWN_RISK)) /* scrDrop.gml:54 */
        chance *= player->hp >= (int16_t)game->player_max_hp ? 1.5f : 0.5f;
    nt_rng_seed(&rng, seed);
    if ((float)(nt_rng_next(&rng) % 100u) < chance) {
        if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW))
            spawn_player_fx(game, NT_PFX_RABBIT_PAW, false, x, y, 8u);
        if (rng_unit(&rng) * game->player_max_hp > player->hp &&
            (float)(nt_rng_next(&rng) % 300u) / 100.0f < (game->hardmode ? 1.5f : 2.0f) &&
            !nt_game_has_crown(game, NT_CROWN_LIFE) &&
            player->hp < (int16_t)game->player_max_hp) {
            return nt_game_add_pickup(game, NT_PICKUP_HEALTH, x, y, 32.0f,
                0u, (int16_t)nt_area1_hp_pickup);
        }
        if (nt_game_has_crown(game, NT_CROWN_GUNS)) return false; /* no ammo drops */
        ammo_type = decide_ammo_type(game, true);
        capacity = ammo_type <= 5u ? nt_game_ammo_cap(game, ammo_type) : 0u;
        ammo_amount = ammo_type <= 5u ? nt_game_ammo_pickup_amount(game, ammo_type) : 0u;
        if (!ammo_amount || !capacity || game->ammo[ammo_type] >= capacity)
            return false;
        return add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 32.0f, 0u,
            (int16_t)ammo_amount, ammo_type);
    }
    /* scrDrop.gml:77-90: enemy weapon drop. */
    {
        /* Heavy Heart (scrDrop.gml): 2.5x enemy weapon drop chance! */
        const float wchance = (drop->weapon_chance +
                (nt_game_has_crown(game, NT_CROWN_GUNS) ? 9.0f : 0.0f)) *
            (nt_game_has_mutation(game, NT_MUT_HEAVY_HEART) ? 2.5f : 1.0f);
        if (wchance > 0.0f && (float)(nt_rng_next(&rng) % 100u) < wchance) {
            const uint16_t wep_id = decide_slice_weapon(game, 0);
            return spawn_weapon_pickup(game, x, y, wep_id, true, false, true);
        }
    }
    return false;
}

/* One roll per scrDrop call of the object's Destroy (Mimic, SnowTank, RhinoFreak... call twice). */
bool nt_game_spawn_enemy_drop(NtGame *game, const char *enemy_name,
    float x, float y, uint32_t seed)
{
    size_t i;
    bool dropped = false;
    uint32_t n = 0u;
    if (!game || !enemy_name) return false;
    for (i = 0; i < nt_area1_drop_count; ++i)
        if (strcmp(nt_area1_drop_data[i].enemy_name, enemy_name) == 0)
            dropped |= spawn_drop_roll(game, &nt_area1_drop_data[i], x, y, seed ^ (n++ * 0x9E3779B9u));
    return dropped;
}

static void service_pending_pickup(NtGame *game)
{
    NtGamePickup *slot = NULL;
    NtHandle handle;
    if (!game || !game->pending_pickup_count) return;
    handle = nt_pool_alloc(&game->pickup_pool, (void **)&slot);
    if (handle.index == UINT16_MAX || !slot) return;
    *slot = game->pending_pickup_storage[game->pending_pickup_head];
    memset(&game->pending_pickup_storage[game->pending_pickup_head], 0,
        sizeof(game->pending_pickup_storage[game->pending_pickup_head]));
    game->pending_pickup_head = (game->pending_pickup_head + 1u) %
        NT_GAME_PENDING_PICKUP_CAPACITY;
    --game->pending_pickup_count;
}

void nt_game_set_portal_destination(NtGame *game, float x, float y)
{
    if (!game) return;
    /* Retained as a debug destination setter; never creates a portal by itself. */
    game->portal_x = x; game->portal_y = y;
}

static const char *cuz_sprite(const NtGame *game)
{
    if (game->cuz_state == NT_CUZ_HORN) return "sprCuzHorn";
    if (game->cuz_crying) return "sprCuzCry"; /* VenuzTV/Destroy_0.gml:16-23 */
    switch (game->cuz_state) {
    case NT_CUZ_FROM: return "sprCuzInteractFrom";
    case NT_CUZ_HEYA: return "sprCuzInteract";
    case NT_CUZ_TO: return "sprCuzInteractTo";
    default: return "sprCuzIdle";
    }
}

/* YungCuz/Create_0.gml:1 (image_speed 0.4) and Other_7.gml: state changes at animation end. */
static void step_cuz(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    const char *name = cuz_sprite(game);
    float frames = 40.0f;
    bool far_away;
    if (strcmp(name, "sprCuzHorn") == 0) frames = 22.0f;
    else if (strcmp(name, "sprCuzCry") == 0) frames = 15.0f;
    else if (strcmp(name, "sprCuzInteract") == 0) frames = 20.0f;
    else if (strcmp(name, "sprCuzIdle") != 0) frames = 4.0f;
    game->cuz_anim += 0.4f;
    if (game->cuz_anim < frames) return;
    game->cuz_anim -= frames;
    if (game->cuz_crying) { game->cuz_state = NT_CUZ_IDLE; return; }
    /* distance_to_object(Player) > 64, measured between centres (32x32 masks). */
    far_away = !player || hypotf(player->x - game->cuz_x, player->y - game->cuz_y) > 80.0f;
    if (far_away) {
        if (game->cuz_state == NT_CUZ_IDLE) return;
        if (game->cuz_state == NT_CUZ_TO) game->cuz_state = NT_CUZ_IDLE;
        else {
            emit_sfx(game, NT_SND_sndCuzBye, NT_SFX_PLAY);
            game->cuz_state = NT_CUZ_TO;
        }
    } else if (game->cuz_state != NT_CUZ_HEYA) {
        if (game->cuz_state == NT_CUZ_FROM) game->cuz_state = NT_CUZ_HEYA;
        else {
            emit_sfx(game, NT_SND_sndCuzGreet, NT_SFX_PLAY);
            game->cuz_state = NT_CUZ_FROM;
        }
    }
}

void nt_game_seat_cuz(NtGame *game, float couch_x, float couch_y)
{
    bool venuz;
    if (!game || !game->cuz_active) return;
    venuz = game->player_race_id == NT_RACE_VENUZ;
    game->cuz_x = couch_x + (venuz ? -12.0f : 21.0f);
    game->cuz_y = couch_y;
    game->cuz_mirrored = venuz ? 0u : 1u;
}

void nt_game_break_desk(NtGame *game)
{
    if (!game || !game->desk_pending) return;
    game->desk_pending = 0u;
    (void)nt_game_spawn_boss(game, NT_BOSS_LAST, game->desk_x, game->desk_y - 24.0f,
        (uint32_t)game->desk_loops);
}

void nt_game_press_horn(NtGame *game)
{
    if (!game || game->player_race_id != NT_RACE_VENUZ) return;
    nt_game_add_screenshake(game, 5.0f);
    emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisHorn : NT_SND_sndVenuz,
        NT_SFX_PLAY);
    if (!game->cuz_active) return;
    game->cuz_state = NT_CUZ_HORN;
    game->cuz_anim = 0.0f;
    emit_sfx(game, NT_SND_sndCuzHorn, NT_SFX_PLAY);
}

void nt_area_map_name(int area, unsigned subarea, unsigned loops, char *out, size_t size)
{
    int used;
    if (!out || !size) return;
    if (area == 106) used = snprintf(out, size, "HQ%u", subarea);
    else if (area == 107) used = snprintf(out, size, "$$$");
    else if (area > 100) used = snprintf(out, size, "%d-?", area - 100);
    else if (area == 100) used = snprintf(out, size, "???");
    else used = snprintf(out, size, "%d-%u", area, subarea);
    if (loops && used > 0 && (size_t)used < size)
        (void)snprintf(out + used, size - (size_t)used, " L%u", loops);
}

/* scrWallBreakSound: the area is already the destination while a secret portal opens. */
static void emit_wall_break(NtGame *game)
{
    const int area = game->secret_portal_area >= 100 ? game->secret_portal_area :
        game->current_area_id;
    uint16_t id = NT_SND_sndWallBreak;
    switch (area) {
    case 2: case 7: case 102: case 103: case 107: id = NT_SND_sndWallBreakBrick; break;
    case 3: id = NT_SND_sndWallBreakScrap; break;
    case 4: case 104: id = NT_SND_sndWallBreakCrystal; break;
    case 6: id = NT_SND_sndWallBreakLabs; break;
    case 105: id = NT_SND_sndWallBreakJungle; break;
    case 101: id = NT_SND_sndOasisExplosionSmall; break;
    default: break;
    }
    nt_sfx_push(&game->sfx, id, NT_SFX_PLAY, 0.2f, 0.4f, 0.0f);
}

void nt_game_set_area_id(NtGame *game, int16_t area_id)
{
    if (!game) return;
    game->current_area_id = area_id;
    if (area_id == 106) game->tried_hq = 1u; /* however the HQ was reached, its Vans cannot be boarded again */
}

/* IDPDSpawn/Alarm_1.gml: choose(1, 1, 2, 3), gated by popolevel. */
static void spawn_idpd_units(NtGame *game, float x, float y)
{
    static const uint8_t kinds[4] = {1u, 1u, 2u, 3u};
    const bool elite = game->want_boss_loops > (game->current_area_id == 0 ? 1u : 0u) &&
        nt_rng_bounded(&game->rng, 5u) == 0u;
    uint8_t dir;
    if ((int)game->want_boss_loops - (game->current_area_id == 0 ? 1 : 0) >= 3) {
        (void)spawn_enemy_with_flags(game, "PopoFreak", x, y, nt_rng_next(&game->rng), 0u);
        return;
    }
    do {
        dir = kinds[nt_rng_bounded(&game->rng, 4u)];
    } while ((dir == 3u && game->popo_level < 3.0f) || (dir == 2u && game->popo_level < 5.0f));
    if (dir == 1u) {
        if (elite) {
            (void)spawn_enemy_with_flags(game, "EliteGrunt", x, y, nt_rng_next(&game->rng), 0u);
        } else {
            (void)spawn_enemy_with_flags(game, "Grunt", x - 2.0f, y, nt_rng_next(&game->rng), 0u);
            (void)spawn_enemy_with_flags(game, "Grunt", x + 2.0f, y, nt_rng_next(&game->rng), 0u);
        }
    } else {
        const char *name = dir == 2u ? (elite ? "EliteShielder" : "Shielder") :
            (elite ? "EliteInspector" : "Inspector");
        (void)spawn_enemy_with_flags(game, name, x, y, nt_rng_next(&game->rng), 0u);
    }
}

NtHandle nt_game_portal_spawn(NtGame *game, NtPortalKind kind,
    float x, float y, bool allow_inactive_debug)
{
    const NtHandle invalid = { UINT16_MAX, 0u };
    const NtPortalDef *def;
    NtHandle h;
    NtGamePortal *p;
    void *slot_ptr = NULL;
    if (!game) return invalid;
    def = nt_portal_def_get(kind);
    if (!def) return invalid;
    if (!def->active_in_normal_run && !allow_inactive_debug) return invalid;
    h = nt_pool_alloc(&game->portal_pool, &slot_ptr);
    if (h.index == UINT16_MAX || !slot_ptr) return invalid;
    p = (NtGamePortal *)slot_ptr;
    memset(p, 0, sizeof(*p));
    p->slot = h;
    p->kind = kind;
    p->x = x;
    p->y = y;
    p->image_index = 0.0f;
    p->state_ticks = 0u;
    p->lifetime_ticks = def->lifetime_ticks;
    p->active = 1u;
    p->shock_done = 0u;
    if (kind == NT_PORTAL_IDPD_SPAWN || kind == NT_PORTAL_VAN_SPAWN) {
        /* IDPDSpawn/Create_0: alarm0 = 40 + 3n. VanSpawn/Create_0: 40 + 10n (n counts itself). */
        unsigned n = 0u;
        size_t i;
        for (i = 0u; i < NT_GAME_PORTAL_CAPACITY; ++i)
            if (game->portal_used[i] && game->portal_storage[i].active &&
                game->portal_storage[i].kind == kind) ++n;
        p->lifetime_ticks = (uint16_t)(40u + n * (kind == NT_PORTAL_IDPD_SPAWN ? 3u : 10u));
        emit_sfx(game, kind == NT_PORTAL_IDPD_SPAWN ? NT_SND_sndIDPDPortalSpawn :
            NT_SND_sndVanWarning, NT_SFX_PLAY);
    }
    if (kind == NT_PORTAL_VAN_SPAWN) /* VanSpawn/Create_0: PortalClear at once */
        clear_walls_box(game, x, y, 32.0f);
    if (kind == NT_PORTAL_IDPD_SPAWN) {
        /* IDPDSpawn/Create_0.gml: it lands on a floor 96..192 px from the player. */
        const NtEntity *pl = nt_game_player(game);
        unsigned attempt;
        game->popo_level += 1.0f;
        for (attempt = 0u; pl && game->tiles && attempt < 32u; ++attempt) {
            const float ang = (float)nt_rng_bounded(&game->rng, 360u) * 0.01745329252f;
            const float len = 96.0f + (float)nt_rng_bounded(&game->rng, 96u);
            const float px = floorf((pl->x + cosf(ang) * len) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = floorf((pl->y - sinf(ang) * len) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
            if (px > 0.0f && py > 0.0f && hypotf(px - pl->x, py - pl->y) > 64.0f && !blocked(game, px, py)) {
                p->x = px;
                p->y = py;
                break;
            }
        }
    }
    if (kind == NT_PORTAL_CLEAR) {
        /* PortalClear/Create_0.gml:1 + Collision_Wall.gml:1-6: clear 64x64 (+-32 px), live 5 ticks. */
        p->state = NT_PORTAL_STATE_IDLE;
        if (def->clear_half_extent > 0.0f)
            clear_walls_box(game, x, y, def->clear_half_extent);
    } else if (def->spawn_frames > 0u) {
        p->state = NT_PORTAL_STATE_SPAWNING;
    } else {
        p->state = NT_PORTAL_STATE_IDLE;
    }
    return h;
}

const NtGamePortal *nt_game_portal_get(const NtGame *game, NtHandle handle)
{
    if (!game || handle.index >= NT_GAME_PORTAL_CAPACITY) return NULL;
    if (!game->portal_used[handle.index] ||
        game->portal_generations[handle.index] != handle.generation) return NULL;
    return &game->portal_storage[handle.index];
}

const NtGamePortal *nt_game_portal_first_exit(const NtGame *game)
{
    size_t i;
    if (!game) return NULL;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        const NtGamePortal *p = &game->portal_storage[i];
        if (!game->portal_used[i] || !p->active) continue;
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO || p->kind == NT_PORTAL_BIG)
            return p;
    }
    return NULL;
}

size_t nt_game_live_portals(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i)
        if (game->portal_used[i] && game->portal_storage[i].active) ++count;
    return count;
}

/* Throne2Ball/Step_0.gml:22-34: an IDPDPortalCharge with sprNothingBeamParticle, put 16..48 px from the
   ball in a random direction, alarm[0] = 10, moving toward the ball at distance/20 per tick. */
static void spawn_beam_charge_particle(NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        float a, d;
        if (s->active) continue;
        a = shake_random(game, 3.14159265f);
        d = 16.0f + (shake_random(game, 1.0f) * 0.5f + 0.5f) * 32.0f;
        s->x = x + cosf(a) * d; s->y = y + sinf(a) * d;
        s->vx = (x - s->x) / 20.0f;
        s->vy = (y - s->y) / 20.0f;
        s->frame = 10.0f;
        s->frame_speed = (float)((i * 7u) & 3u); /* image_index = random(4) */
        s->variant = NT_PORTAL_SPARK_BEAM;
        s->active = 1u;
        return;
    }
}

static void spawn_charge_particle(NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        float speed, px, py, d;
        if (s->active) continue;
        px = x + shake_random(game, 48.0f);
        py = y + shake_random(game, 48.0f);
        d = hypotf(x - px, y - py);
        speed = 2.5f + shake_random(game, 0.5f);
        if (d < 1.0f) return;
        s->x = px; s->y = py;
        s->vx = (x - px) / d * speed;
        s->vy = (y - py) / d * speed;
        s->frame = d / speed + 1.0f;
        s->frame_speed = (float)((i * 7u) & 3u); /* image_index = random(4) */
        s->variant = NT_PORTAL_SPARK_CHARGE;
        s->active = 1u;
        return;
    }
}

static void step_portal_pool(NtGame *game)
{
    size_t i;
    if (!game) return;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        NtGamePortal *p = &game->portal_storage[i];
        const NtPortalDef *def;
        if (!game->portal_used[i] || !p->active) continue;
        def = nt_portal_def_get(p->kind);
        if (!def) {
            p->active = 0u;
            (void)nt_pool_release(&game->portal_pool, p->slot);
            continue;
        }
        ++p->state_ticks;
        if (p->kind == NT_PORTAL_CLEAR) {
            if (p->lifetime_ticks > 0u) --p->lifetime_ticks;
            if (p->lifetime_ticks == 0u) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
            continue;
        }
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO || p->kind == NT_PORTAL_BIG) {
            const float idle_mod = (float)(def->idle_frames ? def->idle_frames : 4u);
            p->x = game->portal_x;
            p->y = game->portal_y;
            if (!game->portal_active) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            } else if (game->portal_transition_ready) {
                p->state = NT_PORTAL_STATE_DONE;
                p->image_index = (float)(def->disappear_frames ? def->disappear_frames - 1u : 0u);
            } else if (game->portal_player_hidden) {
                p->state = NT_PORTAL_STATE_DISAPPEARING;
                p->image_index = (float)(nt_game_portal_anim_ticks(game, true) - game->portal_disappear_ticks) *
                    def->anim_speed;
            } else if (game->portal_spawn_ticks > 0u) {
                p->state = NT_PORTAL_STATE_SPAWNING;
                p->image_index = (float)(nt_game_portal_anim_ticks(game, false) - game->portal_spawn_ticks) *
                    def->anim_speed;
            } else if (game->portal_entering) {
                p->state = NT_PORTAL_STATE_CLOSING;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            } else {
                p->state = NT_PORTAL_STATE_IDLE;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            }
            continue;
        }
        /* IDPDSpawn / VanSpawn: Start -> Charge until alarm0, then the Close animation, with the
           payload 12 ticks into it (alarm1). Charge particles: Step_0.gml. */
        {
            const bool van = p->kind == NT_PORTAL_VAN_SPAWN;
            const unsigned life = p->lifetime_ticks;
            const unsigned t = p->state_ticks;
            if (t < life) {
                const unsigned start = (unsigned)ceilf((float)def->spawn_frames / def->anim_speed);
                if (!van && t < start) {
                    p->state = NT_PORTAL_STATE_SPAWNING;
                    p->image_index = (float)t * def->anim_speed;
                } else {
                    p->state = van ? NT_PORTAL_STATE_SPAWNING : NT_PORTAL_STATE_IDLE;
                    p->image_index = fmodf((float)t * def->anim_speed,
                        (float)(van ? def->spawn_frames : def->idle_frames));
                    spawn_charge_particle(game, p->x, p->y);
                }
                continue;
            }
            p->state = NT_PORTAL_STATE_DISAPPEARING;
            p->image_index = (float)(t - life) * def->anim_speed;
            if (!p->shock_done && t >= life + 12u) {
                p->shock_done = 1u;
                if (van) {
                    static const int8_t at[4][2] = {{-32, 0}, {32, 0}, {0, 32}, {0, -32}};
                    unsigned k;
                    for (k = 0u; k < 4u; ++k)
                        clear_walls_box(game, p->x + at[k][0], p->y + at[k][1], 32.0f);
                    emit_sfx(game, NT_SND_sndVanPortal, NT_SFX_PLAY);
                    (void)nt_game_spawn_boss(game, NT_BOSS_VAN, p->x, p->y,
                        game->want_boss_loops ? game->want_boss_loops : 1u);
                } else {
                    clear_walls_box(game, p->x, p->y, 32.0f);
                    spawn_idpd_units(game, p->x, p->y);
                }
            }
            if (p->image_index >= (float)def->disappear_frames) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
        }
    }
}

unsigned nt_game_portal_anim_ticks(const NtGame *game, bool closing)
{
    const NtGamePortal *p = nt_game_portal_first_exit(game);
    const NtPortalDef *def = nt_portal_def_get(p ? p->kind : NT_PORTAL_EXIT_NORMAL);
    return def ? (unsigned)ceilf((float)(closing ? def->disappear_frames : def->spawn_frames) /
        def->anim_speed) : 1u;
}

static bool collect_pickup(NtGame *game, size_t nearest);
static bool collect_pickup_for_player_in_turn(NtGame *game, size_t nearest);

/* WantPopo/Step_0.gml: once enough enemies are dead, two IDPD portals. */
static void service_want_popo(NtGame *game)
{
    unsigned alive;
    if (!game->popo_waiting || game->debug_map_active) return;
    alive = (unsigned)nt_game_logical_enemies(game);
    if (!game->popo_base) game->popo_base = (uint16_t)(alive ? alive : 1u);
    while (game->popo_waiting &&
           (!alive || (float)alive < (float)game->popo_base * game->popo_moment[game->popo_waiting - 1u])) {
        const NtEntity *pl = nt_game_player(game);
        --game->popo_waiting;
        if (!pl) return;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
    }
}

/* Corpse/Alarm_0.gml:1-6: no exit while the vault crown or statues remain, in the Crib, or with a
   live RadMaggotChest. */
static bool exit_portal_blocked(const NtGame *game)
{
    size_t i;
    if (game->current_area_id == 107) return true;
    /* BigDogExplo is still to leave its ScrapBossCorpse pieces, which open the portal. */
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (game->boss_used[i] && game->boss_storage[i].active && game->boss_storage[i].dead &&
            (game->boss_storage[i].boss_id == NT_BOSS_SCRAP ||
             game->boss_storage[i].boss_id == NT_BOSS_FROG_QUEEN) && game->boss_storage[i].dead_ticks > 0u)
            return true;
    if (game->current_area_id == 100 && game->vault_pickup_active) return true;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (game->enemy_used[i] && e->active && e->source &&
            strcmp(e->source->name, "RadMaggotChest") == 0) return true;
    }
    return false;
}

static void update_popo_revive(NtGame *game)
{
    size_t r, i;
    for (r = 0u; r < 4u; ++r) {
        NtGameCorpse *best = NULL;
        float bd = 1.0e9f;
        if (!game->popo_revive[r].active || --game->popo_revive[r].ticks) continue;
        for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i) {
            NtGameCorpse *c = &game->corpse_storage[i];
            const float d = hypotf(c->x - game->popo_revive[r].x, c->y - game->popo_revive[r].y);
            if (c->active && d < bd) { bd = d; best = c; }
        }
        if (!best || game->portal_active) { game->popo_revive[r].active = 0u; continue; }
        if (!game->popo_revive[r].phase) { /* WantRevivePopoFreak/Alarm_0 */
            game->popo_revive[r].phase = 1u;
            game->popo_revive[r].ticks = 15u;
            game->popo_revive[r].x = best->x;
            game->popo_revive[r].y = best->y;
            emit_sfx(game, NT_SND_sndFreakPopoReviveArea, NT_SFX_PLAY);
            continue;
        }
        game->popo_revive[r].active = 0u; /* RevivePopoFreak/Alarm_0 */
        if (blocked(game, best->x, best->y)) continue;
        if (spawn_enemy_with_flags(game, "PopoFreak", best->x, best->y, nt_rng_next(&game->rng), 0u)) {
            best->active = 0u;
            if (game->enemies_killed) --game->enemies_killed;
            emit_sfx(game, NT_SND_sndFreakPopoRevive, NT_SFX_PLAY);
        }
    }
}

static void update_portal(NtGame *game)
{
    NtEntity *player;
    float dx, dy, distance, step;
    if (!game) return;
    if (game->debug_map_active) {
        step_portal_pool(game);
        return;
    }
    if (game->portal_active) ++game->portal_animation_ticks;
    if (!game->portal_active && game->portal_candidate_valid && !game->desk_pending && !game->tutorial_hold &&
        !exit_portal_blocked(game) &&
        /* Horror Ultra B: Anomaly (GameCont/Step_0.gml:81): portal opens early when <= 3 enemies remain! */
        (nt_game_logical_enemies(game) == 0u ||
         (team_ultra(game, NT_RACE_HORROR, 2u) && nt_game_logical_enemies(game) <= 3u))) {
        if (game->portal_candidate_corpse_index < NT_GAME_CORPSE_CAPACITY) {
            const NtGameCorpse *corpse = &game->corpse_storage[
                game->portal_candidate_corpse_index];
            if (corpse->active) {
                game->portal_candidate_x = corpse->x;
                game->portal_candidate_y = corpse->y;
            }
        }
        if (game->portal_candidate_delay) {
            --game->portal_candidate_delay;
            step_portal_pool(game);
            return;
        }
        game->portal_x = game->portal_candidate_x;
        game->portal_y = game->portal_candidate_y;
        game->portal_active = true;
        game->portal_animation_ticks = 0u;
        /* Register exit portal in unified NtPool (Portal/Create_0.gml:17-20: HQ uses PopoPortal). */
        (void)nt_game_portal_spawn(game,
            (game->current_area_id == 106) ? NT_PORTAL_EXIT_IDPD : NT_PORTAL_EXIT_NORMAL,
            game->portal_x, game->portal_y, false);
    }
    if (!game->portal_active) game->portal_open_done = 0u;
    else if (!game->portal_open_done) {
        /* Portal/Create_0.gml: every way of opening an exit portal runs through here. */
        size_t hi;
        game->portal_open_done = 1u;
        game->portal_spawn_ticks = (uint8_t)nt_game_portal_anim_ticks(game, false);
        {
            const NtGamePortal *ex = nt_game_portal_first_exit(game);
            if (ex && ex->kind == NT_PORTAL_BIG) /* BigPortal/Collision_Wall: 96x96 */
                clear_walls_box(game, game->portal_x, game->portal_y, 48.0f);
        }
        for (hi = 0u; hi < NT_GAME_PROJECTILE_CAPACITY; ++hi)
            if (game->projectile_used[hi] && game->projectile_storage[hi].hostile)
                release_projectile(game, hi, PROJECTILE_DESTROY_HIT);
        if (team_race(game, NT_RACE_ROGUE)) {
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, game->portal_x, game->portal_y, false);
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, game->portal_x, game->portal_y, false);
            game->popo_level -= 1.5f;
        }
        portal_clear_overlapping_walls(game);
        /* Portal/Create_0.gml:14 PortalShock (radius ~72 px): open nearby chests & break RadChests! */
        {
            size_t pi, ei;
            for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
                if (!game->pickup_used[pi] || !is_chest_pickup(game->pickup_storage[pi].type)) continue;
                if (hypotf(game->pickup_storage[pi].x - game->portal_x,
                    game->pickup_storage[pi].y - game->portal_y) <= 72.0f)
                    (void)collect_pickup(game, pi);
            }
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || !en->is_prop || !en->source) continue;
                if (strcmp(en->source->name, "RadChest") != 0 &&
                    strcmp(en->source->name, "RadChestBig") != 0 &&
                    strcmp(en->source->name, "RadMaggotChest") != 0) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - game->portal_x, ee->y - game->portal_y) <= 72.0f)
                    (void)nt_game_damage_enemy(game, en->entity, 999.0f, 0.0f, 0.0f);
            }
        }
    }
    if (!game->portal_active) { step_portal_pool(game); return; }
    if (game->portal_spawn_ticks) --game->portal_spawn_ticks;
    if (game->portal_spawn_ticks) { step_portal_pool(game); return; } /* Portal/Other_7.gml:1-12 */
    player = nt_entity_get(&game->entities, game->player);
    if (!player) { step_portal_pool(game); return; }
    if (game->portal_entering) {
        if (!game->portal_player_hidden && game->portal_entry_ticks) {
            float suck_dx = game->portal_x - player->x;
            float suck_dy = game->portal_y - player->y;
            float suck_distance = hypotf(suck_dx, suck_dy);
            --game->portal_entry_ticks;
            game->portal_entry_rotation -= 30.0f; /* Portal/Create_0.gml:43 */
            if (suck_distance > 0.0f) {
                const float suck_step = suck_distance > 5.0f ? 5.0f : suck_distance;
                const float next_x = player->x + suck_dx / suck_distance * suck_step;
                const float next_y = player->y + suck_dy / suck_distance * suck_step;
                if (!blocked(game, next_x, player->y)) player->x = next_x;
                if (!blocked(game, player->x, next_y)) player->y = next_y;
            }
            if (!game->portal_entry_ticks) {
                game->portal_player_hidden = true;
                game->portal_sucking = false;
                game->portal_disappear_ticks = (uint8_t)nt_game_portal_anim_ticks(game, true);
            }
            step_portal_pool(game);
            return;
        }
        if (game->portal_player_hidden && game->portal_disappear_ticks) {
            --game->portal_disappear_ticks;
            if (!game->portal_disappear_ticks) game->portal_transition_ready = true;
            step_portal_pool(game);
            return;
        }
        if (game->portal_transition_ready) { step_portal_pool(game); return; }
    }
    dx = game->portal_x - player->x; dy = game->portal_y - player->y;
    distance = hypotf(dx, dy);
    {
        const NtGamePortal *ex = nt_game_portal_first_exit(game);
        if (ex && ex->kind == NT_PORTAL_BIG && distance > 16.0f &&
            !enemy_line_blocked(game, player->x, player->y, game->portal_x, game->portal_y) &&
            (fabsf(dx) > 48.0f || fabsf(dy) > 48.0f)) {
            /* BigPortal/Step_0.gml:30-45: pulls from anywhere in sight at 5 px per tick. */
            game->portal_sucking = true;
            game->portal_entry_rotation -= 30.0f;
            player->x += dx / distance * 5.0f;
            player->y += dy / distance * 5.0f;
            step_portal_pool(game);
            return;
        }
        if (ex && ex->kind == NT_PORTAL_BIG && fabsf(dx) <= 48.0f && fabsf(dy) <= 48.0f) {
            /* BigPortal/Other_7.gml: going round the loop reloads and uncurses every player. */
            game->primary_cursed = game->secondary_cursed = 0u;
            game->reload_frames = game->secondary_reload_frames = 0u;
            if (game->active_player_count > 1u) {
                game->partner.primary_cursed = game->partner.secondary_cursed = 0u;
                game->partner.reload_frames = game->partner.secondary_reload_frames = 0u;
            }
            game->portal_entering = true;
            game->portal_entry_ticks = 31u;
            game->portal_sucking = true;
            step_portal_pool(game);
            return;
        }
    }
    if (distance <= 48.0f) {
        game->portal_sucking = true;
        game->portal_entry_rotation -= 30.0f; /* GML turns Fish while inside half attraction radius. */
    } else {
        game->portal_sucking = false;
        game->portal_entry_rotation = 0.0f;
    }
    if (fabsf(dx) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(dy) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
        step_portal_pool(game);
        return;
    }
    if (distance > 96.0f || distance == 0.0f ||
        enemy_line_blocked(game, player->x, player->y,
            game->portal_x, game->portal_y)) { step_portal_pool(game); return; }
    step = distance > 48.0f ? 2.0f : 5.0f; /* Portal/Create_0.gml:34-35 */
    player->x += dx / distance * step;
    player->y += dy / distance * step;
    if (fabsf(player->x - game->portal_x) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(player->y - game->portal_y) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
    }
    step_portal_pool(game);
}

static void portal_clear_overlapping_walls(NtGame *game)
{
    /* Portal sprite source bbox is 32x32, centered (sprPortalSpawn.yy:5-8,20,27,92).
       Portal/Collision_Wall calls scrWallDestroy on each overlapping Wall. */
    int x0, x1, y0, y1, x, y;
    if (!game || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, game->portal_x, game->portal_y, 28.0f, false);
    }
    /* Portal/Create_0.gml:14 + PortalShock/Collision_prop.gml:4: destroy props in 44px radius (explosives detonate!) */
    game->portal_shock_pending = 1u;
    game->portal_shock_x = game->portal_x;
    game->portal_shock_y = game->portal_y;
    x0 = (int)floorf((game->portal_x - 16.0f) / NT_GAME_TILE_SIZE);
    x1 = (int)floorf((game->portal_x + 15.999f) / NT_GAME_TILE_SIZE);
    y0 = (int)floorf((game->portal_y - 16.0f) / NT_GAME_TILE_SIZE);
    y1 = (int)floorf((game->portal_y + 15.999f) / NT_GAME_TILE_SIZE);
    for (y = y0; y <= y1; ++y) for (x = x0; x <= x1; ++x) {
        size_t tile_index;
        NtGameShell *floor_explosion;
        if (x < 0 || y < 0 || x >= game->map_width || y >= game->map_height) continue;
        tile_index = (size_t)y * game->map_width + (size_t)x;
        if (game->tiles[tile_index] != NT_TILE_WALL) continue;
        game->terrain_storage[tile_index] = NT_TILE_FLOOR;
        ++game->portal_terrain_tiles_destroyed;
        (void)floor_explosion;
    }
}

size_t nt_game_spawn_test_weapons(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t start_x, uint16_t start_y)
{
    static const char *const test_symbols[] = {
        "wep_revolver", "wep_machinegun", "wep_shotgun",
        "wep_crossbow", "wep_grenade_launcher", "wep_plasma_gun", "wep_shovel"
    };
    size_t placed = 0, k, best;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    for (k = 0; k < sizeof(test_symbols) / sizeof(test_symbols[0]); ++k) {
        unsigned best_distance = UINT_MAX;
        size_t selected_cell = count;
        const NtWeaponData *fixture_weapon = NULL;
        size_t wi;
        for (wi = 0; wi < nt_slice_weapon_count; ++wi)
            if (strcmp(nt_slice_weapons[wi].symbol, test_symbols[k]) == 0) {
                fixture_weapon = &nt_slice_weapons[wi]; break;
            }
        if (!fixture_weapon) break;
        for (best = 0; best < count && best < (size_t)game->map_width * game->map_height; ++best) {
            unsigned x, y, d;
            bool occupied = false;
            size_t pickup_index;
            if (!(flags[best] & (NT_CANDIDATE_PROP | NT_CANDIDATE_CHEST))) continue;
            x = (unsigned)(best % game->map_width); y = (unsigned)(best / game->map_width);
            d = (x > start_x ? x - start_x : start_x - x) + (y > start_y ? y - start_y : start_y - y);
            for (pickup_index = 0; pickup_index < NT_GAME_PICKUP_CAPACITY; ++pickup_index) {
                const NtGamePickup *placed_pickup = &game->pickup_storage[pickup_index];
                const float px = (float)x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                const float py = (float)y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                if (game->pickup_used[pickup_index] && placed_pickup->type == NT_PICKUP_WEAPON &&
                    fabsf(placed_pickup->x - px) < 0.01f && fabsf(placed_pickup->y - py) < 0.01f) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied && d < best_distance) {
                best_distance = d;
                selected_cell = best;
            }
        }
        if (selected_cell == count) break;
        if (!nt_game_add_pickup(game, NT_PICKUP_WEAPON,
            (float)(selected_cell % game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            (float)(selected_cell / game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            0.0f, fixture_weapon->id, 0)) break;
        ++placed;
    }
    return placed;
}

static void spawn_pickup_disappear(NtGame *game, const NtGamePickup *pickup)
{
    NtGameShell *effect = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!effect) return;
    memset(effect, 0, sizeof(*effect));
    effect->x = pickup->x; effect->y = pickup->y;
    /* sprSmallChestFade has 5 frames; SmallChestPickup/Create_0.gml uses 0.4. */
    effect->life_frames = 13u;
    effect->bullet_hit = 2u;
}

static void spawn_chest_open(NtGame *game, const NtGamePickup *pickup)
{
    size_t i;
    const char *profile_name = chest_data_profile_name(pickup->type);
    uint16_t open_frames = 1u;
    NtGameShell *fx;
    for (i = 0; i < nt_chest_data_count; ++i)
        if (strcmp(nt_chest_data[i].name, profile_name) == 0) {
            open_frames = nt_chest_data[i].open_frames ? nt_chest_data[i].open_frames : 1u;
            break;
        }
    /* Persistent ChestOpen instance (objects/ChestOpen/Other_7.gml:1-2). */
    if (game->opened_chest_count < NT_GAME_OPENED_CHEST_CAPACITY) {
        NtGameOpenedChest *oc = &game->opened_chests[game->opened_chest_count++];
        oc->x = pickup->x;
        oc->y = pickup->y;
        oc->image_index = 0.0f;
        oc->frame_count = open_frames;
        oc->type = pickup->type;
        oc->active = 1u;
    }
    /* FXChestOpen burst (objects/FXChestOpen/Create_0.gml:1, 8 frames / 0.4 = 20 ticks). */
    fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (fx) {
        memset(fx, 0, sizeof(*fx));
        fx->x = pickup->x;
        fx->y = pickup->y;
        fx->bullet_hit = 6u;
        fx->life_frames = nt_chest_fx_open_ticks;
    }
}

static bool collect_pickup_impl(NtGame *game, size_t nearest);

/* Collision_Player.gml of each pickup/chest; Player/Collision_WepPickup.gml:13-32. */
static bool collect_pickup_for_player_in_turn(NtGame *game, size_t nearest)
{
    uint8_t type;
    uint16_t weapon_id;
    bool big_heal;
    if (!game || nearest >= NT_GAME_PICKUP_CAPACITY || !game->pickup_used[nearest]) return false;
    type = game->pickup_storage[nearest].type;
    weapon_id = game->pickup_storage[nearest].weapon_id;
    big_heal = nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH);
    {
        const NtGamePickup *pk = &game->pickup_storage[nearest];
        const NtWeaponData *cw = current_weapon(game);
        const NtEntity *pl = nt_game_player(game);
        const uint8_t at = pk->ammo_type ? pk->ammo_type : (cw ? cw->ammo_type : 0u);
        const int amount = pk->amount > 0 ? (int)pk->amount : 0;
        const bool was_full_ammo = at >= 1u && at <= 5u && game->ammo[at] >= nt_game_ammo_cap(game, at);
        const bool was_full_hp = pl && pl->hp >= (int16_t)game->player_max_hp;
        const int hp_before = pl ? (int)pl->hp : 0;
        if (!collect_pickup_impl(game, nearest)) return false;
        if (type == NT_PICKUP_AMMO && at >= 1u && at <= 5u) {
            if (was_full_ammo || game->ammo[at] >= nt_game_ammo_cap(game, at))
                nt_game_popup(game, NT_POPUP_AMMO_MAX, at, 0);
            else
                nt_game_popup(game, NT_POPUP_AMMO, at, amount);
        } else if (type == NT_PICKUP_HEALTH || type == NT_PICKUP_HEALTH_CHEST) {
            const NtEntity *after = nt_game_player(game);
            const int gained = after ? (int)after->hp - hp_before : 0;
            if (was_full_hp || (after && after->hp >= (int16_t)game->player_max_hp))
                nt_game_popup(game, NT_POPUP_HP_MAX, 0u, 0);
            else if (gained > 0)
                nt_game_popup(game, NT_POPUP_HP, 0u, gained);
        } else if (type == NT_PICKUP_WEAPON) {
            nt_game_popup(game, NT_POPUP_WEAPON, 0u, (int)weapon_id);
        }
    }
    switch (type) {
    case NT_PICKUP_WEAPON: {
        const NtWeaponData *picked = nt_weapon_by_id(weapon_id);
        const NtWeaponSound *ws = nt_weapon_sound(weapon_id);
        emit_sfx(game, picked && picked->is_golden ? NT_SND_sndGoldPickup : NT_SND_sndWeaponPickup, NT_SFX_PLAY);
        if (ws) emit_sfx(game, ws->swap, NT_SFX_HIT);
        break;
    }
    case NT_PICKUP_AMMO: emit_sfx(game, NT_SND_sndAmmoPickup, NT_SFX_PLAY); break;
    case NT_PICKUP_HEALTH: spawn_heal_fx(game); emit_sfx(game, big_heal ? NT_SND_sndHPPickupBig : NT_SND_sndHPPickup, NT_SFX_PLAY); break;
    case NT_PICKUP_HEALTH_CHEST: spawn_heal_fx(game); emit_sfx(game, big_heal ? NT_SND_sndHealthChestBig : NT_SND_sndHealthChest, NT_SFX_PLAY); break;
    case NT_PICKUP_WEAPON_CHEST:
        emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisChest : NT_SND_sndWeaponChest,
            NT_SFX_PLAY);
        break;
    case NT_PICKUP_CURSED_CHEST: emit_sfx(game, NT_SND_sndCursedChest, NT_SFX_PLAY); break;
    case NT_PICKUP_BIG_WEAPON_CHEST:
    case NT_PICKUP_GIANT_WEAPON_CHEST:
    case NT_PICKUP_GIANT_AMMO_CHEST:
        emit_sfx(game, NT_SND_sndBigWeaponChest, NT_SFX_HIT);
        emit_sfx(game, nt_game_mutant_sound(game->player_race_id, NT_MUTANT_CHST), NT_SFX_PLAY);
        break;
    case NT_PICKUP_CURSED_BIG_CHEST:
        emit_sfx(game, NT_SND_sndBigCursedChest, NT_SFX_HIT);
        emit_sfx(game, nt_game_mutant_sound(game->player_race_id, NT_MUTANT_CHST), NT_SFX_PLAY);
        break;
    case NT_PICKUP_AMMO_CHEST:
    case NT_PICKUP_AMMO_CHEST_MYSTERY: emit_sfx(game, NT_SND_sndAmmoChest, NT_SFX_PLAY); break;
    case NT_PICKUP_GOLD_CHEST: emit_sfx(game, NT_SND_sndGoldChest, NT_SFX_PLAY); break;
    case NT_PICKUP_ROGUE_CHEST:
    case NT_PICKUP_ROGUE_AMMO: emit_sfx(game, NT_SND_sndRogueCanister, NT_SFX_PLAY); break;
    case NT_PICKUP_IDPD_CHEST:
        emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisChest : NT_SND_sndAmmoChest,
            NT_SFX_PLAY);
        break;
    default: break;
    }
    return true;
}

/* The ammo of a fresh weapon goes to `who`; when that is the co-op partner, their slot is swapped in. */
static void take_weapon_ammo_by(NtGame *game, const NtEntity *who, uint8_t ammo_type)
{
    static NtPlayerSlot saved;
    if (game->active_player_count > 1u && !game->partner_in_turn &&
        who == nt_entity_get_const(&game->entities, game->partner.player)) {
        const uint8_t ai_ref = game->ai_ref_valid;
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
        game->ai_ref_valid = 0u;
        take_weapon_ammo(game, ammo_type);
        game->partner_in_turn = 0u;
        nt_player_slot_save(game, &game->partner);
        nt_player_slot_load(game, &saved);
        game->ai_ref_valid = ai_ref;
        return;
    }
    take_weapon_ammo(game, ammo_type);
}

/* Co-op: the pickup goes to the player nearest to it. When that is the partner, the partner is swapped in. */
static bool collect_pickup(NtGame *game, size_t nearest)
{
    static NtPlayerSlot saved;
    bool result;
    if (game && game->active_player_count > 1u && game->ai_ref_valid && !game->partner_in_turn &&
        nt_game_player(game) == nt_entity_get_const(&game->entities, game->partner.player)) {
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
        game->ai_ref_valid = 0u;
        result = collect_pickup_for_player_in_turn(game, nearest);
        game->partner_in_turn = 0u;
        nt_player_slot_save(game, &game->partner);
        nt_player_slot_load(game, &saved);
        game->ai_ref_valid = 1u;
        return result;
    }
    return collect_pickup_for_player_in_turn(game, nearest);
}

static bool collect_pickup_impl(NtGame *game, size_t nearest)
{
    if (!game || nearest >= NT_GAME_PICKUP_CAPACITY || !game->pickup_used[nearest]) return false;
    {
        NtGamePickup *p = &game->pickup_storage[nearest];
        if (is_chest_pickup(p->type)) {
            const float x = p->x, y = p->y;
            const uint8_t chest_type = p->type;
            size_t k;
            if (nt_game_has_crown(game, NT_CROWN_HATRED)) { /* scrChestOpened.gml:12 */
                (void)nt_game_damage_player(game, 1.0f, 0.0f);
                (void)nt_game_spawn_rads_ex(game, x, y, 16u, 0.0f, 0.0f, false, false, 0u);
            }
            if (chest_type == NT_PICKUP_WEAPON_CHEST) {
                /* Steroids Ultra A: Ambidextrous (WeaponChest/Collision_Player.gml:16): drops 2 weapons! */
                const size_t wcnt = nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 2u : 1u;
                const uint16_t cwid = decide_slice_weapon(game, 1); /* scrDecideWep(1 + curse*2): one pick, _count copies */
                for (k = 0; k < wcnt; ++k)
                    (void)spawn_weapon_pickup(game, x + (float)k * 8.0f, y, cwid, true, false, true);
            } else if (chest_type == NT_PICKUP_IDPD_CHEST) {
                /* IDPDChest/Collision_Player.gml:12 (8 ammo) + Destroy_0.gml (6 IDPDSpawn). */
                for (k = 0; k < 8u; ++k) {
                    const uint8_t at = decide_ammo_type(game, false);
                    (void)add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 16.0f, 0u,
                        (int16_t)nt_game_ammo_pickup_amount(game, at), at);
                }
                for (k = 0; k < 6u; ++k)
                    (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, x, y, false);
            } else if (chest_type == NT_PICKUP_CURSED_CHEST) {
                /* WeaponChest/Collision_Player.gml:13-23: scrDecideWep(3, curse=true), Ambidextrous copies it. */
                const uint16_t cwid = nt_game_decide_weapon(game, 3, true);
                const size_t ccnt = nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 2u : 1u;
                for (k = 0; k < ccnt; ++k)
                    (void)spawn_weapon_pickup(game, x + (float)k * 8.0f, y, cwid, true, true, true);
            } else if (chest_type == NT_PICKUP_BIG_WEAPON_CHEST) {
                game->nochest = 0u;
    game->noradch = 0u; /* objects/BigWeaponChest/Destroy_0.gml:1 */
                for (k = 0; k < (nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 4u : 3u); ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 1),
                        true, false, true); /* BigWeaponChest/Collision_Player.gml:19 */
            } else if (chest_type == NT_PICKUP_CURSED_BIG_CHEST) {
                game->nochest = 0u;
    game->noradch = 0u; /* objects/CursedBigChest/Destroy_0.gml:1 */
                for (k = 0; k < (nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 4u : 3u); ++k)
                    (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 3),
                        true, true, true); /* CursedBigChest/Collision_Player.gml:20: scrDecideWep(3, false) */
            } else if (chest_type == NT_PICKUP_GOLD_CHEST) {
                /* Prioridad A Etapa C (GoldChest/Collision_Player.gml:7-8): exact scrDecideWepGold()! */
                const uint16_t gw = nt_game_decide_wep_gold(game, game->want_boss_loops);
                if (gw != 0u) {
                    (void)spawn_weapon_pickup(game, x, y, gw, true, false, true);
                }
            } else if (chest_type == NT_PICKUP_GIANT_WEAPON_CHEST) {
                /* GiantWeaponChest -> VenuzWeaponSpawn: 25 ticks, one scrDecideWep(6) per tick. */
                game->venuz_weapon_ticks = 25u;
                game->venuz_weapon_x = x;
                game->venuz_weapon_y = y;
            } else if (chest_type == NT_PICKUP_GIANT_AMMO_CHEST) {
                /* GiantAmmoChest/Collision_Player.gml -> VenuzAmmoSpawn: 25 AmmoPickups, one per
                   tick (VenuzAmmoSpawn/Step_0.gml), now all 25: the pickup pool holds 40. */
                game->venuz_ammo_ticks = 25u;
                game->venuz_ammo_x = x;
                game->venuz_ammo_y = y;
            } else if (chest_type == NT_PICKUP_ROGUE_CHEST) {
                /* objects/RogueChest/Collision_Player.gml:12: drops RogueAmmo canister! */
                (void)add_pickup_typed(game, NT_PICKUP_ROGUE_AMMO, x, y, 16.0f, 0u, 1, 0u);
            } else if (chest_type == NT_PICKUP_AMMO_CHEST) {
                /* Steroids Ultra B: Get Loaded (AmmoChest/Collision_Player.gml:11): ammo for ALL 5 types! */
                if (nt_game_has_ultra(game, NT_RACE_STEROIDS, 2u)) {
                    uint8_t at;
                    for (at = 1u; at <= 5u; ++at)
                        grant_ammo_popup(game, at, (uint16_t)(2u * nt_game_ammo_pickup_amount(game, at)));
                } else {
                    const uint8_t at = decide_ammo_type(game, true);
                    grant_ammo_popup(game, at, (uint16_t)(2u * nt_game_ammo_pickup_amount(game, at)));
                }
            } else if (chest_type == NT_PICKUP_AMMO_CHEST_MYSTERY) {
                /* AmmoChestMystery/Collision_Player.gml: three times the pickup of one type not held;
                   Get Loaded gets it for every type except the two the weapons would pick. */
                if (nt_game_has_ultra(game, NT_RACE_STEROIDS, 2u)) {
                    const uint8_t first = decide_ammo_type(game, true);
                    const uint8_t second = decide_ammo_type(game, true);
                    uint8_t at;
                    for (at = 1u; at <= 5u; ++at)
                        if (at != first && at != second)
                            grant_ammo_popup(game, at, (uint16_t)(3u * nt_game_ammo_pickup_amount(game, at)));
                } else {
                    const uint8_t at = decide_ammo_type_mystery(game);
                    grant_ammo_popup(game, at, (uint16_t)(3u * nt_game_ammo_pickup_amount(game, at)));
                }
            } else {
                size_t source_index;
                NtEntity *player = nt_entity_get(&game->entities, game->player);
                int16_t heal = 4;
                for (source_index = 0; source_index < nt_chest_data_count; ++source_index)
                    if (strcmp(nt_chest_data[source_index].name, "HealthChest") == 0) {
                        heal = nt_chest_data[source_index].contents_amount;
                        break;
                    }
                /* HealthChest/Collision_Player.gml:10-11: restores 1 lost Chicken max_hp (headloses). */
                if (game->players[0].active && game->players[0].headloses > 0u) {
                    --game->players[0].headloses;
                    ++game->players[0].max_hp;
                    game->player_max_hp += 1.0f;
                }
                if (player && heal > 0) {
                    player->hp = (int16_t)(player->hp + heal);
                    if (player->hp > (int16_t)game->player_max_hp)
                        player->hp = (int16_t)game->player_max_hp;
                }
            }
            spawn_chest_open(game, p);
            {
                NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                (void)nt_pool_release(&game->pickup_pool, collected);
            }
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_WEAPON) {
            int next = weapon_index_by_id(p->weapon_id);
            const NtWeaponData *old = current_weapon(game);
            const uint8_t new_cursed = p->cursed;
            if (next < 0 || !old) return false;
            if (!nt_arsenal_weapons[next].implemented) return false; /* Pending weapons cannot be equipped yet */
            /* Cursed weapon lock (objects/Player/Collision_WepPickup.gml:14-18). */
            if (game->primary_cursed && !new_cursed && game->secondary_weapon_id != 0u)
                return false;
            /* First pickup of a fresh weapon grants 2x ammo pickup amount. */
            if (p->has_ammo) {
                const uint8_t ammo_type = nt_arsenal_weapons[next].ammo_type;
                if (ammo_type >= 1u && ammo_type <= 5u) {
                    take_weapon_ammo(game, ammo_type);
                }
                p->has_ammo = 0u;
            }
            if (game->players[0].active && game->players[0].unarmed) {
                /* Chicken unarmed pickup: equip directly into primary without dropping old weapon! */
                game->weapon_index = (size_t)next;
                game->primary_cursed = new_cursed;
                game->reload_frames = 0u;
                game->players[0].unarmed = 0u;
                {
                    NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                    (void)nt_pool_release(&game->pickup_pool, collected);
                }
                ++game->pickups_collected;
                return true;
            }
            if (game->secondary_weapon_id == 0u) {
                /* Empty secondary slot: move primary to secondary and remove floor pickup. */
                game->secondary_weapon_id = old->id;
                game->secondary_reload_frames = game->reload_frames;
                game->secondary_cursed = game->primary_cursed;
                game->weapon_index = (size_t)next;
                game->reload_frames = 0u;
                game->primary_cursed = new_cursed;
                {
                    NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                    (void)nt_pool_release(&game->pickup_pool, collected);
                }
            } else {
                /* Both slots occupied (Player/Collision_WepPickup.gml:39-48):
                   drop old primary weapon onto the floor with slide + spin (scrWeaponPickupCreate)! */
                const uint8_t old_cursed = game->primary_cursed;
                const float toss_ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                const float toss_spd = rng_range(&game->rng, 2.0f, 4.0f);
                p->weapon_id = old->id;
                p->cursed = old_cursed;
                p->has_ammo = 0u;
                p->visible = 1u;
                p->active = 1u;
                p->image_index = 0.0f;
                p->vx = cosf(toss_ang) * toss_spd;
                p->vy = -sinf(toss_ang) * toss_spd;
                p->rotspeed = (nt_rng_bounded(&game->rng, 2u) == 0u) ? 1.0f : -1.0f;
                game->weapon_index = (size_t)next;
                game->reload_frames = 0u;
                game->primary_cursed = new_cursed;
            }
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_AMMO) {
            const NtWeaponData *w = current_weapon(game);
            const uint8_t type = p->ammo_type ? p->ammo_type : (w ? w->ammo_type : 0u);
            uint16_t capacity;
            if (type >= 6u) return false;
            capacity = nt_ammo_type_capacity[type];
            if (!capacity) return false;
            {
                const unsigned gain = p->amount > 0 ? (unsigned)p->amount +
                        (nt_game_has_crown(game, NT_CROWN_HASTE) ? 1u : 0u) : 0u;
                unsigned amount = (unsigned)game->ammo[type] + gain;
                game->ammo[type] = (uint16_t)(amount > capacity ? capacity : amount);
                /* AmmoPickup/Collision_Player.gml:8: the co-op ultra gives it to every player. */
                if (game->coop_ultra == 1u && game->active_player_count > 1u) {
                    game->share_from = game->partner_in_turn ? 1u : 0u;
                    game->share_ammo[type] = (uint16_t)(game->share_ammo[type] + gain);
                }
            }
        } else if (p->type == NT_PICKUP_HEALTH) {
            NtEntity *mutable_player = nt_entity_get(&game->entities, game->player);
            int16_t gain;
            if (!mutable_player) return false;
            /* Second Stomach (HPPickup/Collision_Player.gml:18): +2 HP extra from medkits! */
            gain = (int16_t)(p->amount + (nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH) ? 2 : 0) +
                (nt_game_has_crown(game, NT_CROWN_HASTE) ? 1 : 0)); /* HPPickup/Create_0.gml */
            mutable_player->hp += gain;
            if (mutable_player->hp > (int16_t)game->player_max_hp)
                mutable_player->hp = (int16_t)game->player_max_hp;
            /* HPPickup/Collision_Player.gml:11: the same co-op ultra heals every player. */
            if (game->coop_ultra == 1u && game->active_player_count > 1u) {
                game->share_from = game->partner_in_turn ? 1u : 0u;
                game->share_hp = (int16_t)(game->share_hp + gain);
            }
        } else if (p->type == NT_PICKUP_ROGUE_AMMO) {
            /* RogueAmmo/Collision_Player.gml:7-15: +1 (+2 with Super Portal Strike!) up to rogue_ammo_max. */
            NtPlayerState *ps = &game->players[0];
            if (ps->active && ps->rogue_ammo < ps->rogue_ammo_max) {
                const uint8_t add = nt_game_has_ultra(game, NT_RACE_ROGUE, 1u) ? 2u : 1u;
                ps->rogue_ammo = (uint8_t)(ps->rogue_ammo + add);
                if (ps->rogue_ammo > ps->rogue_ammo_max) ps->rogue_ammo = ps->rogue_ammo_max;
                if (ps->ability_state == NT_ABILITY_EMPTY) ps->ability_state = NT_ABILITY_READY;
            }
        } else return false;
        ++game->pickups_collected;
        spawn_pickup_disappear(game, p);
        {
            NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
            (void)nt_pool_release(&game->pickup_pool, collected);
        }
        return true;
    }
}

const NtGamePickup *nt_game_nearest_weapon_drop(const NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game) return NULL;
    player = nt_game_player(game);
    if (!player) return NULL;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON || !p->active || !p->visible) continue;
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    if (nearest == NT_GAME_PICKUP_CAPACITY) return NULL;
    return &game->pickup_storage[nearest];
}

const NtWeaponData *nt_game_nearest_weapon_pickup(const NtGame *game)
{
    const NtGamePickup *drop = nt_game_nearest_weapon_drop(game);
    return drop ? nt_weapon_by_id(drop->weapon_id) : NULL;
}

bool nt_game_pickup_nearest(NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game || !NT_DEBUG_PICKUPS_WITH_B) return false;
    player = nt_game_player(game);
    if (!player) return false;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON) continue; /* Drops are automatic in the GML. */
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    return nearest != NT_GAME_PICKUP_CAPACITY && collect_pickup(game, nearest);
}

static void update_drop_pickups(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    size_t i;
    if (!game || !player) return;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        NtGamePickup *p;
        float dx, dy, distance, step_x, step_y;
        if (!game->pickup_used[i]) continue;
        p = &game->pickup_storage[i];
        player = (ai_ref_at(game, p->x, p->y), nt_game_player(game)); /* co-op: the nearest player */
        if (p->type == NT_PICKUP_WEAPON) {
            /* WepPickup/Step_0.gml:4-7: 7-frame glint + sliding motion with friction 0.4. */
            float spd = hypotf(p->vx, p->vy);
            if (p->image_index < 1.0f)
                p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else p->image_index += 0.4f;
            if (p->image_index >= 7.0f) p->image_index = 0.0f;
            /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
            if (p->thrown) {
                const float tspd = hypotf(p->vx, p->vy);
                const NtEntity *thrower = p->thrower && game->active_player_count > 1u ?
                    nt_entity_get_const(&game->entities, game->partner.player) : player;
                if (tspd < 1.0f) {
                    p->thrown = 0u;
                } else {
                    const float nx = p->x + p->vx, ny = p->y + p->vy;
                    bool bounced = false;
                    if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
                    else p->x = nx;
                    if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
                    else p->y = ny;
                    if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
                    p->angle += p->rotspeed * tspd * 2.0f;
                    if (p->thrown == 2u) {
                        const float ns = hypotf(p->vx, p->vy);
                        if (team_ultra(game, NT_RACE_CHICKEN, 2u) && thrower) {
                            /* Chicken Ultra B: Determination (scrPowers.gml:227): thrown weapon returns! */
                            const float rdx = thrower->x - p->x, rdy = thrower->y - p->y;
                            const float rd = hypotf(rdx, rdy);
                            if (rd > 12.0f) {
                                p->vx = (rdx / rd) * 7.0f;
                                p->vy = (rdy / rd) * 7.0f;
                            } else {
                                p->vx = p->vy = 0.0f; p->thrown = 0u;
                            }
                        } else if (ns > 0.5f) {
                            p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                        } else {
                            p->vx = p->vy = 0.0f; p->thrown = 0u;
                        }
                    }
                    if (tspd > 4.0f) {
                        size_t ei;
                        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                            NtGameEnemy *en = &game->enemy_storage[ei];
                            const NtEntity *ee;
                            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                            ee = nt_entity_get_const(&game->entities, en->entity);
                            if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 16.0f) {
                                const float ang = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                                const float dmg = 22.0f + 2.0f * (float)game->level; /* WepPickup/Collision_hitme.gml:4 */
                                (void)nt_game_damage_enemy(game, en->entity, dmg, 6.0f, ang);
                                spawn_weapon_fx(game, 62u, p->x, p->y, 0.0f, 0.0f,
                                    rng_range(&game->rng, 0.0f, 360.0f), 10u); /* WepPickup/Collision_hitme.gml:6 */
                                /* Chicken Throne Butt (WepPickup/Collision_hitme.gml:9): thrown weapon pierces enemies! */
                                if (!nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
                                    p->vx = -p->vx * 0.35f; p->vy = -p->vy * 0.35f;
                                    p->thrown = 2u;
                                }
                                break;
                            }
                        }
                    }
                    continue;
                }
            }
            /* Player/Collision_WepPickup.gml:90-105: walking over a fresh WepPickup grants 2x ammo immediately! */
            if (p->has_ammo && p->visible &&
                player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
                player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
                player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
                player->y - nt_player_mask_extents[2] <= p->y + 13.0f) {
                const NtWeaponData *wd = nt_weapon_by_id(p->weapon_id);
                if (wd && wd->ammo_type >= 1u && wd->ammo_type <= 5u) {
                    take_weapon_ammo_by(game, player, wd->ammo_type);
                }
                p->has_ammo = 0u;
            }
            if (spd > 0.0f) {
                const float nx = p->x + p->vx, ny = p->y + p->vy;
                if (blocked(game, nx, p->y)) p->vx = -p->vx;
                else p->x = nx;
                if (blocked(game, p->x, ny)) p->vy = -p->vy;
                else p->y = ny;
                p->angle += p->rotspeed * spd * 2.0f;
                if (spd <= 0.4f) p->vx = p->vy = 0.0f;
                else {
                    p->vx *= (spd - 0.4f) / spd;
                    p->vy *= (spd - 0.4f) / spd;
                }
            }
            /* Portal/Create_0.gml:47-50 + WepPickup/Collision_Portal.gml:4-6:
               attract WepPickup within 96 px toward Portal and carry absorbed weapons to next level! */
            if (game->portal_active && !game->portal_spawn_ticks) {
                const float pdx = game->portal_x - p->x, pdy = game->portal_y - p->y;
                const float pd = hypotf(pdx, pdy);
                if (pd <= 16.0f) {
                    if (game->persistent_wep_count < NT_GAME_PERSISTENT_WEP_CAPACITY) {
                        NtPersistentWep *pw = &game->persistent_weps[game->persistent_wep_count++];
                        pw->weapon_id = p->weapon_id;
                        pw->has_ammo = p->has_ammo;
                        pw->cursed = p->cursed;
                    }
                    {
                        NtHandle absorbed = { (uint16_t)i, game->pickup_generations[i] };
                        (void)nt_pool_release(&game->pickup_pool, absorbed);
                    }
                    continue;
                }
                if (pd <= 96.0f &&
                    !enemy_line_blocked(game, p->x, p->y, game->portal_x, game->portal_y)) {
                    const float pspd = pd > 48.0f ? 2.0f : 5.0f;
                    const float nx = p->x + (pdx / pd) * pspd;
                    const float ny = p->y + (pdy / pd) * pspd;
                    if (!blocked(game, nx, p->y)) p->x = nx;
                    if (!blocked(game, p->x, ny)) p->y = ny;
                    p->angle -= 15.0f * (p->rotspeed != 0.0f ? p->rotspeed : 1.0f);
                }
            }
            continue;
        }
        if (is_chest_pickup(p->type)) {
            const float cdx = player->x - p->x, cdy = player->y - p->y;
            const float radius = (p->type == NT_PICKUP_BIG_WEAPON_CHEST ||
                p->type == NT_PICKUP_CURSED_BIG_CHEST ||
                p->type == NT_PICKUP_GIANT_WEAPON_CHEST ||
                p->type == NT_PICKUP_GIANT_AMMO_CHEST) ? 24.0f : 16.0f;
            if (p->image_index < 1.0f)
                p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else p->image_index += 0.4f; /* chestprop/Step_0.gml:4-7 */
            if (p->image_index >= 7.0f) p->image_index = 0.0f;
            /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
            if (p->thrown) {
                const float tspd = hypotf(p->vx, p->vy);
                const NtEntity *thrower = p->thrower && game->active_player_count > 1u ?
                    nt_entity_get_const(&game->entities, game->partner.player) : player;
                if (tspd < 1.0f) {
                    p->thrown = 0u;
                } else {
                    const float nx = p->x + p->vx, ny = p->y + p->vy;
                    bool bounced = false;
                    if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
                    else p->x = nx;
                    if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
                    else p->y = ny;
                    if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
                    p->angle += p->rotspeed * tspd * 2.0f;
                    if (p->thrown == 2u) {
                        const float ns = hypotf(p->vx, p->vy);
                        if (team_ultra(game, NT_RACE_CHICKEN, 2u) && thrower) {
                            /* Chicken Ultra B: Determination (scrPowers.gml:227): thrown weapon returns! */
                            const float rdx = thrower->x - p->x, rdy = thrower->y - p->y;
                            const float rd = hypotf(rdx, rdy);
                            if (rd > 12.0f) {
                                p->vx = (rdx / rd) * 7.0f;
                                p->vy = (rdy / rd) * 7.0f;
                            } else {
                                p->vx = p->vy = 0.0f; p->thrown = 0u;
                            }
                        } else if (ns > 0.5f) {
                            p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                        } else {
                            p->vx = p->vy = 0.0f; p->thrown = 0u;
                        }
                    }
                    if (tspd > 4.0f) {
                        size_t ei;
                        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                            NtGameEnemy *en = &game->enemy_storage[ei];
                            const NtEntity *ee;
                            if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                            ee = nt_entity_get_const(&game->entities, en->entity);
                            if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 16.0f) {
                                const float ang = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                                const float dmg = 22.0f + 2.0f * (float)game->level; /* WepPickup/Collision_hitme.gml:4 */
                                (void)nt_game_damage_enemy(game, en->entity, dmg, 6.0f, ang);
                                spawn_weapon_fx(game, 62u, p->x, p->y, 0.0f, 0.0f,
                                    rng_range(&game->rng, 0.0f, 360.0f), 10u); /* WepPickup/Collision_hitme.gml:6 */
                                /* Chicken Throne Butt (WepPickup/Collision_hitme.gml:9): thrown weapon pierces enemies! */
                                if (!nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
                                    p->vx = -p->vx * 0.35f; p->vy = -p->vy * 0.35f;
                                    p->thrown = 2u;
                                }
                                break;
                            }
                        }
                    }
                    continue;
                }
            }
            /* Chest Collision_Player events are automatic; button B is not used. */
            if (cdx * cdx + cdy * cdy <= radius * radius) (void)collect_pickup(game, i);
            continue;
        }
        if (p->lifetime_ticks) {
            --p->lifetime_ticks;
            if (p->lifetime_ticks <= 62u) {
                if (p->blink_ticks) --p->blink_ticks;
                if (!p->blink_ticks) {
                    p->visible = (uint8_t)!p->visible;
                    p->blink_ticks = 2u;
                }
            }
            if (!p->lifetime_ticks) {
                NtHandle expired = {(uint16_t)i, game->pickup_generations[i]};
                if (p->type == NT_PICKUP_AMMO && p->cursed) { /* CursedPickup/Alarm_0.gml */
                    nt_game_spawn_explosion_typed(game, p->x, p->y, NT_EXPLO_SMALL);
                    emit_sfx(game, NT_SND_sndCursedPickupDisappear, NT_SFX_PLAY);
                } else spawn_pickup_disappear(game, p);
                (void)nt_pool_release(&game->pickup_pool, expired);
                continue;
            }
        }
        p->image_index += 0.4f; /* AmmoPickup/HPPickup Step_0.gml:4-9 */
        dx = player->x - p->x; dy = player->y - p->y;
        distance = hypotf(dx, dy);
        /* AmmoPickup/HPPickup Step_0.gml:25-34,41-49 + Plutonium Hunger (+64 px attraction)! */
        if (distance < (32.0f + (nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? 64.0f : 0.0f)) || game->portal_active) {
            if (distance > 0.0f) {
                step_x = dx * 6.0f / distance;
                step_y = dy * 6.0f / distance;
                if (!blocked(game, p->x + step_x, p->y)) p->x += step_x;
                if (!blocked(game, p->x, p->y + step_y)) p->y += step_y;
            }
        }
        dx = player->x - p->x; dy = player->y - p->y;
        /* Pickup sprite-mask extents are not generated yet; use a conservative
           contact threshold while preserving the source's collision-driven pickup. */
        if (dx * dx + dy * dy <= 8.0f * 8.0f) (void)collect_pickup(game, i);
    }
    game->ai_ref_valid = 0u;
}

void nt_game_reset_progression(NtGame *game, uint32_t mutation_seed)
{
    uint8_t pi;
    if (!game) return;
    game->rad = 0u;
    game->level = 1u;
    game->max_rad = 60u; /* GameCont/Create_0.gml:24-25 */
    game->skillpoints = 0u;
    game->ultrapoints = 0u;
    game->rads_spawned_enemy = 0u;
    game->rads_spawned_chest = 0u;
    game->rads_spawned_prop = 0u;
    game->rads_collected_total = 0u;
    game->trajectory_test_active = 0u;
    game->ability_test_active = 0u;
    game->heavyheart_count = 0u;
    game->patience_pending = 0u;
    game->patience_pick = game->patience_skill = 0u;
    game->level_up_fx_ticks = 0u;
    memset(game->mutations, 0, sizeof(game->mutations));
    memset(game->mutation_order, 0, sizeof(game->mutation_order));
    game->mutation_order_count = 0u;
    game->mutation_screen_active = 0u;
    game->ultra_screen_active = 0u;
    game->mutation_offer_count = 0u;
    for (pi = 0u; pi < NT_MAX_PLAYERS; ++pi) {
        game->players[pi].ultra_id_hook = 0u;
        game->players[pi].throne_butt_hook = 0u;
    }
    nt_rng_seed(&game->mutation_rng, mutation_seed ? mutation_seed : 0x51A7BEEFu);
}

bool nt_game_has_mutation(const NtGame *game, uint8_t mut_id)
{
    if (!game || mut_id == 0u || mut_id > NT_MUTATION_COUNT) return false;
    return game->mutations[mut_id] != 0u;
}

uint8_t nt_game_exp_bar_frame(const NtGame *game)
{
    /* scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:190: min(1, rad / max_rad) * 16 */
    float ratio;
    int frame;
    if (!game || game->max_rad == 0u) return 0u;
    ratio = (float)game->rad / (float)game->max_rad;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    frame = (int)floorf(ratio * 16.0f);
    if (frame < 0) frame = 0;
    if (frame > 16) frame = 16;
    return (uint8_t)frame;
}

void nt_game_add_rads(NtGame *game, uint32_t amount)
{
    /* objects/GameCont/Step_0.gml:42-98: max_rad = max(1, level) * 60, PLAYER_LEVEL_MAX = 10.
       Horror Ultra C (Meltdown, Step_0.gml:46): doubles level-10 rad cap (600 -> 1200)! */
    if (!game || amount == 0u) return;
    if (game->level == 0u) game->level = 1u;
    if (game->max_rad == 0u) game->max_rad = (uint32_t)game->level * 60u;
    if (game->level >= 10u && team_ultra(game, NT_RACE_HORROR, 3u) && game->max_rad < 1200u)
        game->max_rad = 1200u;
    game->rads_collected_total += amount;
    game->rad += amount;
    while (game->rad >= game->max_rad) {
        if (game->level < 10u) {
            game->rad -= game->max_rad;
            ++game->level;
            game->max_rad = (uint32_t)game->level * 60u;
            if (game->level < 10u) ++game->skillpoints;
            else {
                ++game->ultrapoints; /* GameCont/Step_0.gml:55-65: Level 10 triggers Ultra! */
                game->events.flags |= NT_EV_ULTRA;
            }
            game->level_up_fx_ticks = NT_LEVEL_UP_TICKS;
        } else {
            game->rad = game->max_rad;
            break;
        }
    }
}
