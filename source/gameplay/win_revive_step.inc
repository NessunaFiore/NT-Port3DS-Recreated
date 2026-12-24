/* Victory sequence, co-op revive and the frame step.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

/* CrownPickup/Collision_Player.gml: walking over the crown takes it, no button. */
static void touch_vault_crown(NtGame *game)
{
    const NtEntity *pl = nt_game_player(game);
    float vx, vy;
    if (!game->vault_pickup_active || !pl || pl->hp <= 0) return;
    vx = game->vault_pickup_x; vy = game->vault_pickup_y;
    if (hypotf(pl->x - vx, pl->y - vy) > 16.0f) return;
    game->vault_pickup_active = 0u;
    ++game->crown_points;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    /* With statues, taking the crown wakes them and the exit waits for their guardians. */
    if (!game->vault_statues) {
        (void)nt_game_portal_spawn(game, NT_PORTAL_EXIT_PROTO, vx, vy, false);
        game->portal_active = true;
        game->portal_x = vx;
        game->portal_y = vy;
    }
}

/* ---- victory: LastDie, LastExecute, LastChair, SitDown, Credits, Cinematic ---- */
static void win_begin(NtGame *game, uint8_t kind, uint8_t state, float x, float y, uint16_t ticks)
{
    if (game->win_state != NT_WIN_NONE) return;
    game->win_kind = kind;
    game->win_state = state;
    game->win_x = x; game->win_y = y;
    game->win_ticks = ticks;
}

static void win_next_page(NtGame *game)
{
    unsigned px;
    if ((unsigned)game->win_page + 2u >= NT_CREDITS_PAGES) {
        game->win_state = NT_WIN_LOGO;
        return;
    }
    ++game->win_page; /* page 0 is never shown: show++ comes first */
    game->win_ticks = 180u;
    px = (unsigned)nt_credits_lines[game->win_page] * 10u;
    game->win_scroll = (uint16_t)(px > 440u ? px + 480u : 0u);
}

void nt_game_win_advance(NtGame *game)
{
    if (!game) return;
    if (game->win_state == NT_WIN_CREDITS && game->win_ticks > 0u) win_next_page(game);
    else if (game->win_state == NT_WIN_LOGO)
        game->win_state = game->win_kind == NT_WIN_THRONE ? NT_WIN_EPILOGUE_LOAD : NT_WIN_DONE;
}

void nt_game_start_epilogue(NtGame *game, float desk_x, float desk_y)
{
    size_t i;
    if (!game) return;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i)
        if (game->enemy_used[i] && game->enemy_storage[i].active) {
            game->enemy_storage[i].active = 0u;
            (void)nt_entity_destroy(&game->entities, game->enemy_storage[i].entity, game);
        }
    game->desk_pending = 0u;
    game->win_state = NT_WIN_EPILOGUE;
    game->win_kind = NT_WIN_THRONE;
    game->win_ticks = 0u;
    game->win_x = desk_x; game->win_y = desk_y;
    game->win_messenger_y = desk_y + 32.0f;
}

static void win_player_voice(NtGame *game)
{
    /* SitDown/Other_7: snd_thrn on the Throne, snd_cptn in the HQ. */
    static const uint16_t thrn[15] = {
#define V(n) NT_SND_sndMutant##n##Thrn
        V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9), V(10), V(11), V(12), NT_SND_NONE, V(14), V(15)};
#undef V
    static const uint16_t cptn[15] = {
#define V(n) NT_SND_sndMutant##n##Cptn
        V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9), V(10), V(11), V(12), NT_SND_NONE, V(14), V(15)};
#undef V
    const unsigned r = game->player_race_id;
    if (r >= 1u && r <= 15u)
        emit_sfx(game, game->win_kind == NT_WIN_CAPTAIN ? cptn[r - 1u] : thrn[r - 1u], NT_SFX_PLAY);
}

static void win_player_speech(NtGame *game)
{
    static const uint16_t spch[15] = {
#define V(n) NT_SND_sndMutant##n##Spch
        V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9), V(10), V(11), V(12), NT_SND_NONE, V(14), V(15)};
#undef V
    const unsigned r = game->player_race_id;
    if (r >= 1u && r <= 15u) emit_sfx(game, spch[r - 1u], NT_SFX_PLAY);
}

static void step_win(NtGame *game)
{
    NtEntity *pl = nt_entity_get(&game->entities, game->player);
    unsigned i;
    if (game->win_state == NT_WIN_NONE) return;
    game->portal_candidate_valid = false;
    switch (game->win_state) {
    case NT_WIN_LASTDIE: /* LastDie/Alarm_0 (17.5) */
        if (game->win_ticks && --game->win_ticks) break;
        nt_game_spawn_explosion_typed(game, game->win_x, game->win_y, NT_EXPLO_POPO);
        for (i = 0u; i < 4u; ++i)
            (void)queue_hostile_projectile(game, game->win_x + rng_range(&game->rng, -24.0f, 24.0f),
                game->win_y + rng_range(&game->rng, -24.0f, 24.0f), 0.0f, 0.0f, 2.0f, 27u);
        game->win_state = NT_WIN_EXECUTE;
        game->win_ticks = 400u;
        break;
    case NT_WIN_EXECUTE: { /* LastExecute: one hit, or 400 ticks */
        bool hit = game->win_ticks <= 1u;
        for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY && !hit; ++i) {
            const NtGameProjectile *p = &game->projectile_storage[i];
            if (game->projectile_used[i] && !p->hostile &&
                hypotf(p->x - game->win_x, p->y - game->win_y) < 18.0f) hit = true;
        }
        if (game->win_ticks) --game->win_ticks;
        if (hit) {
            emit_sfx(game, NT_SND_sndLastDeath, NT_SFX_PLAY);
            game->win_state = NT_WIN_CHAIR;
            game->win_ticks = 120u;
        }
        break;
    }
    case NT_WIN_CHAIR: /* LastChair/Alarm_0 */
        if (game->win_ticks && --game->win_ticks) break;
        if (game->desk_y > 0.0f) { /* the chair stands at desk.y - 32 */
            game->win_x = game->desk_x; game->win_y = game->desk_y - 32.0f;
        }
        game->win_state = NT_WIN_SEAT;
        game->win_ticks = 300u;
        break;
    case NT_WIN_SEAT: /* SitDown: walk onto it; after 300/900 ticks it pulls you in */
        if (!pl) break;
        if (game->win_ticks) --game->win_ticks;
        else {
            const float d = hypotf(game->win_x - pl->x, game->win_y - pl->y);
            if (d > 0.0f) {
                const float s = d < 4.0f ? d : 4.0f;
                pl->x += (game->win_x - pl->x) / d * s;
                pl->y += (game->win_y - pl->y) / d * s;
            }
        }
        if (hypotf(game->win_x - pl->x, game->win_y - pl->y) < 20.0f) {
            game->win_state = NT_WIN_GOSIT;
            game->win_ticks = 10u; /* Alarm_2 */
        }
        break;
    case NT_WIN_GOSIT:
        if (game->win_ticks && --game->win_ticks) break;
        win_player_voice(game);
        game->win_state = NT_WIN_SIT;
        game->win_ticks = 430u;
        break;
    case NT_WIN_SIT:
        /* SitDown/Alarm_1: snd_spch 120 ticks after sitting (15 after GoSit), not in the HQ. */
        if (game->win_kind == NT_WIN_THRONE && game->win_ticks == 415u) win_player_speech(game);
        if (game->win_ticks && --game->win_ticks) break;
        game->win_state = NT_WIN_CREDITS; /* Credits/Create_0 */
        game->win_page = 0u;
        game->win_ticks = 60u;
        game->win_scroll = 0u;
        emit_sfx(game, NT_SND_sndRestart, NT_SFX_PLAY);
        break;
    case NT_WIN_CREDITS:
        if (game->win_scroll > 0u) {
            --game->win_scroll;
            if (game->win_ticks > 5u) game->win_ticks = 5u;
        } else if (game->win_ticks == 0u || --game->win_ticks == 0u) {
            win_next_page(game);
        }
        break;
    case NT_WIN_EPILOGUE: {
        const uint16_t t = ++game->win_ticks;
        if (t == NT_EPI_DESK_TURN + 8u) emit_sfx(game, NT_SND_sndPutDownPad, NT_SFX_PLAY);
        if (t == NT_EPI_DESK_TURN + 12u) emit_sfx(game, NT_SND_sndTurnChair, NT_SFX_PLAY);
        if (t == NT_EPI_TV_ON) emit_sfx(game, NT_SND_sndTVOn, NT_SFX_PLAY);
        if (t == NT_EPI_SIGH + 10u) emit_sfx(game, NT_SND_sndLastGrowl, NT_SFX_PLAY);
        /* Messenger/Step_1: walks 4 px a tick, stops to sigh. */
        if (t >= NT_EPI_WALK && (t < NT_EPI_SIGH || t >= NT_EPI_SIGH + 20u))
            game->win_messenger_y += 4.0f;
        if (game->win_messenger_y >= game->win_y + 280.0f + 30.0f * 4.0f)
            game->win_state = NT_WIN_DONE;
        break;
    }
    default:
        break;
    }
    if (pl && (game->win_state == NT_WIN_GOSIT || game->win_state == NT_WIN_SIT)) {
        pl->x = game->win_x; pl->y = game->win_y;
        pl->vx = pl->vy = 0.0f;
    }
    if (game->win_state >= NT_WIN_SEAT) game->player_invulnerability_ticks = 30u;
}

bool nt_game_player_is_ghost(const NtGame *game, unsigned index)
{
    return game && index < 2u && game->active_player_count > 1u && game->ghost[index].active != 0u;
}

static void ghost_hurt_cb(NtGame *game, void *arg)
{
    (void)arg;
    (void)damage_player_impl(game, 1.0f, 0.0f); /* Revive/Alarm_5.gml: everyone takes 1 a second */
}

/* Revive (Player/Step_0.gml: player_count > 1, objects/Revive). A fallen player is a ghost while the other lives:
   spr_hurt at 0.4 speed, half alpha. Touching it with a living player revives it (Collision_Player). 300 ticks
   without a revive and every player takes 1 damage each 30 ticks (Alarm_4 -> Alarm_5). */
static void update_coop_revive(NtGame *game)
{
    NtEntity *e[2];
    float *image_index[2];
    float max_hp[2];
    uint16_t *invulnerable[2];
    uint16_t *reload[2];
    unsigned p;
    if (game->active_player_count < 2u) return;
    e[0] = nt_entity_get(&game->entities, game->player);
    e[1] = nt_entity_get(&game->entities, game->partner.player);
    if (!e[0] || !e[1]) return;
    image_index[0] = &game->player_image_index; image_index[1] = &game->partner.player_image_index;
    max_hp[0] = game->player_max_hp; max_hp[1] = game->partner.player_max_hp;
    invulnerable[0] = &game->player_invulnerability_ticks; invulnerable[1] = &game->partner.player_invulnerability_ticks;
    reload[0] = &game->reload_frames; reload[1] = &game->partner.reload_frames;
    for (p = 0u; p < 2u; ++p) {
        NtEntity *me = e[p], *ally = e[1u - p];
        if (me->hp > 0 || ally->hp <= 0) { game->ghost[p].active = 0u; continue; } /* nobody to revive it: that is game over */
        if (!game->ghost[p].active) { /* just fell */
            game->ghost[p].active = 1u;
            game->ghost[p].timer = 300u;
            game->ghost[p].dmg = 0u;
            game->ghost[p].start = game->run_ticks + 10u; /* Revive/Create_0.gml: starttimer = tottimer + 10 */
            me->vx = me->vy = 0.0f;
            *image_index[p] = 0.0f;
            /* Player/Step_0.gml:306: falling lifts the curse and ends the reload. */
            if (p) {
                game->partner.primary_cursed = game->partner.secondary_cursed = 0u;
                game->partner.reload_frames = game->partner.secondary_reload_frames = 0u;
            } else {
                game->primary_cursed = game->secondary_cursed = 0u;
                game->reload_frames = game->secondary_reload_frames = 0u;
            }
        }
        *image_index[p] += 0.4f; /* image_speed = 0.4 */
        me->vx = me->vy = 0.0f;
        if (game->portal_entering || game->mutation_screen_active || game->crown_screen_active)
            game->ghost[p].timer = 300u; /* Revive/Step_0.gml: GenCont or LevCont holds the clock */
        else if (game->ghost[p].timer > 0u) --game->ghost[p].timer;
        else if (game->ghost[p].dmg > 0u) --game->ghost[p].dmg;
        else { game->ghost[p].dmg = 29u; for_each_player(game, ghost_hurt_cb, NULL); }
        /* Revive/Collision_Player.gml: needs 30 ticks since the fall, and the ally must be touching */
        if (game->run_ticks >= game->ghost[p].start + 30u && ally->hp > 0 &&
            fabsf(ally->x - me->x) <= 12.0f && fabsf(ally->y - me->y) <= 12.0f) {
            const int hp_before = ally->hp;
            const float mhp = max_hp[p] > 1.0f ? max_hp[p] : 1.0f;
            int give = (hp_before + 1) / 2; /* ceil(other.hp / 2) */
            int cost = hp_before / 2;       /* scr_hit_self(max(1, floor(hp * 0.5))) */
            int left;
            if (give < 1) give = 1;
            if ((float)give > mhp) give = (int)mhp;
            if (cost < 1) cost = 1;
            left = hp_before - cost;
            left = (int)((float)left * 0.5f + 0.5f); /* hp = round(hp / 2) */
            if (left < 1) left = 1;
            me->hp = (int16_t)give;
            ally->hp = (int16_t)left;
            {
                const float dx = ally->x - me->x, dy = ally->y - me->y;
                const float len = sqrtf(dx * dx + dy * dy);
                if (len > 0.001f) { ally->vx = dx / len * 4.0f; ally->vy = dy / len * 4.0f; }
            }
            *invulnerable[p] = 30u; /* nexthurt = current_frame + 30 */
            *invulnerable[1u - p] = 6u; /* scr_hit: nexthurt = current_frame + 6 */
            *reload[p] = 1u;
            *image_index[p] = 0.0f;
            game->ghost[p].active = 0u;
        }
    }
}

/* Co-op ultra: what one player took this tick goes to the other one too (both players are in their own slots here). */
static void apply_coop_shared_pickups(NtGame *game)
{
    uint16_t *ammo = game->share_from ? game->ammo : game->partner.ammo;
    NtEntity *other = nt_entity_get(&game->entities, game->share_from ? game->player : game->partner.player);
    const float max_hp = game->share_from ? game->player_max_hp : game->partner.player_max_hp;
    unsigned type;
    for (type = 1u; type < 6u; ++type) {
        unsigned total;
        if (!game->share_ammo[type]) continue;
        total = (unsigned)ammo[type] + game->share_ammo[type];
        ammo[type] = (uint16_t)(total > nt_ammo_type_capacity[type] ? nt_ammo_type_capacity[type] : total);
        game->share_ammo[type] = 0u;
    }
    if (game->share_hp > 0 && other && other->hp > 0) {
        other->hp = (int16_t)(other->hp + game->share_hp);
        if (other->hp > (int16_t)max_hp) other->hp = (int16_t)max_hp;
    }
    game->share_hp = 0;
}

static void game_step_impl(NtGame *game, NtGameInput input, const NtGameInput *partner_input)
{
    const NtEntity *player;
    size_t weapon_before;
    uint32_t rads_before;
    uint8_t level_before;
    bool alive_before, entering_before;
    uint32_t uses_before;
    if (!game) return;
    if (game->win_state >= NT_WIN_CREDITS) { step_win(game); return; }
    if (game->win_state >= NT_WIN_GOSIT) memset(&input, 0, sizeof(input));
    for (; game->pending_kill_rewards; --game->pending_kill_rewards) for_each_player(game, kill_rewards, NULL);
    uses_before = game->players[0].ability_uses;
    player = nt_entity_get(&game->entities, game->player);
    alive_before = player && player->hp > 0;
    entering_before = game->portal_entering;
    weapon_before = game->weapon_index;
    rads_before = game->rads_collected_total;
    level_before = game->level;
    if (partner_input && input.pickup_pressed) (void)nt_game_pickup_nearest(game); /* co-op: the button travels with the input */
    step_core(game, input);
    if (partner_input) step_partner_turn(game, *partner_input);
    if (game->share_hp || game->share_ammo[1] || game->share_ammo[2] || game->share_ammo[3] ||
        game->share_ammo[4] || game->share_ammo[5]) apply_coop_shared_pickups(game);
    update_coop_revive(game);
    update_screenshake(game);
    emit_ability_sfx(game, input, uses_before);
    update_boss_voices(game);
    player = nt_entity_get(&game->entities, game->player);
    if (alive_before && player && player->hp <= 0 && !game->players[0].headless)
        emit_sfx(game, race_sfx(game->player_race_id, true), NT_SFX_PLAY); /* Player/Destroy_0.gml:20 */
    if (input.change_weapon && game->weapon_index != weapon_before) {
        const NtWeaponData *held = current_weapon(game);
        const NtWeaponSound *ws = held ? nt_weapon_sound(held->id) : NULL;
        if (ws) emit_sfx(game, ws->swap, NT_SFX_PLAY); /* Player/Step_0.gml:34 */
    }
    if (game->rads_collected_total > rads_before)
        emit_sfx(game, NT_SND_sndRadPickup, NT_SFX_PLAY); /* Rad/Step_0.gml:33 */
    if (game->level > level_before)
        nt_game_popup(game, NT_POPUP_LEVEL, 0u, (int)game->level); /* GameCont/Step_0.gml:49-58 */
    if (game->level > level_before) /* GameCont/Step_0.gml:73,94 */
        emit_sfx(game, game->level >= 10u ? NT_SND_sndLevelUltra : NT_SND_sndLevelUp, NT_SFX_PLAY);
    update_portal_sparks(game, game->portal_active && !game->sfx_portal_on);
    if (game->portal_active && !game->sfx_portal_on) {
        emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisPortal : NT_SND_sndPortalOpen, NT_SFX_PLAY);
        emit_sfx(game, NT_SND_sndPortalLoop, NT_SFX_LOOP); /* Portal/Other_7.gml:4 */
    }
    game->sfx_portal_on = game->portal_active ? 1u : 0u;
    if (game->portal_entering && !entering_before) {
        emit_sfx(game, NT_SND_sndPortalClose, NT_SFX_PLAY); /* Portal/Collision_Player.gml:32 */
        emit_sfx(game, NT_SND_sndPortalLoop, NT_SFX_STOP);
    }
    step_win(game);
}

void nt_game_step(NtGame *game, NtGameInput input)
{
    game_step_impl(game, input, NULL);
}

void nt_game_step2(NtGame *game, NtGameInput player0, NtGameInput player1)
{
    game_step_impl(game, player0, game && game->active_player_count > 1u ? &player1 : NULL);
}
