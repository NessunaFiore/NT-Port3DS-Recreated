/* Characterization of the big per-type routines (enemy update, player abilities, projectiles): every enemy and
   every mutant is simulated and the whole simulation state is hashed. The goldens were taken before those
   routines were split into per-type classes; a different hash means the behaviour changed. */
#include "nt_gameplay.h"
#include "nt_fingerprint.h"
#include "nt_replay_selftest.h"
#include "nt_weapon_data.h"
#include "nt_boss_data.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static NtGame g_game;
static uint32_t g_hash;

static void mix(const void *data, size_t n)
{
    const uint8_t *b = (const uint8_t *)data;
    size_t i;
    for (i = 0u; i < n; ++i) g_hash = (g_hash ^ b[i]) * 16777619u;
}
#define MIX(v) mix(&(v), sizeof(v))

static void mix_state(void)
{
    size_t i;
    uint32_t fp = nt_game_fingerprint(&g_game);
    MIX(fp);
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &g_game.enemy_storage[i];
        const NtEntity *n;
        if (!g_game.enemy_used[i]) continue;
        MIX(e->knockback_x); MIX(e->knockback_y); MIX(e->wander_angle); MIX(e->gun_angle);
        MIX(e->weapon_angle_offset); MIX(e->speed); MIX(e->flight_z); MIX(e->target_x); MIX(e->target_y);
        MIX(e->body_angle); MIX(e->alarm_ticks); MIX(e->alarm2_ticks); MIX(e->hurt_ticks); MIX(e->walk_ticks);
        MIX(e->melee_cooldown_ticks); MIX(e->image_index); MIX(e->ammo); MIX(e->facing); MIX(e->weapon_flip);
        MIX(e->active); MIX(e->dead); MIX(e->moving); MIX(e->can_melee); MIX(e->fire_ticks); MIX(e->rage);
        MIX(e->aiming); MIX(e->animation_state); MIX(e->flight_phase); MIX(e->roll_ticks); MIX(e->life_ticks);
        MIX(e->freeze); MIX(e->grenades); MIX(e->wkick); MIX(e->voiced); MIX(e->anim_extra_ticks);
        n = nt_entity_get_const(&g_game.entities, e->entity);
        if (n) { MIX(n->x); MIX(n->y); MIX(n->vx); MIX(n->vy); MIX(n->hp); }
    }
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p = &g_game.projectile_storage[i];
        if (!g_game.projectile_used[i]) continue;
        MIX(p->x); MIX(p->y); MIX(p->vx); MIX(p->vy); MIX(p->angle_degrees); MIX(p->damage);
        MIX(p->fade_progress); MIX(p->visual_scale); MIX(p->effect_radius); MIX(p->age_frames);
        MIX(p->lifetime_ticks); MIX(p->bouncing); MIX(p->fading); MIX(p->hostile); MIX(p->stuck);
        MIX(p->visual_kind); MIX(p->special_kind); MIX(p->proj_sprite_id); MIX(p->walled);
    }
    {
        const NtPlayerState *s = &g_game.players[0];
        const NtEntity *pl = nt_game_player(&g_game);
        if (pl) { MIX(pl->x); MIX(pl->y); MIX(pl->vx); MIX(pl->vy); MIX(pl->hp); }
        MIX(s->max_hp); MIX(s->rogue_ammo); MIX(s->ability_uses); MIX(s->ability_state); MIX(s->shield_active);
        MIX(s->telekinesis_active); MIX(s->headless);
        MIX(g_game.ammo); MIX(g_game.weapon_index); MIX(g_game.reload_frames); MIX(g_game.weapon_recoil);
        MIX(g_game.player_invulnerability_ticks); MIX(g_game.rad);
    }
}

static void start(uint32_t seed, unsigned race)
{
    static uint8_t tiles[48u * 48u];
    unsigned x, y;
    for (y = 0u; y < 48u; ++y) for (x = 0u; x < 48u; ++x)
        tiles[y * 48u + x] = (x < 14u || x > 34u || y < 14u || y > 34u) ? 0u : 1u; /* walls to bounce off */
    nt_game_init(&g_game, seed);
    nt_game_set_level(&g_game, tiles, 48u, 48u, 24u, 24u);
    nt_game_set_character(&g_game, (uint8_t)race);
    g_game.debug_run_godmode = 1u;
    g_game.ammo[1] = g_game.ammo[2] = g_game.ammo[3] = g_game.ammo[4] = g_game.ammo[5] = 200u;
}

static const char *const k_enemies[] = {
    "Bandit", "Barrel", "BigMaggot", "BoneFish", "BuffGator", "Crab", "CrownGuardian", "DogGuardian",
    "EliteGrunt", "EliteInspector", "EliteShielder", "ExploFreak", "ExploGuardian", "Exploder", "FastRat", "FireBaller",
    "Freak", "FrogEgg", "Gator", "GoldBarrel", "GoldScorpion", "GoldSnowTank", "Grunt", "Guardian",
    "HostileHorror", "Inspector", "InvLaserCrystal", "InvSpider", "Jock", "JungleAssassin", "JungleBandit", "JungleFly",
    "LaserCrystal", "LightningCrystal", "Maggot", "MaggotSpawn", "MeleeBandit", "Mimic", "Molefish", "Molesarge",
    "Necromancer", "PopoFreak", "RadChest", "RadChestBig", "RadMaggot", "RadMaggotChest", "Rat", "Ratking",
    "RatkingRage", "Raven", "RhinoFreak", "Salamander", "Scorpion", "Shielder", "Sniper", "SnowBot",
    "SnowBotCar", "SnowMan", "SnowTank", "Spider", "SuperFireBaller", "SuperFrog", "SuperMimic", "ToxicBarrel",
    "Turret", "Turtle", "WaterMine", "WepMimic", "Wolf", "YVBoss" };
#define ENEMIES (sizeof(k_enemies) / sizeof(k_enemies[0]))

static uint32_t enemy_case(const char *name, uint32_t seed)
{
    const NtEntity *pl;
    uint32_t tick;
    unsigned spawned = 0u, i;
    start(seed, 1u + seed % 12u);
    pl = nt_game_player(&g_game);
    for (i = 0u; i < 3u; ++i) {
        const float a = 2.1f * (float)i + (float)(seed % 7u), d = i == 0u ? 40.0f : 90.0f;
        spawned += nt_game_spawn_enemy(&g_game, name, pl->x + cosf(a) * d, pl->y + sinf(a) * d, seed + i) ? 1u : 0u;
    }
    g_hash = 2166136261u;
    MIX(spawned);
    for (tick = 0u; tick < 420u; ++tick) {
        nt_game_step(&g_game, nt_replay_script_input(tick));
        if (tick % 5u == 4u) mix_state();
    }
    return g_hash;
}

static uint32_t player_case(unsigned race, unsigned ultra, unsigned mutations)
{
    const NtEntity *pl;
    uint32_t tick;
    unsigned i;
    start(0x7000u + race * 31u + ultra * 7u + mutations, race);
    g_game.players[0].ultra_id_hook = (uint8_t)ultra;
    for (i = 1u; i <= NT_MUTATION_COUNT; ++i)
        if (mutations == 2u || (mutations == 1u && (i & 1u))) (void)nt_game_apply_mutation_direct(&g_game, (uint8_t)i);
    pl = nt_game_player(&g_game);
    (void)nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 70.0f, pl->y, 1u);
    (void)nt_game_spawn_enemy(&g_game, "Grunt", pl->x - 70.0f, pl->y + 30.0f, 2u);
    (void)nt_game_spawn_enemy(&g_game, "Scorpion", pl->x, pl->y + 90.0f, 3u);
    g_hash = 2166136261u;
    for (tick = 0u; tick < 600u; ++tick) {
        NtGameInput in = nt_replay_script_input(tick);
        in.ability_pressed = tick % 45u == 3u;
        in.ability_held = tick % 45u >= 3u && tick % 45u < 30u;
        nt_game_step(&g_game, in);
        if (tick % 5u == 4u) mix_state();
    }
    return g_hash;
}

/* Every weapon fired at walls and enemies, and every boss: the special projectile behaviours. */
static uint32_t weapon_case(size_t weapon, int boss)
{
    const NtEntity *pl;
    uint32_t tick;
    unsigned i;
    start(0x5000u + (uint32_t)weapon * 13u + (uint32_t)(boss + 1) * 977u, 1u + (unsigned)(weapon % 12u));
    g_game.weapon_index = weapon;
    if (weapon % 3u == 0u) for (i = 1u; i <= NT_MUTATION_COUNT; ++i) (void)nt_game_apply_mutation_direct(&g_game, (uint8_t)i);
    pl = nt_game_player(&g_game);
    (void)nt_game_spawn_enemy(&g_game, "Bandit", pl->x + 60.0f, pl->y, 1u);
    (void)nt_game_spawn_enemy(&g_game, "SnowTank", pl->x - 60.0f, pl->y + 20.0f, 2u);
    (void)nt_game_spawn_enemy(&g_game, "Barrel", pl->x + 20.0f, pl->y - 70.0f, 3u);
    if (boss >= 0) (void)nt_game_spawn_boss(&g_game, (uint8_t)boss, pl->x, pl->y - 110.0f, 0u);
    g_hash = 2166136261u;
    for (tick = 0u; tick < 360u; ++tick) {
        nt_game_step(&g_game, nt_replay_script_input(tick));
        if (tick % 4u == 3u) mix_state();
    }
    return g_hash;
}

/* Explosion/Collision_hitme.gml hits on every tick, so one blast at your feet is lethal. */
static void blast_is_lethal(void)
{
    NtGameInput in;
    const NtEntity *pl;
    unsigned tick;
    memset(&in, 0, sizeof(in));
    start(0x77u, 1u);
    g_game.debug_run_godmode = 0u;
    pl = nt_game_player(&g_game);
    nt_game_spawn_explosion_typed(&g_game, pl->x, pl->y, NT_EXPLO_NORMAL);
    for (tick = 0u; tick < 30u; ++tick) nt_game_step(&g_game, in);
    pl = nt_game_player(&g_game);
    assert(!pl || pl->hp <= 0);
}

#define BOSSES 16
#include "characterize_golden.inc"

int main(int argc, char **argv)
{
    const bool print = argc > 1 && strcmp(argv[1], "--print") == 0;
    size_t i;
    unsigned k = 0u, race, ultra, muts, bad = 0u;
    blast_is_lethal();
    if (print) printf("static const uint32_t k_golden[] = {\n");
    for (i = 0u; i < ENEMIES; ++i) {
        const uint32_t h = enemy_case(k_enemies[i], 0x900u + (uint32_t)i);
        if (print) printf("    0x%08Xu, /* %s */\n", h, k_enemies[i]);
        else if (k_golden[k] != h) { printf("enemy %s changed\n", k_enemies[i]); ++bad; }
        ++k;
    }
    for (race = 1u; race <= 12u; ++race) for (ultra = 0u; ultra <= 3u; ++ultra) for (muts = 0u; muts < 3u; ++muts) {
        const uint32_t h = player_case(race, ultra, muts);
        if (print) printf("    0x%08Xu, /* race %u ultra %u mutations %u */\n", h, race, ultra, muts);
        else if (k_golden[k] != h) { printf("race %u ultra %u mutations %u changed\n", race, ultra, muts); ++bad; }
        ++k;
    }
    for (i = 0u; i < nt_arsenal_weapon_count; ++i) {
        const uint32_t h = weapon_case(i, -1);
        if (print) printf("    0x%08Xu, /* weapon %u */\n", h, (unsigned)i);
        else if (k_golden[k] != h) { printf("weapon %u changed\n", (unsigned)i); ++bad; }
        ++k;
    }
    for (i = 0u; i < BOSSES; ++i) {
        const uint32_t h = weapon_case(i % 5u, (int)i);
        if (print) printf("    0x%08Xu, /* boss %u */\n", h, (unsigned)i);
        else if (k_golden[k] != h) { printf("boss %u changed\n", (unsigned)i); ++bad; }
        ++k;
    }
    if (print) { printf("    0u };\n"); return 0; }
    assert(bad == 0u);
    printf("test_characterize OK (%u cases)\n", k);
    return 0;
}
