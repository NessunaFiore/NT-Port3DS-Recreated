#ifndef NT_WORLD_PROPS_H
#define NT_WORLD_PROPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nt_pool.h"
#include "nt_prop_data.h"
#include "nt_world_tiles.h"

/*
 * Static-memory world decoration & destructible props manager (Hito 5, Etapa D).
 * - Destructible/static props live in NtPool (no heap allocation).
 * - Ephemeral destruction debris lives in NtRing (no heap allocation).
 * - Floor Detail, corridor Bones/Decals, and TopDecal/TopPot live in fixed static arrays.
 */

enum {
    NT_WORLD_PROP_CAPACITY = 96,
    NT_WORLD_DEBRIS_CAPACITY = 128,
    NT_WORLD_SCORCH_CAPACITY = 64,
    NT_WORLD_DETAIL_CAPACITY = 160,
    NT_WORLD_BONES_CAPACITY = 128,
    NT_WORLD_TOPDECAL_CAPACITY = 96,
    NT_WORLD_LIGHTBEAM_CAPACITY = 24
};

typedef struct NtWorldProp {
    const NtPropDef *def;
    float x, y;
    int32_t hp;
    int8_t xscale; /* +1 or -1 (prop/Create_0.gml: image_xscale = choose(1,-1)) */
    uint8_t hurt_timer;
    uint8_t trap_side;   /* Trap/Create_0.gml:2 (0=Up/Down, 1=Left/Right) */
    uint8_t trap_fire;   /* Trap/Alarm_0.gml:4 (45 ticks active flame) */
    uint8_t trap_alarm;  /* Trap/Alarm_0.gml:3 (90 ticks between flips) */
    bool dead;
    float anim_index;
} NtWorldProp;

typedef struct NtWorldDebris {
    float x, y;
    float vx, vy;
    uint8_t kind; /* 0=dust, 1=soda, 2=money, 3=leaf, 4=rock */
    uint8_t life;
} NtWorldDebris;

typedef struct NtWorldDecal {
    float x, y;
    uint8_t frame;
    int8_t xscale;
} NtWorldDecal;

typedef struct NtWorldProps {
    NtPool prop_pool;
    NtWorldProp prop_storage[NT_WORLD_PROP_CAPACITY];
    uint16_t prop_generations[NT_WORLD_PROP_CAPACITY];
    uint8_t prop_used[NT_WORLD_PROP_CAPACITY];

    NtRing debris_ring;
    NtWorldDebris debris_storage[NT_WORLD_DEBRIS_CAPACITY];

    NtRing scorch_ring;
    NtWorldDecal scorch_storage[NT_WORLD_SCORCH_CAPACITY];

    NtWorldDecal details[NT_WORLD_DETAIL_CAPACITY];
    uint16_t detail_count;

    NtWorldDecal bones[NT_WORLD_BONES_CAPACITY];
    uint16_t bones_count;

    NtWorldDecal top_decals[NT_WORLD_TOPDECAL_CAPACITY];
    uint16_t top_decal_count;

    /* objects/LightBeam (Oasis): drawn additively, fading with distance from the view centre. */
    NtWorldDecal light_beams[NT_WORLD_LIGHTBEAM_CAPACITY];
    uint16_t light_beam_count;

    bool has_carpet;
    bool throne_generators_active;
    /* Set around damage from an attack that stays alive (slash, explosion, bolt): scr_can_hit
       then skips a prop hurt in the last 6 ticks. */
    bool respect_inframes;
    bool hostile_source; /* team_enemy attacker: scr_can_hit fails on team-1 props (BigGenerator) */
    float carpet_x, carpet_y;
} NtWorldProps;

typedef struct NtPropHitResult {
    bool hit;
    bool destroyed;
    NtPropDestroyEffect fx;
    uint16_t raddrop;
    float x, y;
} NtPropHitResult;

void nt_world_props_init(NtWorldProps *wp);

/*
 * Populates Detail (scrPopulate.gml:26-30), Bones/corridor decals (scrPopulate.gml:38-177),
 * TopPot/TopDecal* and destructible props (scrPopProps.gml:34-136) for the given area.
 */
void nt_world_props_populate(NtWorldProps *wp, const NtWorldTiles *wt,
    const uint8_t *tiles_32, uint16_t width, uint16_t height,
    float start_x, float start_y,
    int16_t area_id, uint8_t subarea, uint8_t max_subarea, uint32_t seed);

/* Steps animations (0.4/tick) and NtRing ephemeral debris physics. */
void nt_world_props_step(NtWorldProps *wp);

/*
 * Tests a point/radius impact (bullet, slash, explosion) against live destructible props.
 * Deals damage, sets hurt_timer, transitions to dead corpse, and emits NtRing debris.
 */
NtPropHitResult nt_world_props_damage_box(NtWorldProps *wp,
    float x, float y, float half, uint32_t seed);
NtPropHitResult nt_world_props_damage_circle(NtWorldProps *wp,
    float x, float y, float radius, int32_t damage, uint32_t seed);

/* Centres of the live destructible props a beam (segment widened by radius) passes through, nearest the start first.
   Laser/Collision_hitme, Lightning/Collision_hitme: a beam hurts every hitme it touches, props included. */
size_t nt_world_props_beam_targets(const NtWorldProps *wp, float x0, float y0, float x1, float y1,
    float radius, float out[][2], size_t max);

/* Centres of the live props whose mask overlaps the box (Player/Collision_prop.gml pushes away from them). */
size_t nt_world_props_touching_box(const NtWorldProps *wp, float l, float t, float r, float b,
    float out[][2], size_t max);

/* Returns true if a live solid non-destructible/large prop blocks (x, y, radius). */
bool nt_world_props_blocks_circle(const NtWorldProps *wp,
    float x, float y, float radius);

/*
 * Called when terrain is destroyed (Etapa E): emits rock Debris (sprDebris<area>)
 * into NtRing, clears Bones/TopDecals overlapping the destroyed area
 * (Bones/Collision_FloorExplo.gml, TopPot/Collision_FloorExplo.gml), and records
 * a Scorch decal (sprScorchmark) ONLY when leave_scorch is true
 * (Explosion/Create_0.gml:35-37; scrWallDestroy.gml:9 does NOT create Scorch).
 */
void nt_world_props_on_terrain_destroyed(NtWorldProps *wp,
    float x, float y, float radius, uint32_t seed, bool leave_scorch);

/* Removes any spawned props within radius of (x, y) (e.g. to prevent overlapping chests). */
void nt_world_props_clear_near(NtWorldProps *wp, float x, float y, float radius);
/* The prop called name, created at (x, y) if the level lost it or never fit it. */
NtWorldProp *nt_world_props_require(NtWorldProps *wp, const char *name, float x, float y);

/* Removes TopPot/TopDecal within radius of PortalClear (GenCont/Destroy_0.gml:105-110, <= 20px). */
void nt_world_props_clear_top_decals_near(NtWorldProps *wp, float x, float y, float radius);

/* Populates ONLY destructible props for area_id in a spaced row/grid for Debug Map Props mode. */
unsigned nt_world_props_populate_debug_area(NtWorldProps *wp,
    int16_t area_id, float origin_x, float origin_y, float max_row_width);

/*
 * Exact 1:1 GML fixed structures (Palace 7-3, Y.V.'s Crib 107, Crown Vault 100):
 * - Palace 7-3: Carpet (start_x, start_y-1430), ThroneStatue pairs, 4 BigGeneratorInactive
 * - Crib 107: VenuzCarpet, VenuzCouch, VenuzTV, 2 MoneyPile, multiple CarVenusFixed
 * - Vault 100: CrownPed altar, 2 VaultStatue, ProtoChest
 */
void nt_world_props_populate_fixed_structures(NtWorldProps *wp,
    int16_t area_id, uint8_t subarea, uint8_t max_subarea,
    float start_x, float start_y,
    uint16_t struct_x0, uint16_t struct_y0,
    uint16_t struct_x1, uint16_t struct_y1, uint32_t seed);

/*
 * Vault (100): places the 2 VaultStatue instances at their exact 128px carved 5x5 rooms
 * (CrownPickup/Create_0.gml:41-50, VaultStatue/Create_0.gml:18-51).
 * Labs (6): spawns Server (90%) / Terminal (10%) on NT_CANDIDATE_SERVER corner cells
 * marked by scrMakeFloor.gml:297-302.
 */
/* A burst of the area's Debris. */
void nt_world_props_burst(NtWorldProps *wp, float x, float y, unsigned count, uint32_t seed);
void nt_world_props_populate_vault_statues(NtWorldProps *wp,
    const uint16_t *sx, const uint16_t *sy, uint8_t count, float altar_x);
void nt_world_props_populate_labs_servers(NtWorldProps *wp,
    const uint8_t *candidate_flags, uint16_t width, uint16_t height,
    float start_x, float start_y, uint32_t seed);

/* Melting Corpse Explosion: pops all destroyed props leaving a dead sprite inside [cx+-hw, cy+-hh]. */
unsigned nt_world_props_explode_dead_in_rect(NtWorldProps *wp,
    float cx, float cy, float hw, float hh,
    void (*on_explode)(void *user, float x, float y), void *user);

#endif
