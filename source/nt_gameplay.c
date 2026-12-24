#include "nt_gameplay.h"
#include "nt_player_slot.h"
#include "nt_credits_data.h"
#include "nt_world_tiles.h" /* NT_FLOOR_META_* */
#include "nt_levelgen.h"
#include "nt_enemy_data.h"
#include "nt_chest_data.h"
#include "nt_character_data.h"
#include "nt_ultra_data.h"
#include "nt_cull.h"

#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Audio events. GML: scripts/snd_play*; underwater substitutions in snd_play_gun*.gml (Oasis, area 101). */
static void emit_sfx_at(NtGame *game, uint16_t id, NtSfxMode mode, float distance)
{
    if (game->current_area_id == 101) {
        if ((mode == NT_SFX_GUN || mode == NT_SFX_GUN_SMALL) && id != NT_SND_sndOasisMelee)
            id = NT_SND_sndOasisShoot;
        else if (mode == NT_SFX_GUN_BIG)
            id = NT_SND_sndOasisShoot;
    }
    nt_sfx_push(&game->sfx, id, mode, 0.2f, 1.0f, distance);
}

static void spawn_portal_spark(NtGame *game, float x, float y, float speed);
static void emit_sfx(NtGame *game, uint16_t id, NtSfxMode mode)
{
    emit_sfx_at(game, id, mode, 0.0f);
}

uint16_t nt_game_mutation_sound(uint8_t mut_id)
{
    /* scripts/scrSkills/scrSkills.gml skill_msnd[], indexed by skill id. */
    static const uint16_t sounds[] = {
        NT_SND_sndMut,
        NT_SND_sndMutRhinoSkin,
        NT_SND_sndMutExtraFeet,
        NT_SND_sndMutPlutoniumHunger,
        NT_SND_sndMutRabbitPaw,
        NT_SND_sndMutThroneButt,
        NT_SND_sndMutLuckyShot,
        NT_SND_sndMutBloodLust,
        NT_SND_sndMutGammaGuts,
        NT_SND_sndMutSecondStomach,
        NT_SND_sndMutBackMuscle,
        NT_SND_sndMutScarierFace,
        NT_SND_sndMutEuphoria,
        NT_SND_sndMutLongArms,
        NT_SND_sndMutBoilingVeins,
        NT_SND_sndMutShotgunFingers,
        NT_SND_sndMutRecycleGland,
        NT_SND_sndMutLaserBrain,
        NT_SND_sndMutLastWish,
        NT_SND_sndMutEagleEyes,
        NT_SND_sndMutImpactWrists,
        NT_SND_sndMutBoltMarrow,
        NT_SND_sndMutStress,
        NT_SND_sndMutTriggerFingers,
        NT_SND_sndMutSharpTeeth,
        NT_SND_sndMutPatience,
        NT_SND_sndMutHammerhead,
        NT_SND_sndMutStrongSpirit,
        NT_SND_sndMutOpenMind,
        NT_SND_sndMutHeavyHeart,
    };
    return mut_id && mut_id < sizeof(sounds) / sizeof(sounds[0]) ? sounds[mut_id] : NT_SND_NONE;
}

uint16_t nt_game_mutant_sound(uint8_t race, NtMutantSound kind)
{
    /* scripts/scrRaces/scrRaces.gml scr_race_get_sound(race, kind). */
    static const uint16_t ids[15][NT_MUTANT_SOUND_COUNT] = {
        {NT_SND_sndMutant1Slct, NT_SND_sndMutant1Cnfm, NT_SND_sndMutant1Wrld, NT_SND_sndMutant1Valt, NT_SND_sndMutant1Chst, NT_SND_sndMutant1LowH},
        {NT_SND_sndMutant2Slct, NT_SND_sndMutant2Cnfm, NT_SND_sndMutant2Wrld, NT_SND_sndMutant2Valt, NT_SND_sndMutant2Chst, NT_SND_sndMutant2LowH},
        {NT_SND_sndMutant3Slct, NT_SND_sndMutant3Cnfm, NT_SND_sndMutant3Wrld, NT_SND_sndMutant3Valt, NT_SND_sndMutant3Chst, NT_SND_sndMutant3LowH},
        {NT_SND_sndMutant4Slct, NT_SND_sndMutant4Cnfm, NT_SND_sndMutant4Wrld, NT_SND_sndMutant4Valt, NT_SND_sndMutant4Chst, NT_SND_sndMutant4LowH},
        {NT_SND_sndMutant5Slct, NT_SND_sndMutant5Cnfm, NT_SND_sndMutant5Wrld, NT_SND_sndMutant5Valt, NT_SND_sndMutant5Chst, NT_SND_sndMutant5LowH},
        {NT_SND_sndMutant6Slct, NT_SND_sndMutant6Cnfm, NT_SND_sndMutant6Wrld, NT_SND_sndMutant6Valt, NT_SND_sndMutant6Chst, NT_SND_sndMutant6LowH},
        {NT_SND_sndMutant7Slct, NT_SND_sndMutant7Cnfm, NT_SND_sndMutant7Wrld, NT_SND_sndMutant7Valt, NT_SND_sndMutant7Chst, NT_SND_sndMutant7LowH},
        {NT_SND_sndMutant8Slct, NT_SND_sndMutant8Cnfm, NT_SND_sndMutant8Wrld, NT_SND_sndMutant8Valt, NT_SND_sndMutant8Chst, NT_SND_sndMutant8LowH},
        {NT_SND_sndMutant9Slct, NT_SND_sndMutant9Cnfm, NT_SND_sndMutant9Wrld, NT_SND_sndMutant9Valt, NT_SND_sndMutant9Chst, NT_SND_sndMutant9LowH},
        {NT_SND_sndMutant10Slct, NT_SND_sndMutant10Cnfm, NT_SND_sndMutant10Wrld, NT_SND_sndMutant10Valt, NT_SND_sndMutant10Chst, NT_SND_sndMutant10LowH},
        {NT_SND_sndMutant11Slct, NT_SND_sndMutant11Cnfm, NT_SND_sndMutant11Wrld, NT_SND_sndMutant11Valt, NT_SND_sndMutant11Chst, NT_SND_sndMutant11LowH},
        {NT_SND_sndMutant12Slct, NT_SND_sndMutant12Cnfm, NT_SND_sndMutant12Wrld, NT_SND_sndMutant12Valt, NT_SND_sndMutant12Chst, NT_SND_sndMutant12LowH},
        {0}, /* BigDog */
        {NT_SND_sndMutant14Turn, NT_SND_sndMutant14Turn, NT_SND_sndMutant14Wrld, NT_SND_sndMutant14Valt, NT_SND_sndMutant14Chst, NT_SND_sndMutant14LowH},
        {NT_SND_sndMutant15Slct, NT_SND_sndMutant15Cnfm, NT_SND_sndMutant15Wrld, NT_SND_sndMutant15Valt, NT_SND_sndMutant15Chst, NT_SND_sndMutant15LowH},
    };
    if (race < 1u || race > 15u || (unsigned)kind >= (unsigned)NT_MUTANT_SOUND_COUNT) return NT_SND_NONE;
    return ids[race - 1u][kind];
}

uint16_t nt_game_reload_sound(const NtWeaponData *weapon)
{
    /* scripts/scrPlayerGunReloadFX: the last snd_play that applies to the weapon. */
    if (!weapon) return NT_SND_NONE;
    if (weapon->ammo_type == 2u) return NT_SND_sndShotReload;
    if (strstr(weapon->symbol, "grenade") || strstr(weapon->symbol, "toxic_launcher") ||
        strstr(weapon->symbol, "hyper_launcher") || strstr(weapon->symbol, "nuke_launcher") ||
        strstr(weapon->symbol, "cluster_launcher")) return NT_SND_sndNadeReload;
    if (strncmp(weapon->name, "LIGHTNING", 9) == 0) return NT_SND_sndLightningReload;
    if (strncmp(weapon->name, "PLASMA", 6) == 0) return NT_SND_sndPlasmaReload;
    if (weapon->ammo_type == 0u) return NT_SND_sndMeleeFlip;
    if (weapon->ammo_type == 3u) return NT_SND_sndCrossReload;
    return NT_SND_NONE;
}

int nt_game_next_boss_intro(const NtGame *game, uint32_t *seen)
{
    size_t i;
    if (!game || !seen) return -1;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *boss = &game->boss_storage[i];
        uint32_t stamp;
        if (!game->boss_used[i]) {
            seen[i] = 0u;
            continue;
        }
        if (!boss->active || boss->dead || boss->sleeping) continue;
        if (boss->boss_id == NT_BOSS_NOTHING && !game->throne_active) continue;
        if ((boss->boss_id == NT_BOSS_LIL_HUNTER || boss->boss_id == NT_BOSS_HYPER_CRYSTAL) &&
            !boss->intro_done) continue;
        if (boss->boss_id == NT_BOSS_BANDIT && (!boss->intro_done || boss->loops)) continue;
        if (boss->boss_id == NT_BOSS_NOTHING2 && boss->loops != 1u) continue;
        if (boss->boss_id == NT_BOSS_FROG_QUEEN && boss->loops != 1u) continue; /* FrogQueen/Alarm_1 */
        if (boss->boss_id == NT_BOSS_LAST && (!boss->intro_done || (boss->phase == 1u && boss->charge >= 0))) continue;
        stamp = (uint32_t)game->boss_generations[i] + 1u;
        if (seen[i] == stamp) continue;
        seen[i] = stamp;
        if (boss->boss_id == NT_BOSS_TECHNOMANCER) {
            /* One intro for the group: their Alarm_3 all call scrBossIntro(7) on the same frame. */
            size_t j;
            for (j = 0u; j < NT_GAME_BOSS_CAPACITY; ++j)
                if (game->boss_used[j] && game->boss_storage[j].boss_id == NT_BOSS_TECHNOMANCER)
                    seen[j] = (uint32_t)game->boss_generations[j] + 1u;
        }
        return (int)boss->boss_id;
    }
    return -1;
}

uint16_t nt_game_enemy_tell_sound(const char *name)
{
    /* The snd_play of each enemy's Alarm_1 when it starts aiming or charging. */
    static const struct { const char *name; uint16_t sound; } tells[] = {
        { "Sniper", NT_SND_sndSniperTarget },
        { "LaserCrystal", NT_SND_sndLaserCrystalCharge },
        { "InvLaserCrystal", NT_SND_sndLaserCrystalCharge },
        { "LightningCrystal", NT_SND_sndLightningCrystalCharge },
        { "SnowTank", NT_SND_sndSnowTankAim },
        { "GoldSnowTank", NT_SND_sndGoldTankAim },
        { "Salamander", NT_SND_sndSalamanderCharge },
        { "SnowBot", NT_SND_sndSnowBotSlideStart },
        { "ExploGuardian", NT_SND_sndExploGuardianCharge },
        { "EliteInspector", NT_SND_sndEliteInspectorStart },
        { "Scorpion", NT_SND_sndScorpionFireStart }
    };
    size_t i;
    for (i = 0u; name && i < sizeof(tells) / sizeof(tells[0]); ++i)
        if (strcmp(tells[i].name, name) == 0) return tells[i].sound;
    return NT_SND_NONE;
}

uint16_t nt_game_enemy_fire_sound(const char *name)
{
    /* First firing sound in each object's Alarm events (objects/<name>/Alarm_*.gml). */
    static const struct { const char *name; uint16_t sound; } fire[] = {
        { "Bandit", NT_SND_sndEnemyFire },
        { "BuffGator", NT_SND_sndFlakCannon },
        { "Crab", NT_SND_sndOasisCrabAttack },
        { "CrownGuardian", NT_SND_sndBigBallFire },
        { "EliteGrunt", NT_SND_sndGruntFire },
        { "EliteInspector", NT_SND_sndEliteInspectorFire },
        { "EliteShielder", NT_SND_sndEliteShielderFire },
        { "ExploGuardian", NT_SND_sndExploGuardianFire },
        { "FireBaller", NT_SND_sndFireballerFire },
        { "Gator", NT_SND_sndShotgun },
        { "GoldScorpion", NT_SND_sndGoldScorpionFire },
        { "GoldSnowTank", NT_SND_sndGoldTankShoot },
        { "Grunt", NT_SND_sndGruntFire },
        { "Guardian", NT_SND_sndGuardianFire },
        { "Inspector", NT_SND_sndGruntFire },
        { "InvLaserCrystal", NT_SND_sndLaser },
        { "Jock", NT_SND_sndJockFire },
        { "JungleAssassin", NT_SND_sndAssassinAttack },
        { "JungleBandit", NT_SND_sndEnemyFire },
        { "JungleFly", NT_SND_sndFlyFire },
        { "LaserCrystal", NT_SND_sndLaser },
        { "LightningCrystal", NT_SND_sndLightningPistol },
        { "MeleeBandit", NT_SND_sndAssassinAttack },
        { "MoleFish", NT_SND_sndMolefishFire },
        { "Molesarge", NT_SND_sndMolesargeFire },
        { "PopoFreak", NT_SND_sndGruntFire },
        { "Raven", NT_SND_sndEnemyFire },
        { "Salamander", NT_SND_sndSalamanderFire },
        { "Scorpion", NT_SND_sndScorpionFire },
        { "Shielder", NT_SND_sndGruntFire },
        { "Sniper", NT_SND_sndSniperFire },
        { "SnowBot", NT_SND_sndSnowBotThrow },
        { "SnowBotCar", NT_SND_sndSnowBotThrow },
        { "SnowTank", NT_SND_sndSnowTankShoot },
        { "SuperFireBaller", NT_SND_sndSuperFireballerFire },
        { "Turret", NT_SND_sndTurretFire },
    };
    size_t i;
    for (i = 0u; name && i < sizeof(fire) / sizeof(fire[0]); ++i)
        if (strcmp(fire[i].name, name) == 0) return fire[i].sound;
    return NT_SND_NONE;
}

static uint16_t boss_fire_sound(uint8_t boss_id)
{
    switch (boss_id) {
    case NT_BOSS_BANDIT:
    case NT_BOSS_SCRAP: return NT_SND_sndEnemyFire;
    case NT_BOSS_LIL_HUNTER: return NT_SND_sndLilHunterBouncer;
    case NT_BOSS_FROG_QUEEN: return NT_SND_sndBallMamaFire;
    case NT_BOSS_NOTHING: return NT_SND_sndNothingFire;
    default: return NT_SND_NONE;
    }
}

/* scr_hit.gml:27 (snd_play_hit) and enemy/Destroy_0.gml:30 (snd_play). */
static void emit_object_sfx(NtGame *game, const char *object, float x, float y, bool died)
{
    const NtObjectSound *sound = nt_object_sound(object);
    const NtEntity *player = nt_entity_get(&game->entities, game->player);
    if (!sound) sound = nt_object_sound("enemy");
    if (!sound) return;
    emit_sfx_at(game, sound->hurt, NT_SFX_HIT, player ? hypotf(player->x - x, player->y - y) : 0.0f);
    if (died) emit_sfx(game, sound->dead, NT_SFX_PLAY);
}

void nt_game_add_screenshake(NtGame *game, float amount)
{
    if (game) game->shake += amount; /* opt_shake = 1 until the options menu exists */
}

void nt_game_camera_kick(NtGame *game, float angle_degrees, float shift, float shake)
{
    if (!game) return;
    game->shake_view_x += cosf(angle_degrees * 3.14159265f / 180.0f) * shift;
    game->shake_view_y -= sinf(angle_degrees * 3.14159265f / 180.0f) * shift;
    game->shake += shake;
}

static float shake_random(NtGame *game, float range)
{
    uint32_t x = game->shake_rng ? game->shake_rng : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->shake_rng = x;
    return ((float)(x >> 8) * (2.0f / 16777216.0f) - 1.0f) * range; /* orandom */
}

/* BackCont/Step_0.gml:80-126, one 30 Hz tick. */
static void update_screenshake(NtGame *game)
{
    const float sx = game->shake_view_x + shake_random(game, game->shake);
    const float sy = game->shake_view_y + shake_random(game, game->shake);
    game->camera_offset_x += (sx - game->camera_offset_x) * 0.4f;
    game->camera_offset_y += (sy - game->camera_offset_y) * 0.4f;
    game->shake_view_x = floorf(game->shake_view_x * 0.6f + 0.5f);
    game->shake_view_y = floorf(game->shake_view_y * 0.6f + 0.5f);
    if (game->shake > 10.0f) game->shake *= 0.8f;
    else if (game->shake > 0.0f) game->shake = game->shake > 1.0f ? game->shake - 1.0f : 0.0f;
}

/* scrPowers.gml: sounds of the active ability, detected from the tick's result. */
static void emit_ability_sfx(NtGame *game, NtGameInput input, uint32_t uses_before)
{
    const NtPlayerState *ps = &game->players[0];
    const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
    uint16_t loop = NT_SND_NONE, once = NT_SND_NONE;
    if (!ps->active) return;
    if (ps->race_id == NT_RACE_EYES && ps->telekinesis_active)
        loop = tb ? NT_SND_sndEyesLoopUpg : NT_SND_sndEyesLoop;
    if (ps->race_id == NT_RACE_HORROR) {
        if (input.ability_pressed)
            once = game->rad > 0u ? NT_SND_sndHorrorBeam : NT_SND_sndHorrorEmpty;
        if (input.ability_held && game->rad > 0u)
            loop = tb ? NT_SND_sndHorrorLoopTB : NT_SND_sndHorrorLoop;
    } else if (ps->ability_uses != uses_before) {
        switch (ps->race_id) {
        case NT_RACE_FISH: once = tb ? NT_SND_sndFishRollUpg : NT_SND_sndRoll; break;
        case NT_RACE_CRYSTAL: once = NT_SND_sndCrystalShield; break;
        case NT_RACE_MELTING: once = tb ? NT_SND_sndCorpseExploUpg : NT_SND_sndCorpseExplo; break;
        case NT_RACE_PLANT: once = tb ? NT_SND_sndPlantFireTB : NT_SND_sndPlantFire; break;
        case NT_RACE_VENUZ: once = tb ? NT_SND_sndPopPopUpg : NT_SND_sndPopPop; break;
        case NT_RACE_ROBOT: once = tb ? NT_SND_sndRobotEatUpg : NT_SND_sndRobotEat; break;
        case NT_RACE_CHICKEN: once = NT_SND_sndChickenThrow; break;
        case NT_RACE_REBEL: once = tb ? NT_SND_sndSpawnSuperAlly : NT_SND_NONE; break;
        case NT_RACE_ROGUE: once = NT_SND_sndRogueAim; break;
        default: break;
        }
    }
    emit_sfx(game, once, NT_SFX_PLAY);
    if (loop != game->sfx_ability_loop) {
        emit_sfx(game, game->sfx_ability_loop, NT_SFX_STOP);
        emit_sfx(game, loop, NT_SFX_LOOP);
        game->sfx_ability_loop = loop;
    }
}

/* Player/Create_0.gml:27-28 and scrPlayerCreate.gml:48 (scr_race_get_sound). */
static uint16_t race_sfx(uint8_t race, bool dead)
{
    static const uint16_t hurt_ids[15] = {
        NT_SND_sndMutant1Hurt, NT_SND_sndMutant2Hurt, NT_SND_sndMutant3Hurt, NT_SND_sndMutant4Hurt,
        NT_SND_sndMutant5Hurt, NT_SND_sndMutant6Hurt, NT_SND_sndMutant7Hurt, NT_SND_sndMutant8Hurt,
        NT_SND_sndMutant9Hurt, NT_SND_sndMutant10Hurt, NT_SND_sndMutant11Hurt, NT_SND_sndMutant12Hurt,
        NT_SND_NONE, NT_SND_sndMutant14Hurt, NT_SND_sndMutant15Hurt };
    static const uint16_t dead_ids[15] = {
        NT_SND_sndMutant1Dead, NT_SND_sndMutant2Dead, NT_SND_sndMutant3Dead, NT_SND_sndMutant4Dead,
        NT_SND_sndMutant5Dead, NT_SND_sndMutant6Dead, NT_SND_sndMutant7Dead, NT_SND_sndMutant8Dead,
        NT_SND_sndMutant9Dead, NT_SND_sndMutant10Dead, NT_SND_sndMutant11Dead, NT_SND_sndMutant12Dead,
        NT_SND_NONE, NT_SND_sndMutant14Dead, NT_SND_sndMutant15Dead };
    const unsigned i = race >= 1u && race <= 15u ? race - 1u : 0u;
    return dead ? dead_ids[i] : hurt_ids[i];
}

#define NT_PI 3.14159265358979323846f

/* Generated from mskBullet1/2 .yy bboxes and origins by generate_weapon_data.js. */
extern const float nt_bullet_mask_extents[2][4];
/* Generated from mskPlayer's inclusive bbox and origin in its .yy. */
extern const float nt_player_mask_extents[4];
static bool add_pickup_typed(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount, uint8_t ammo_type);

typedef struct DrawDispatch {
    const NtGame *game;
    NtGameDrawFn draw;
    void *user;
} DrawDispatch;

static void clear_level_transients(NtGame *game);
static void restart_simple_level(NtGame *game);
static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount);
static void grant_ammo_popup(NtGame *game, uint8_t ammo_type, uint16_t amount);
static bool spawn_weapon_pickup(NtGame *game, float x, float y,
    uint16_t weapon_id, bool has_ammo, bool cursed, bool scatter);
static void big_guardian_burst(NtGame *game, float x, float y);
static void throne2_campfire(NtGame *game, float x, float y);
static void step_throne2(NtGame *game);
static void win_begin(NtGame *game, uint8_t kind, uint8_t state, float x, float y, uint16_t ticks);
static void spawn_charge_particle(NtGame *game, float x, float y);
static void spawn_beam_charge_particle(NtGame *game, float x, float y);
static bool spawn_enemy_with_flags(NtGame *game, const char *name, float x,
    float y, uint32_t seed, uint16_t flags);
static void service_maggot_bursts(NtGame *game);
static bool blocked(const NtGame *game, float x, float y);
static void strict_ai_spawn(NtRng *rng, NtGameEnemy *enemy, const char *name);
static bool shield_blocks(NtGame *game, size_t index);
static bool pool_has_room(const NtGame *game, size_t count);
static bool corpse_is_big(const char *name);
static void melting_explode(NtGame *game, float x, float y, bool big);
static void for_each_player(NtGame *game, void (*fn)(NtGame *, void *), void *arg);
/* A blast, cloud or stray shot of the scenery hurts every player within radius; true if it reached one.
   angle NAN = away from the centre. */
static bool hazard_hurt(NtGame *game, float x, float y, float radius, float damage, float angle,
    unsigned immunity, const char *cause);
#define NT_HAZARD_BOILING_VEINS 1u /* immune at 4 HP or less */
#define NT_HAZARD_FROG 2u          /* Frog breathes toxic gas */
static void ai_ref_at(NtGame *game, float x, float y);
static void start_burst(NtGame *game, const NtWeaponData *weapon);
static bool projectile_wall_at(const NtGame *game, float x, float y,
    const float extent[4]);
static void portal_clear_overlapping_walls(NtGame *game);

static void van_run_over(NtGame *game, const NtGameBoss *b);
static void spawn_acid_streaks(NtGame *game, float x, float y, float base, unsigned n, float step);
static void throne_want_statue(NtGame *game, float x, float y, float r);
static void spawn_reload_casings(NtGame *game, const NtWeaponData *weapon);
static void spawn_lightning(NtGame *game, float x, float y, float dir, unsigned length);
static void spawn_bolt(NtGame *game, float x, float y, float dir, unsigned length, bool hostile);
static void spawn_beam(NtGame *game, float x, float y, float angle, bool hostile);
static void spawn_blast(NtGame *game, float x, float y, NtExplosionKind kind, bool hurts_player);
static void update_blasts(NtGame *game);
static void spawn_fire_casing(NtGame *game, const NtWeaponData *weapon, const NtEntity *player);

static bool is_mimic_name(const char *name)
{
    return name && (strcmp(name, "Mimic") == 0 ||
        strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0);
}

static int weapon_index_by_id(uint16_t id);
static void spawn_weapon_fx(NtGame *game, uint8_t kind, float x, float y,
    float vx, float vy, float rot, uint16_t life_frames);
static void spawn_blood_streaks(NtGame *game, float x, float y, float base_ang);
static void spawn_death_debris(NtGame *game, uint8_t kind, unsigned count, float x, float y);
static void spawn_shield_end(NtGame *game, const NtGameEnemy *enemy, const NtEntity *entity);
static void spawn_bubble_pop(NtGame *game, float x, float y);
static void emit_wall_break(NtGame *game);

static void melting_explode_dead_prop_cb(void *ctx, float x, float y);

static void spawn_curse(NtGame *game, float x, float y);
static void spawn_heal_fx(NtGame *game);
static void spawn_laser_charge(NtGame *game, float x, float y, float dir_deg, float speed, uint16_t life);

static bool is_chest_pickup(uint8_t type)
{
    return type == NT_PICKUP_WEAPON_CHEST || type == NT_PICKUP_AMMO_CHEST ||
        type == NT_PICKUP_HEALTH_CHEST || type == NT_PICKUP_BIG_WEAPON_CHEST ||
        type == NT_PICKUP_CURSED_CHEST || type == NT_PICKUP_CURSED_BIG_CHEST ||
        type == NT_PICKUP_AMMO_CHEST_MYSTERY || type == NT_PICKUP_GIANT_WEAPON_CHEST ||
        type == NT_PICKUP_GOLD_CHEST || type == NT_PICKUP_ROGUE_CHEST ||
        type == NT_PICKUP_IDPD_CHEST || type == NT_PICKUP_GIANT_AMMO_CHEST;
}

void nt_game_add_freeze(NtGame *game, unsigned ms)
{
    if (!game) return;
    ms += game->freeze_ms;
    game->freeze_ms = (uint16_t)(ms > NT_GAME_FREEZE_MAX_MS ? NT_GAME_FREEZE_MAX_MS : ms);
}

/* `size` of the enemy object (Create_0.gml); 1 unless listed. */
static unsigned enemy_size(const char *name)
{
    static const char *const two[] = {"Crab", "ExploGuardian", "GoldScorpion", "GoldSnowTank",
        "InvLaserCrystal", "Jock", "LaserCrystal", "LightningCrystal", "MaggotSpawn", "PopoFreak",
        "RadChest", "RadChestBig", "RadMaggotChest", "Ratking", "RhinoFreak", "Scorpion",
        "SnowBot", "SnowTank"};
    size_t i;
    if (!name) return 1u;
    if (strcmp(name, "DogGuardian") == 0) return 5u;
    if (strcmp(name, "Guardian") == 0 || strcmp(name, "CrownGuardian") == 0) return 3u;
    for (i = 0u; i < sizeof(two) / sizeof(two[0]); ++i)
        if (strcmp(name, two[i]) == 0) return 2u;
    return 1u;
}

bool nt_game_take_freeze_tick(NtGame *game, unsigned tick_ms)
{
    if (!game || !tick_ms || game->freeze_ms < tick_ms) return false;
    game->freeze_ms = (uint16_t)(game->freeze_ms - tick_ms);
    return true;
}

static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount);

/* HealFX/Create_0.gml: image_speed 0.4, vspeed -2; Other_7 ends it after its 7 frames (18 ticks). */
static void spawn_heal_fx(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    if (pl) spawn_weapon_fx(game, 60u, pl->x, pl->y, 0.0f, -2.0f, 0.0f, 18u);
}

/* LaserCharge: static random(4) frame, moves along motion_add until alarm[0]. */
static void spawn_laser_charge(NtGame *game, float x, float y, float dir_deg, float speed, uint16_t life)
{
    const float a = dir_deg * NT_PI / 180.0f;
    spawn_weapon_fx(game, 61u, x, y, cosf(a) * speed, -sinf(a) * speed,
        (float)nt_rng_bounded(&game->rng, 4u), life ? life : 1u);
}

/* Player/Collision_WepPickup.gml:89-107: Crown of Protection turns the ammo into health. */
static void take_weapon_ammo(NtGame *game, uint8_t ammo_type)
{
    if (nt_game_has_crown(game, NT_CROWN_PROTECTION)) {
        NtEntity *pl = nt_entity_get(&game->entities, game->player);
        if (!pl) return;
        pl->hp = (int16_t)(pl->hp + 1 + (nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH) ? 1 : 0));
        if (pl->hp > (int16_t)game->player_max_hp) pl->hp = (int16_t)game->player_max_hp;
        spawn_heal_fx(game); /* Collision_WepPickup.gml:95 */
        emit_sfx(game, NT_SND_sndHPPickup, NT_SFX_PLAY);
    } else {
        const uint16_t gain = (uint16_t)(2u * nt_game_ammo_pickup_amount(game, ammo_type));
        grant_ammo_amount(game, ammo_type, gain);
        game->debug_last_ammo_gained = gain;
    }
}

/* Effects that belong to the whole team (loot, rads, portal, bosses) apply if either player has them. */
static bool team_race(const NtGame *game, uint8_t race)
{
    if (game->player_race_id == race) return true;
    return game->active_player_count > 1u && (game->seat_race[0] == race || game->seat_race[1] == race);
}

static bool team_ultra(const NtGame *game, uint8_t race, uint8_t ultra)
{
    unsigned i;
    if (nt_game_has_ultra(game, race, ultra)) return true;
    if (!game || game->active_player_count < 2u) return false;
    for (i = 0u; i < 2u; ++i)
        if (game->seat_race[i] == race && game->seat_ultra[i] == ultra) return true;
    return false;
}


uint16_t nt_game_ammo_pickup_amount(const NtGame *game, uint8_t ammo_type)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:105-128:
       Base typ_ammo = {32, 8, 7, 6, 10}; ONLY Fish adds {+8, +2, +2, +2, +3}. */
    static const uint16_t base_amt[6] = { 0u, 32u, 8u, 7u, 6u, 10u };
    static const uint16_t fish_bonus[6] = { 0u, 8u, 2u, 2u, 2u, 3u };
    if (ammo_type == 0u || ammo_type > 5u) return 0u;
    if (game && game->player_race_id == NT_RACE_FISH)
        return (uint16_t)(base_amt[ammo_type] + fish_bonus[ammo_type] +
            (nt_game_has_crown(game, NT_CROWN_HASTE) ? 1u : 0u)); /* scrAmmoInit.gml:140 */
    return (uint16_t)(base_amt[ammo_type] + (game && nt_game_has_crown(game, NT_CROWN_HASTE) ? 1u : 0u));
}

static const char *chest_closed_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChest";
    case NT_PICKUP_CURSED_CHEST: return "CursedChest";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChest";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChest";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMystery";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChest";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChest";
    case NT_PICKUP_GOLD_CHEST: return "GoldChest";
    case NT_PICKUP_ROGUE_CHEST: return "RogueChest";
    case NT_PICKUP_IDPD_CHEST: return "IDPDChest";
    case NT_PICKUP_GIANT_AMMO_CHEST: return "GiantAmmoChest";
    default: return "WeaponChest";
    }
}

static const char *chest_open_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChestOpen";
    case NT_PICKUP_CURSED_CHEST: return "CursedChestOpen";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChestOpen";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChestOpen";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMysteryOpen";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChestOpen";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChestOpen";
    case NT_PICKUP_GOLD_CHEST: return "GoldChestOpen";
    case NT_PICKUP_ROGUE_CHEST: return "RogueChestOpen";
    case NT_PICKUP_IDPD_CHEST: return "IDPDChestOpen";
    case NT_PICKUP_GIANT_AMMO_CHEST: return "GiantAmmoChestOpen";
    default: return "WeaponChestOpen";
    }
}

static const char *chest_data_profile_name(uint8_t type)
{
    switch (type) {
    case NT_PICKUP_BIG_WEAPON_CHEST: return "BigWeaponChest";
    case NT_PICKUP_CURSED_BIG_CHEST: return "CursedBigChest";
    case NT_PICKUP_AMMO_CHEST: return "AmmoChest";
    case NT_PICKUP_AMMO_CHEST_MYSTERY: return "AmmoChestMystery";
    case NT_PICKUP_HEALTH_CHEST: return "HealthChest";
    case NT_PICKUP_GIANT_WEAPON_CHEST: return "GiantWeaponChest";
    case NT_PICKUP_GIANT_AMMO_CHEST: return "GiantWeaponChest";
    default: return "WeaponChest";
    }
}

static const NtEnemyData *enemy_data_named(const char *name)
{
    size_t i;
    for (i = 0; i < nt_area1_enemy_count; ++i)
        if (strcmp(nt_area1_enemy_data[i].name, name) == 0)
            return &nt_area1_enemy_data[i];
    return NULL;
}

static float rng_range(NtRng *rng, float low, float high);
static void touch_vault_crown(NtGame *game); /* CrownPickup, defined with the step */

static NtGameEnemy *enemy_from_entity(NtGame *game, const NtEntity *entity)
{
    uint16_t index, generation;
    NtHandle handle;
    if (!game || !entity) return NULL;
    memcpy(&index, entity->user.bytes, sizeof(index));
    memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
    handle.index = index; handle.generation = generation;
    return (NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
}

static const NtGameEnemy *enemy_from_entity_const(const NtGame *game,
    const NtEntity *entity)
{
    uint16_t index, generation;
    NtHandle handle;
    if (!game || !entity) return NULL;
    memcpy(&index, entity->user.bytes, sizeof(index));
    memcpy(&generation, entity->user.bytes + sizeof(index), sizeof(generation));
    handle.index = index; handle.generation = generation;
    return (const NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
}

static bool enemy_blocked(const NtGame *game, const NtGameEnemy *enemy,
    float x, float y)
{
    int min_x, max_x, min_y, max_y, tx, ty;
    if (!game->tiles || !game->map_width || !game->map_height) return true;
    if (game->world_is_walkable && !game->debug_map_active) {
        min_x = (int)floorf((x - enemy->mask_left) / 16.0f);
        max_x = (int)floorf((x + enemy->mask_right) / 16.0f);
        min_y = (int)floorf((y - enemy->mask_top) / 16.0f);
        max_y = (int)floorf((y + enemy->mask_bottom) / 16.0f);
        for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
            if (!game->world_is_walkable(game->world_cb_user, tx, ty)) return true;
        }
        return false;
    }
    min_x = (int)floorf((x - enemy->mask_left) / NT_GAME_TILE_SIZE);
    max_x = (int)floorf((x + enemy->mask_right) / NT_GAME_TILE_SIZE);
    min_y = (int)floorf((y - enemy->mask_top) / NT_GAME_TILE_SIZE);
    max_y = (int)floorf((y + enemy->mask_bottom) / NT_GAME_TILE_SIZE);
    for (ty = min_y; ty <= max_y; ++ty) for (tx = min_x; tx <= max_x; ++tx) {
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height ||
            game->tiles[(size_t)ty * game->map_width + (size_t)tx] != NT_TILE_FLOOR)
            return true;
    }
    return false;
}

/* A monster that ended up overlapping a wall (spawn, push) rejects every step and
   flips in place for good: move it to the nearest free spot. */
static void enemy_unstick(const NtGame *game, NtEntity *entity, const NtGameEnemy *enemy)
{
    int r, k;
    if (enemy->is_prop || game->debug_map_active || !game->tiles) return;
    if (!enemy_blocked(game, enemy, entity->x, entity->y)) return;
    for (r = 2; r <= 48; r += 2) for (k = 0; k < 8; ++k) {
        const float x = entity->x + (float)r * cosf((float)k * NT_PI / 4.0f);
        const float y = entity->y + (float)r * sinf((float)k * NT_PI / 4.0f);
        if (!enemy_blocked(game, enemy, x, y)) { entity->x = x; entity->y = y; return; }
    }
}

static bool enemy_line_blocked(const NtGame *game, float x0, float y0,
    float x1, float y1)
{
    const float dx = x1 - x0, dy = y1 - y0;
    const unsigned steps = (unsigned)ceilf(sqrtf(dx * dx + dy * dy));
    unsigned i;
    for (i = 1; i <= steps; ++i) {
        const float t = (float)i / (float)(steps ? steps : 1u);
        const float px = x0 + dx * t;
        const float py = y0 + dy * t;
        if (game->world_is_wall && !game->debug_map_active) {
            if (game->world_is_wall(game->world_cb_user,
                (int)floorf(px / 16.0f), (int)floorf(py / 16.0f)))
                return true;
        } else {
            const int tx = (int)floorf(px / NT_GAME_TILE_SIZE);
            const int ty = (int)floorf(py / NT_GAME_TILE_SIZE);
            if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height ||
                game->tiles[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL)
                return true;
        }
    }
    return false;
}

static void enemy_relocate_to_floor(const NtGame *game, NtEntity *entity)
{
    float best_distance = HUGE_VALF;
    uint16_t best_x = 0, best_y = 0, x, y;
    for (y = 0; y < game->map_height; ++y) for (x = 0; x < game->map_width; ++x) {
        const float cx = x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float cy = y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        const float dx = cx - entity->x, dy = cy - entity->y;
        const float distance = dx * dx + dy * dy;
        if (game->tiles[(size_t)y * game->map_width + x] == NT_TILE_FLOOR &&
            distance < best_distance) {
            best_distance = distance; best_x = x; best_y = y;
        }
    }
    if (best_distance < HUGE_VALF) {
        entity->x = best_x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
        entity->y = best_y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
    }
}

static bool spawn_enemy_projectile(NtGame *game, float x, float y,
    float angle_degrees, float speed, float damage, float knockback,
    uint8_t projectile_kind)
{
    NtGameProjectile *p = NULL;
    NtHandle handle = nt_pool_alloc(&game->projectile_pool, (void **)&p);
    /* Enemy shots are critical: callers retry when the fixed pool is full. */
    if (handle.index == UINT16_MAX || !p) return false;
    memset(p, 0, sizeof(*p));
    /* Spawn projectile from weapon muzzle (8 px ahead along firing direction) when not a radial burst or TrapFire. */
    if (projectile_kind != 7u && projectile_kind != 18u && projectile_kind != 16u &&
        projectile_kind != 19u && projectile_kind != 22u && !projectile_wall_at(game,
            x + cosf(angle_degrees * NT_PI / 180.0f) * 8.0f,
            y - sinf(angle_degrees * NT_PI / 180.0f) * 8.0f, nt_bullet_mask_extents[0])) {
        p->x = x + cosf(angle_degrees * NT_PI / 180.0f) * 8.0f;
        p->y = y - sinf(angle_degrees * NT_PI / 180.0f) * 8.0f;
    } else {
        p->x = x; p->y = y;
    }
    p->vx = cosf(angle_degrees * NT_PI / 180.0f) * speed;
    p->vy = -sinf(angle_degrees * NT_PI / 180.0f) * speed;
    p->damage = damage; p->knockback = knockback;
    p->hostile = projectile_kind;
    p->source = game->acting_source;
    p->visual_kind = projectile_kind;
    p->ammo_type = projectile_kind;
    p->age_frames = 0u;
    if (projectile_kind == 7u || projectile_kind == 18u) {
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
    } else if (projectile_kind == 16u)
        p->lifetime_ticks = 18u; /* EnemyLaser short beam lifetime */
    else if (projectile_kind == 19u)
        p->lifetime_ticks = 90u; /* PopoNade/Create_0.gml:4 alarm[0] = 90 */
    else if (projectile_kind == 22u || projectile_kind == 27u || projectile_kind == 33u)
        p->lifetime_ticks = 28u; /* TrapFire/Create_0.gml:2 + Other_7: 7 frames / 0.25 = 28 ticks */
    else
        p->lifetime_ticks = 0u;
    ++game->hostile_shots;
    return true;
}

static bool queue_hostile_projectile(NtGame *game, float x, float y,
    float angle, float speed, float damage, uint8_t kind)
{
    size_t tail;
    if (!game || game->pending_hostile_projectile_count >=
        NT_GAME_PENDING_PROJECTILE_CAPACITY) return false;
    tail = (game->pending_hostile_projectile_head +
        game->pending_hostile_projectile_count) % NT_GAME_PENDING_PROJECTILE_CAPACITY;
    /* Euphoria (scr_projectile_create.gml:30): hostile projectiles 20% slower! */
    if (nt_game_has_mutation(game, NT_MUT_EUPHORIA)) speed *= 0.8f;
    game->pending_hostile_projectiles[tail] = (NtGamePendingProjectile){
        x, y, angle, speed, damage, kind, game->acting_source};
    ++game->pending_hostile_projectile_count;
    return true;
}

static void service_hostile_projectiles(NtGame *game)
{
    while (game && game->pending_hostile_projectile_count &&
        game->projectile_pool.live < NT_GAME_PROJECTILE_CAPACITY) {
        const NtGamePendingProjectile shot =
            game->pending_hostile_projectiles[game->pending_hostile_projectile_head];
        game->acting_source = shot.source;
        if (!spawn_enemy_projectile(game, shot.x, shot.y, shot.angle,
            shot.speed, shot.damage, 0.0f, shot.kind)) break;
        game->pending_hostile_projectile_head =
            (game->pending_hostile_projectile_head + 1u) % NT_GAME_PENDING_PROJECTILE_CAPACITY;
        --game->pending_hostile_projectile_count;
    }
}

static float angle_to_player(const NtEntity *entity, const NtEntity *player)
{
    return atan2f(-(player->y - entity->y), player->x - entity->x) *
        180.0f / NT_PI;
}

static bool is_idpd_enemy(const char *name)
{
    return name && (strcmp(name, "Grunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "Shielder") == 0 || strcmp(name, "EliteGrunt") == 0 ||
        strcmp(name, "EliteInspector") == 0 || strcmp(name, "EliteShielder") == 0 ||
        strcmp(name, "PopoFreak") == 0);
}

static bool is_idpd_projectile(uint8_t hostile)
{
    return hostile == 9u || hostile == 10u || hostile == 11u ||
        hostile == 18u || hostile == 19u || hostile == 23u;
}

static void spawn_player_fx(NtGame *game, NtPlayerFxKind kind, bool follow_player,
    float x, float y, uint8_t max_frames)
{
    size_t i, slot = NT_GAME_PLAYER_FX_CAPACITY;
    if (!game || kind == NT_PFX_NONE || max_frames == 0u) return;
    for (i = 0; i < NT_GAME_PLAYER_FX_CAPACITY; ++i) {
        if (game->player_fx[i].kind == NT_PFX_NONE) { slot = i; break; }
    }
    if (slot == NT_GAME_PLAYER_FX_CAPACITY) slot = 0u;
    game->player_fx[slot].kind = (uint8_t)kind;
    game->player_fx[slot].follow_player = follow_player ? 1u : 0u;
    game->player_fx[slot].x = x;
    game->player_fx[slot].y = y;
    game->player_fx[slot].frame = 0.0f;
    game->player_fx[slot].max_frames = max_frames;
}

static void clear_walls_radius(NtGame *game, float x, float y, float radius, bool leave_scorch)
{
    int tx, ty, cx, cy;
    int min_b, max_bx, max_by;
    bool broke = false;
    if (!game || game->debug_map_active == 1u || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, x, y, radius, leave_scorch);
    }
    min_b = game->debug_map_active == 2u ? 2 : 1;
    max_bx = (int)game->map_width - min_b;
    max_by = (int)game->map_height - min_b;
    cx = (int)floorf(x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(y / NT_GAME_TILE_SIZE);
    for (ty = cy - 1; ty <= cy + 1; ++ty) {
        for (tx = cx - 1; tx <= cx + 1; ++tx) {
            size_t idx;
            if (tx < min_b || ty < min_b || tx >= max_bx || ty >= max_by) continue;
            idx = (size_t)ty * game->map_width + (size_t)tx;
            if (game->terrain_storage[idx] == NT_TILE_WALL) {
                const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                if (hypotf(wx - x, wy - y) <= radius) {
                    game->terrain_storage[idx] = NT_TILE_FLOOR;
                    if (game->debug_map_active == 2u) game->debug_tiles[idx] = NT_TILE_FLOOR;
                    broke = true;
                }
            }
        }
    }
    if (broke) emit_wall_break(game);
}

/* PortalClear (sprPortalClear 64x64, origin 32,32, bbox 0..63; half = 32 * image_xscale): Collision_Wall calls
   scrWallDestroy on every wall the box touches: tiles floor((x-half)/32) .. floor((x+half-1)/32) on each axis. */
static void clear_walls_box(NtGame *game, float x, float y, float half)
{
    int tx, ty;
    const int x0 = (int)floorf((x - half) / NT_GAME_TILE_SIZE), x1 = (int)floorf((x + half - 1.0f) / NT_GAME_TILE_SIZE);
    const int y0 = (int)floorf((y - half) / NT_GAME_TILE_SIZE), y1 = (int)floorf((y + half - 1.0f) / NT_GAME_TILE_SIZE);
    int min_b, max_bx, max_by;
    bool broke = false;
    if (!game || game->debug_map_active == 1u || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) game->world_on_wall_destroy(game->world_cb_user, x, y, half, false);
    min_b = game->debug_map_active == 2u ? 2 : 1;
    max_bx = (int)game->map_width - min_b;
    max_by = (int)game->map_height - min_b;
    for (ty = y0; ty <= y1; ++ty) {
        for (tx = x0; tx <= x1; ++tx) {
            size_t idx;
            if (tx < min_b || ty < min_b || tx >= max_bx || ty >= max_by) continue;
            idx = (size_t)ty * game->map_width + (size_t)tx;
            if (game->terrain_storage[idx] == NT_TILE_WALL) {
                game->terrain_storage[idx] = NT_TILE_FLOOR;
                if (game->debug_map_active == 2u) game->debug_tiles[idx] = NT_TILE_FLOOR;
                broke = true;
            }
        }
    }
    if (broke) emit_wall_break(game);
}

/* Objects whose Draw event adds sprPlayerBubble underwater. */
static bool has_player_bubble(const char *name)
{
    static const char *const names[] = { "Bandit", "Grunt", "EliteGrunt", "Inspector",
        "EliteInspector", "Shielder", "EliteShielder", "Mimic", "WepMimic", "PopoFreak" };
    size_t i;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (strcmp(name, names[i]) == 0) return true;
    return false;
}

/* An Assassin still playing dead (MeleeFake / JungleAssassinHide). */
static bool is_fake_corpse(const NtGameEnemy *enemy)
{
    return enemy->rage == 2u && enemy->source &&
        (strcmp(enemy->source->name, "MeleeBandit") == 0 ||
         strcmp(enemy->source->name, "JungleAssassin") == 0);
}

static void update_enemy_animation(NtGameEnemy *enemy, const NtEntity *entity)
{
    const float speed = sqrtf(entity->vx * entity->vx + entity->vy * entity->vy);
    const char *name = enemy->source ? enemy->source->name : "";
    const bool has_gun = strcmp(name, "Bandit") == 0 || strcmp(name, "Sniper") == 0 ||
        strcmp(name, "Gator") == 0 || strcmp(name, "BuffGator") == 0 ||
        strcmp(name, "Raven") == 0 || strcmp(name, "Grunt") == 0 ||
        strcmp(name, "EliteGrunt") == 0 || strcmp(name, "Inspector") == 0 ||
        strcmp(name, "Shielder") == 0 || strcmp(name, "EliteShielder") == 0 ||
        strcmp(name, "JungleBandit") == 0 || strcmp(name, "Molefish") == 0 ||
        strcmp(name, "Molesarge") == 0 || strcmp(name, "Necromancer") == 0 ||
        strcmp(name, "PopoFreak") == 0;
    if (!has_gun) {
        if (entity->vx > 0.0f) enemy->facing = 1;
        else if (entity->vx < 0.0f) enemy->facing = -1;
    }
    if (enemy->animation_state == NT_GAME_STATE_HURT) {
        enemy->image_index += 0.4f; /* objects/enemy/Create_0.gml:3 */
        if (enemy->image_index > 2.0f) {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
        }
        return;
    }
    if ((strcmp(name, "MeleeBandit") == 0 || strcmp(name, "JungleAssassin") == 0) &&
        enemy->rage == 2u) {
        enemy->animation_state = NT_GAME_STATE_TELL; /* sprMeleeFake / sprJungleAssassinHide */
        enemy->image_index = 0.0f;
        return;
    }
    if (strcmp(name, "DogGuardian") == 0 && enemy->rage == 2u) {
        enemy->animation_state = NT_GAME_STATE_TELL; /* sprDogGuardianJumpUp */
        enemy->image_index += 0.4f;
        return;
    }
    if (strcmp(name, "Turret") == 0) {
        if (enemy->rage == 2u) {
            /* BecomeTurret: underground, invisible until player enters range. */
            enemy->image_index = 0.0f;
            return;
        }
        if (enemy->rage == 1u) {
            /* Turret/Create_0.gml:5 + Other_7.gml:1: sprTurretAppear (11 frames) -> sprTurretIdle. */
            enemy->animation_state = NT_GAME_STATE_TELL;
            enemy->image_index += 0.4f;
            if (enemy->image_index >= 11.0f) {
                enemy->rage = 0u;
                enemy->animation_state = NT_GAME_STATE_IDLE;
                enemy->image_index = 0.0f;
            }
            return;
        }
    }
    if (strcmp(name, "MaggotSpawn") == 0 && enemy->animation_state == NT_GAME_STATE_TELL) {
        /* MaggotSpawn/Other_10.gml:9-13: sprMSpawnChrg (4 frames @ 0.4/tick). */
        enemy->image_index += 0.4f;
        if (enemy->image_index >= 4.0f) {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
        }
        return;
    }
    if (strcmp(name, "Mimic") == 0 || strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0) {
        /* Mimic/Step_0.gml: disguised (rage==0) shows chest idle + periodic tell chomp;
           once awake (rage>0), ALWAYS plays animated walk/attack (never reverts to closed chest)! */
        if (enemy->rage > 0u) {
            enemy->animation_state = NT_GAME_STATE_WALK;
            enemy->image_index += 0.4f;
        } else if (enemy->fire_ticks > 0u) {
            enemy->animation_state = NT_GAME_STATE_TELL;
            enemy->image_index += 0.4f;
        } else {
            enemy->animation_state = NT_GAME_STATE_IDLE;
            enemy->image_index = 0.0f;
        }
        return;
    }
    if (enemy->fire_ticks) {
        const bool is_tell = strcmp(name, "Mimic") == 0 ||
            strcmp(name, "WepMimic") == 0 || strcmp(name, "SuperMimic") == 0 ||
            ((strcmp(name, "ExploGuardian") == 0 || strcmp(name, "Guardian") == 0 ||
              strcmp(name, "CrownGuardian") == 0) && enemy->rage >= 1u);
        enemy->animation_state = is_tell ? NT_GAME_STATE_TELL : NT_GAME_STATE_FIRE;
    }
    else enemy->animation_state = speed > 0.05f ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE;
    enemy->image_index += 0.4f; /* objects/enemy/Create_0.gml:3 */
}

static void update_player_animation(NtGame *game, const NtEntity *player)
{
    const float speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
    if (player->hp <= 0) {
        game->player_animation_state = NT_GAME_STATE_DEAD;
        return;
    }
    if (game->player_animation_state == NT_GAME_STATE_HURT) {
        game->player_image_index += 0.4f; /* Player/Create_0.gml:131 */
        if (game->player_image_index > 2.0f) { /* Player/Step_0.gml:199-202 */
            game->player_animation_state = NT_GAME_STATE_IDLE;
            game->player_image_index = 0.0f;
        }
        return;
    }
    game->player_animation_state = speed > 0.05f
        ? NT_GAME_STATE_WALK : NT_GAME_STATE_IDLE;
    game->player_image_index += 0.4f; /* Player/Create_0.gml:131 */
}

static void update_corpses(NtGame *game)
{
    size_t i;
    for (i = 0; i < NT_GAME_CORPSE_CAPACITY; ++i) {
        NtGameCorpse *corpse = &game->corpse_storage[i];
        float speed;
        if (!corpse->active) continue;
        speed = hypotf(corpse->vx, corpse->vy);
        if (speed > 0.0f) {
            float nx = corpse->x + corpse->vx, ny = corpse->y + corpse->vy;
            /* Adapted CorpseActive/Collision_Wall bounce against tile wall masks. */
            if (blocked(game, nx, corpse->y)) corpse->vx = -corpse->vx;
            else corpse->x = nx;
            if (blocked(game, corpse->x, ny)) corpse->vy = -corpse->vy;
            else corpse->y = ny;
            /* Impact Wrists (CorpseActive/Collision_hitme.gml:4): flying corpses damage enemies! */
            if (speed >= 3.0f && nt_game_has_mutation(game, NT_MUT_IMPACT_WRISTS)) {
                size_t ei;
                for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                    NtGameEnemy *en = &game->enemy_storage[ei];
                    NtEntity *te;
                    if (!game->enemy_used[ei] || !en->active || en->dead) continue;
                    te = nt_entity_get(&game->entities, en->entity);
                    if (te && te->state == NT_ENTITY_ALIVE && hypotf(te->x - corpse->x, te->y - corpse->y) <= 14.0f) {
                        (void)nt_game_damage_enemy(game, en->entity, 4.0f, 4.0f, atan2f(-corpse->vy, corpse->vx) * 180.0f / NT_PI);
                        spawn_player_fx(game, NT_PFX_IMPACT_WRISTS, false, te->x, te->y, 5u);
                    }
                }
            }
            speed = hypotf(corpse->vx, corpse->vy);
            if (speed <= 0.4f) corpse->vx = corpse->vy = 0.0f;
            else {
                corpse->vx *= (speed - 0.4f) / speed; /* Corpse/Create_0.gml:4 */
                corpse->vy *= (speed - 0.4f) / speed;
            }
        }
        if (corpse->animation_done) continue;
        if (corpse->still) {
            /* ScrapBossCorpse: image_speed 0, one piece per corpse. */
        } else if (!corpse->frame_count) {
            corpse->animation_done = 1u; /* TODO(source): dead frame metadata missing. */
        } else {
            corpse->image_index += 0.4f; /* objects/Corpse/Create_0.gml:4 */
            if (corpse->image_index >= (float)corpse->frame_count) {
                corpse->image_index = (float)(corpse->frame_count - 1u);
                corpse->animation_done = 1u; /* objects/Corpse/Other_7.gml:1-3 */
            }
        }
        if (!game->debug_map_active && corpse->animation_done &&
            /* Horror Ultra B: Anomaly (GameCont/Step_0.gml:81): portal opens early when <= 3 enemies remain! */
        (nt_game_logical_enemies(game) == 0u ||
         (team_ultra(game, NT_RACE_HORROR, 2u) && nt_game_logical_enemies(game) <= 3u))) {
            /* Corpse/Other_7.gml arms alarm[0]=30 on the final corpse. */
            game->portal_candidate_x = corpse->x;
            game->portal_candidate_y = corpse->y;
            game->portal_candidate_delay = 30u;
            game->portal_candidate_corpse_index = (uint8_t)i;
            game->portal_candidate_valid = true;
        }
    }
}

/* GroundFlame/Create_0.gml: visual only (no collision in the GML), 300..420 ticks. */
static void spawn_ground_flames(NtGame *game, float x, float y, unsigned count)
{
    unsigned i;
    for (i = 0; i < count; ++i) {
        NtGameShell *flame = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!flame) return;
        memset(flame, 0, sizeof(*flame));
        flame->x = x + rng_range(&game->rng, -16.0f, 16.0f);
        flame->y = y + rng_range(&game->rng, -16.0f, 16.0f);
        flame->life_frames = (uint16_t)(300.0f + rng_range(&game->rng, 0.0f, 120.0f));
        flame->bullet_hit = 36u;
    }
}

/* Player/Step_0.gml:755-762: Y.V's horn shakes the screen (5) and plays sndVenuz, or sndOasisHorn underwater. */
void nt_game_yv_horn(NtGame *game)
{
    if (!game || game->player_race_id != NT_RACE_VENUZ || game->game_over) return;
    nt_game_add_screenshake(game, 5.0f);
    emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisHorn : NT_SND_sndVenuz, NT_SFX_PLAY);
}

/* GML motion_add on the player: speed vector += amount along degrees (y grows downwards). */
void nt_game_player_motion_add(NtGame *game, float degrees, float amount)
{
    NtEntity *pl;
    if (!game) return;
    pl = nt_entity_get(&game->entities, game->player);
    if (!pl) return;
    pl->vx += cosf(degrees * NT_PI / 180.0f) * amount;
    pl->vy -= sinf(degrees * NT_PI / 180.0f) * amount;
}

/* Player/Collision_prop.gml: standing in a prop pushes the player 1 away from it each tick. */
void nt_game_push_player_from_props(NtGame *game, const float centres[][2], size_t count)
{
    const NtEntity *pl;
    size_t i;
    if (!game || !centres) return;
    pl = nt_entity_get_const(&game->entities, game->player);
    if (!pl || pl->state != NT_ENTITY_ALIVE) return;
    for (i = 0u; i < count; ++i) {
        const float px = centres[i][0] + rng_range(&game->rng, -1.0f, 1.0f);
        const float py = centres[i][1] + rng_range(&game->rng, -1.0f, 1.0f);
        nt_game_player_motion_add(game, atan2f(-(pl->y - py), pl->x - px) * 180.0f / NT_PI, 1.0f);
    }
}

/* SmallGenerator/Destroy_0.gml:10: 6 GroundFlame at x + random(64) - 32, y + random(64) - 32. */
void nt_game_spawn_generator_flames(NtGame *game, float x, float y)
{
    unsigned i;
    if (!game) return;
    for (i = 0u; i < 6u; ++i) {
        NtGameShell *flame = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!flame) return;
        memset(flame, 0, sizeof(*flame));
        flame->x = x + rng_range(&game->rng, -32.0f, 32.0f);
        flame->y = y + rng_range(&game->rng, -32.0f, 32.0f);
        flame->life_frames = (uint16_t)(300.0f + rng_range(&game->rng, 0.0f, 120.0f));
        flame->bullet_hit = 36u;
    }
}

/* --- Revision 1 (2026-12-20): enemy AI transcribed from the per-object GML. ---
   Alarm values are GML ticks; "walk" drives the Other_10 acceleration. */

static void ai_motion_add(NtEntity *entity, float degrees, float amount)
{
    entity->vx += cosf(degrees * NT_PI / 180.0f) * amount;
    entity->vy -= sinf(degrees * NT_PI / 180.0f) * amount;
}

static void ai_set_motion(NtEntity *entity, float degrees, float speed)
{
    entity->vx = cosf(degrees * NT_PI / 180.0f) * speed;
    entity->vy = -sinf(degrees * NT_PI / 180.0f) * speed;
}

static uint16_t ai_ticks(NtGame *game, float base, float spread)
{
    return (uint16_t)(base + rng_range(&game->rng, 0.0f, spread));
}

/* The rest of this unit, by domain. */
#include "gameplay/enemy_ai.inc"
#include "gameplay/enemy_attacks.inc"
#include "gameplay/enemy_minds.inc"
#include "gameplay/enemy_update.inc"
#include "gameplay/enemy_death.inc"
#include "gameplay/player.inc"
#include "gameplay/projectiles.inc"
#include "gameplay/population.inc"
#include "gameplay/pickups.inc"
#include "gameplay/progression.inc"
#include "gameplay/weapons.inc"
#include "gameplay/setup_bosses.inc"
#include "gameplay/boss_common.inc"
#include "gameplay/boss_bandit_bigdog.inc"
#include "gameplay/boss_lilhunter_frog.inc"
#include "gameplay/boss_crystal_techno.inc"
#include "gameplay/boss_throne.inc"
#include "gameplay/boss_late.inc"
#include "gameplay/secrets_debug.inc"
#include "gameplay/step.inc"
#include "gameplay/coop.inc"
#include "gameplay/draw_emit.inc"
#include "gameplay/interactions.inc"
#include "gameplay/crowns_death.inc"
#include "gameplay/win_revive_step.inc"
#include "gameplay/resync.inc"
