/* Crowns, loadout, death summary and hard mode.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* =========================================================================
 * Prioridad A Etapas B-D: Crowns, Golden Weapons, Enhanced Death Screen
 * ========================================================================= */
bool nt_game_has_crown(const NtGame *game, uint8_t crown_id)
{
    if (!game || crown_id < (uint8_t)NT_CROWN_DEATH || crown_id >= (uint8_t)NT_CROWN_COUNT) return false;
    return game->players[0].active && game->players[0].crown_id == crown_id;
}

void nt_game_set_crown(NtGame *game, uint8_t player_index, uint8_t crown_id)
{
    NtPlayerState *ps;
    NtEntity *pl;
    uint8_t old_crown;
    if (!game || player_index >= NT_MAX_PLAYERS || crown_id >= (uint8_t)NT_CROWN_COUNT) return;
    ps = &game->players[player_index];
    pl = nt_entity_get(&game->entities, game->player);
    old_crown = ps->crown_id;
    if (old_crown == crown_id) return;
    /* scrCrownApplyEquipEffect (scrCrowns.gml:97-125): unequip old Death -> restore +1 max_hp */
    if (old_crown == NT_CROWN_DEATH) {
        ++ps->max_hp;
        game->player_max_hp += 1.0f;
    }
    ps->crown_id = crown_id;
    if (crown_id) game->crown_is_new = 1u; /* CrownObject.is_new */
    if (crown_id == NT_CROWN_DEATH) {
        if (ps->max_hp > 1u) --ps->max_hp;
        if (game->player_max_hp > 1.0f) game->player_max_hp -= 1.0f;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            if (pl->hp < 1) pl->hp = 1;
            game->player_last_hp = (float)pl->hp;
        }
    } else if (crown_id == NT_CROWN_DESTINY && !ps->destiny_used) {
        ps->destiny_used = 1u;
        ++game->skillpoints;
    }
}

void nt_game_set_loadout(NtGame *game, uint8_t crown_id, uint16_t weapon_id)
{
    const NtWeaponData *weapon;
    size_t index;
    uint32_t ammo;
    if (!game) return;
    if (crown_id >= (uint8_t)NT_CROWN_DEATH) nt_game_set_crown(game, 0u, crown_id);
    if (!weapon_id) return;
    index = find_weapon_index_by_id(weapon_id);
    weapon = &nt_arsenal_weapons[index];
    if (weapon->id != weapon_id || !weapon->is_golden) return;
    game->weapon_index = index;
    ammo = (uint32_t)nt_game_ammo_pickup_amount(game, weapon->ammo_type) *
        nt_base_character.start_ammo_multiplier;
    if (ammo) game->ammo[weapon->ammo_type] = (uint16_t)ammo;
}

/* scrMenuPrepareWeeklyLoadout: the weekly run starts with the weapon the server assigned (any ordinary one). */
void nt_game_set_start_weapon(NtGame *game, uint16_t weapon_id)
{
    const NtWeaponData *weapon;
    size_t index;
    uint32_t ammo;
    if (!game || !weapon_id) return;
    index = find_weapon_index_by_id(weapon_id);
    weapon = &nt_arsenal_weapons[index];
    if (weapon->id != weapon_id || !weapon->implemented) return;
    game->weapon_index = index;
    ammo = (uint32_t)nt_game_ammo_pickup_amount(game, weapon->ammo_type) *
        nt_base_character.start_ammo_multiplier;
    if (ammo) game->ammo[weapon->ammo_type] = (uint16_t)ammo;
}

bool nt_game_begin_crown_screen(NtGame *game, uint32_t loops)
{
    uint8_t id, cnt = 0u;
    if (!game) return false;
    /* objects/LevCont/Create_0.gml:37-52: "no crown" plus six, a different set once looping. */
    {
        static const uint8_t first[7] = { NT_CROWN_NONE, NT_CROWN_LIFE, NT_CROWN_GUNS,
            NT_CROWN_HASTE, NT_CROWN_DESTINY, NT_CROWN_CURSES, NT_CROWN_RISK };
        static const uint8_t looped[7] = { NT_CROWN_NONE, NT_CROWN_DEATH, NT_CROWN_HATRED,
            NT_CROWN_BLOOD, NT_CROWN_LOVE, NT_CROWN_LUCK, NT_CROWN_PROTECTION };
        for (id = 0u; id < 7u; ++id) game->crown_offers[cnt++] = loops ? looped[id] : first[id];
    }
    game->crown_offer_count = cnt;
    game->crown_screen_active = cnt > 0u ? 1u : 0u;
    return game->crown_screen_active != 0u;
}

bool nt_game_select_crown_offer(NtGame *game, uint8_t offer_index)
{
    if (!game || !game->crown_screen_active || offer_index >= game->crown_offer_count) return false;
    nt_game_set_crown(game, 0u, game->crown_offers[offer_index]);
    if (game->active_player_count > 1u) /* CrownPickup: every player is uncursed */
        game->partner.primary_cursed = game->partner.secondary_cursed = 0u;
    if (game->primary_cursed || game->secondary_cursed) { /* CrownPickup: scrPlayerUncurse */
        const NtEntity *pl = nt_game_player(game);
        unsigned n;
        game->primary_cursed = game->secondary_cursed = 0u;
        if (pl) for (n = 0u; n < 10u; ++n)
            spawn_curse(game, pl->x + rng_range(&game->rng, -8.0f, 8.0f),
                pl->y + rng_range(&game->rng, -8.0f, 8.0f));
    }
    if (game->crown_points > 0u) --game->crown_points;
    game->crown_screen_active = 0u;
    game->crown_offer_count = 0u;
    return true;
}

bool nt_weapon_is_gold(uint16_t weapon_id)
{
    const NtWeaponData *w = nt_weapon_by_id(weapon_id);
    return w != NULL && w->is_golden != 0u;
}

uint16_t nt_game_decide_wep_gold(NtGame *game, uint32_t loops)
{
    /* 1:1 scripts/scrDecideWepGold/scrDecideWepGold.gml:1-25 */
    static const uint16_t l0_pool[6] = { 40u, 41u, 42u, 43u, 44u, 45u };
    static const uint16_t l1_pool[6] = { 98u, 99u, 100u, 101u, 102u, 103u };
    const uint16_t *pool = loops > 0u ? l1_pool : l0_pool;
    const uint32_t pool_n = 6u;
    const NtWeaponData *cur;
    unsigned tries;
    if (!game) return l0_pool[0];
    cur = current_weapon(game);
    for (tries = 0u; tries < 24u; ++tries) {
        const uint16_t cand = pool[nt_rng_bounded(&game->rng, pool_n)];
        if (game->player_race_id == NT_RACE_STEROIDS) return cand;
        if ((!cur || cur->id != cand) && game->secondary_weapon_id != cand) return cand;
    }
    return pool[0];
}

void nt_game_set_death_cause(NtGame *game, const char *cause)
{
    if (!game || !cause || !cause[0]) return;
    snprintf(game->death_cause, sizeof(game->death_cause), "%.31s", cause);
}

void nt_game_record_waypoint(NtGame *game, int16_t area_id, uint8_t subarea, uint8_t loops)
{
    if (!game || game->waypoint_count >= 64u) return;
    game->waypoint_area[game->waypoint_count] = area_id;
    game->waypoint_subarea[game->waypoint_count] = subarea;
    game->waypoint_loops[game->waypoint_count] = loops;
    ++game->waypoint_count;
}

size_t nt_game_format_death_summary(const NtGame *game, bool english, char *out, size_t out_size)
{
    const char *cause;
    const NtCrownData *cr;
    const char *crown;
    int w;
    if (!game || !out || !out_size) return 0u;
    cause = game->death_cause[0] ? game->death_cause : (english ? "UNKNOWN" : "DESCONOCIDO");
    cr = nt_crown_by_id(game->players[0].crown_id);
    crown = "";
    if (cr && cr->id >= NT_CROWN_DEATH) {
        /* "CROWN OF LUCK" / "CORONA DE SUERTE" -> "LUCK" / "SUERTE" so the line fits 320 px. */
        const char *last = strrchr(english ? cr->name_en : cr->name_es, ' ');
        crown = last ? last + 1 : (english ? cr->name_en : cr->name_es);
    }
    w = snprintf(out, out_size, "%s %.14s K:%lu LV:%u %.8s",
        english ? "BY:" : "POR:",
        cause,
        (unsigned long)game->enemies_killed,
        (unsigned)game->level,
        crown);
    if (w <= 0) return 0u;
    if ((size_t)w >= out_size) w = (int)(out_size - 1u);
    if (w > 40) { out[40] = '\0'; w = 40; } /* 40 glyphs of 8 px */
    return (size_t)w;
}

void nt_game_set_hardmode(NtGame *game, bool enabled)
{
    if (!game) return;
    game->hardmode = enabled ? 1u : 0u;
    if (enabled && game->want_boss_loops == 0u) {
        game->want_boss_loops = 1u; /* GameCont/Create_0.gml:84-86: Hardmode starts at Loop 1! */
    }
}

bool nt_game_is_hardmode(const NtGame *game)
{
    return game != NULL && game->hardmode != 0u;
}

static void spawn_portal_spark(NtGame *game, float x, float y, float speed)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        const float angle = shake_random(game, 3.14159265f);
        int variant;
        if (s->active) continue;
        variant = (int)((shake_random(game, 1.0f) + 1.0f) * 2.5f);
        s->x = x;
        s->y = y;
        s->vx = cosf(angle) * speed;
        s->vy = sinf(angle) * speed;
        s->frame = 0.0f;
        s->frame_speed = 0.35f + shake_random(game, 0.05f); /* PortalL/Create_0.gml */
        s->variant = (uint8_t)(variant < 0 ? 0 : (variant > 4 ? 4 : variant));
        s->active = 1u;
        return;
    }
}

/* Portal/Create_0.gml (4 sparks, speed 3) and Step_0.gml (1 in 20 per tick, speed 2). */
static void update_portal_sparks(NtGame *game, bool opened)
{
    const NtGamePortal *exit_portal = nt_game_portal_first_exit(game);
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        if (!s->active) continue;
        s->x += s->vx;
        s->y += s->vy;
        if (s->variant >= NT_PORTAL_SPARK_CHARGE) { /* IDPDPortalCharge/Alarm_0: frame = life */
            s->frame -= 1.0f;
            if (s->frame <= 0.0f) s->active = 0u;
            continue;
        }
        s->frame += s->frame_speed;
        if (s->frame >= (float)NT_PORTAL_SPARK_FRAMES) s->active = 0u;
    }
    if (!exit_portal || exit_portal->kind == NT_PORTAL_BIG) {
        if (exit_portal && opened) /* BigPortal inherits Portal/Create, not its Step */
            for (i = 0u; i < 4u; ++i) spawn_portal_spark(game, exit_portal->x, exit_portal->y, 3.0f);
        return;
    }
    if (opened)
        for (i = 0u; i < 4u; ++i) spawn_portal_spark(game, exit_portal->x, exit_portal->y, 3.0f);
    else if (shake_random(game, 1.0f) < -0.9f)
        spawn_portal_spark(game, exit_portal->x, exit_portal->y, 2.0f);
}

/* Sounds that depend on a state change during the tick. */
/* Intro, half/low HP and taunt lines of the bosses (their Alarm/Other_10 events). */
static void update_boss_voices(NtGame *game)
{
    static const struct { uint8_t boss; uint16_t intro, half, low, taunt; } voices[] = {
        {NT_BOSS_BANDIT, NT_SND_sndBigBanditIntro, NT_SND_sndBigBanditHalfHP, NT_SND_NONE,
            NT_SND_sndBigBanditTaunt},
        {NT_BOSS_SCRAP, NT_SND_NONE, NT_SND_sndBigDogHalfHP, NT_SND_NONE, NT_SND_sndBigDogTaunt},
        {NT_BOSS_LIL_HUNTER, NT_SND_sndLilHunterAppear, NT_SND_sndLilHunterHalfHP, NT_SND_NONE,
            NT_SND_sndLilHunterTaunt},
        {NT_BOSS_FROG_QUEEN, NT_SND_NONE, NT_SND_sndBallMamaHalfHP, NT_SND_NONE,
            NT_SND_sndBallMamaTaunt},
        {NT_BOSS_HYPER_CRYSTAL, NT_SND_sndHyperCrystalAppear, NT_SND_sndHyperCrystalHalfHP,
            NT_SND_sndHyperCrystalLowHP, NT_SND_sndHyperCrystalTaunt},
        {NT_BOSS_TECHNOMANCER, NT_SND_NONE, NT_SND_NONE, NT_SND_NONE, NT_SND_NONE},
        {NT_BOSS_NOTHING, NT_SND_sndNothingStart, NT_SND_sndNothingMidHP, NT_SND_sndNothingLowHP,
            NT_SND_sndNothingTaunt},
        {NT_BOSS_NOTHING2, NT_SND_sndNothing2Appear, NT_SND_sndNothing2HalfHP, NT_SND_NONE,
            NT_SND_sndNothing2Taunt},
        {NT_BOSS_LAST, NT_SND_sndLastIntro, NT_SND_sndLastHalfHP, NT_SND_NONE,
            NT_SND_sndLastTaunt}};
    const NtEntity *player = nt_entity_get(&game->entities, game->player);
    const bool player_down = !player || player->hp <= 0;
    size_t i, v;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        if (b->boss_id == NT_BOSS_SCRAP && b->sleeping) continue;
        if (b->boss_id == NT_BOSS_BANDIT && (!b->intro_done || b->loops)) continue;
        if (b->boss_id == NT_BOSS_LAST && (!b->intro_done || (b->phase == 1u && b->charge >= 0))) continue;
        if ((b->boss_id == NT_BOSS_LIL_HUNTER || b->boss_id == NT_BOSS_HYPER_CRYSTAL) && !b->intro_done) continue;
        for (v = 0u; v < sizeof(voices) / sizeof(voices[0]); ++v)
            if (voices[v].boss == b->boss_id) break;
        if (v == sizeof(voices) / sizeof(voices[0])) continue;
        if (!(b->voice_flags & 1u)) {
            b->voice_flags |= 1u;
            emit_sfx(game, voices[v].intro, NT_SFX_PLAY);
        }
        /* The Nothing speaks at 70% and 40%, the others at 50% and 25%. */
        if (!(b->voice_flags & 2u) &&
            b->hp * 10 < b->max_hp * (b->boss_id == NT_BOSS_NOTHING ? 7 : 5)) {
            b->voice_flags |= 2u;
            emit_sfx(game, voices[v].half, NT_SFX_PLAY);
        }
        if (!(b->voice_flags & 4u) &&
            b->hp * 100 < b->max_hp * (b->boss_id == NT_BOSS_NOTHING ? 40 : 25)) {
            b->voice_flags |= 4u;
            emit_sfx(game, voices[v].low, NT_SFX_PLAY);
        }
        if (player_down && !(b->voice_flags & 8u) &&
            ++b->taunt_ticks > (b->boss_id == NT_BOSS_NOTHING ? 150u : 50u)) {
            b->voice_flags |= 8u;
            emit_sfx(game, voices[v].taunt, NT_SFX_PLAY);
        }
    }
}
