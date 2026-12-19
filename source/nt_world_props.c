#include "nt_world_props.h"
#include "nt_levelgen.h"
#include "nt_rng.h"
#include <math.h>
#include <string.h>

void nt_world_props_init(NtWorldProps *wp) {
    if (!wp) return;
    memset(wp, 0, sizeof(*wp));
    (void)nt_pool_init(&wp->prop_pool, wp->prop_storage,
        wp->prop_generations, wp->prop_used,
        NT_WORLD_PROP_CAPACITY, sizeof(NtWorldProp));
    (void)nt_ring_init(&wp->debris_ring, wp->debris_storage,
        NT_WORLD_DEBRIS_CAPACITY, sizeof(NtWorldDebris));
    (void)nt_ring_init(&wp->scorch_ring, wp->scorch_storage,
        NT_WORLD_SCORCH_CAPACITY, sizeof(NtWorldDecal));
}

static bool area_has_detail(int16_t area_id) {
    return (area_id >= 0 && area_id <= 6) ||
        area_id == 101 || area_id == 102 || area_id == 104;
}

static uint32_t area_bones_denom(int16_t area_id, bool *bottom_only) {
    /* scrPopulate.gml:38-177 */
    if (bottom_only) *bottom_only = false;
    switch (area_id) {
        case 0:   return 1u;  /* sprNightBones 100% */
        case 1:   return 1u;  /* sprBones 100% */
        case 2:   if (bottom_only) *bottom_only = true; return 10u; /* sprSewerDecal */
        case 3:   return 7u;  /* sprScrapDecal */
        case 4:   return 9u;  /* sprCaveDecal */
        case 5:   return 7u;  /* sprIceDecal */
        case 101: return 9u;  /* sprCoral */
        case 104: return 9u;  /* sprInvCaveDecal */
        case 105: if (bottom_only) *bottom_only = true; return 10u; /* sprJungleDecal */
        default:  return 0u;
    }
}

static bool tile_has_sub_wall(const NtWorldTiles *wt, uint16_t cx, uint16_t cy) {
    int dx, dy;
    if (!wt || !wt->sub_kind) return false;
    for (dy = 0; dy < 2; ++dy) {
        for (dx = 0; dx < 2; ++dx) {
            if (nt_world_sub_is_wall(wt, (int)cx * 2 + dx, (int)cy * 2 + dy)) {
                return true;
            }
        }
    }
    return false;
}

static bool prop_overlaps_existing(const NtWorldProps *wp, float x, float y, float min_dist) {
    size_t i;
    if (!wp || min_dist <= 0.0f) return false;
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        if (!wp->prop_used[i] || !wp->prop_storage[i].def) continue;
        if (hypotf(wp->prop_storage[i].x - x, wp->prop_storage[i].y - y) < min_dist) {
            return true;
        }
    }
    return false;
}

static bool spawn_prop(NtWorldProps *wp, const char *name, float x, float y, NtRng *rng) {
    const NtPropDef *def = nt_prop_def_find(name);
    void *slot = NULL;
    NtWorldProp *p;
    if (!wp || !def) return false;
    if (prop_overlaps_existing(wp, x, y, 24.0f)) return false;
    (void)nt_pool_alloc(&wp->prop_pool, &slot);
    p = (NtWorldProp *)slot;
    if (!p) return false;
    p->def = def;
    p->x = x;
    p->y = y;
    p->hp = def->max_hp;
    p->xscale = (nt_rng_bounded(rng, 2u) == 0u) ? 1 : -1;
    p->hurt_timer = 0u;
    p->dead = false;
    p->anim_index = 0.0f;
    return true;
}

static void add_top_decal(NtWorldProps *wp, const NtWorldTiles *wt,
    float floor_x, float floor_y, NtRng *rng) {
    /* Place on nearest Wall or TopSmall subcell around the floor cell (scrMoveTopPots.gml) */
    int bsx = (int)(floor_x / 16.0f);
    int bsy = (int)(floor_y / 16.0f);
    int dy, dx;
    if (!wp || !wt || wp->top_decal_count >= NT_WORLD_TOPDECAL_CAPACITY) return;
    for (dy = -2; dy <= 3; ++dy) {
        for (dx = -2; dx <= 3; ++dx) {
            int sx = bsx + dx;
            int sy = bsy + dy;
            size_t sidx;
            if (sx < 0 || sy < 0 || sx >= (int)wt->sub_width || sy >= (int)wt->sub_height) continue;
            sidx = (size_t)sy * (size_t)wt->sub_width + (size_t)sx;
            if (wt->sub_kind[sidx] == NT_SUB_TOP_SMALL) {
                NtWorldDecal *d = &wp->top_decals[wp->top_decal_count++];
                d->x = (float)(sx * 16);
                d->y = (float)(sy * 16 - 8);
                d->frame = (uint8_t)nt_rng_bounded(rng, 8u);
                d->xscale = 1;
                return;
            }
        }
    }
}

void nt_world_props_populate(NtWorldProps *wp, const NtWorldTiles *wt,
    const uint8_t *tiles_32, uint16_t width, uint16_t height,
    float start_x, float start_y,
    int16_t area_id, uint8_t subarea, uint8_t max_subarea, uint32_t seed) {
    NtRng rng;
    uint16_t cx, cy;
    bool bones_bottom_only = false;
    uint32_t bones_den = area_bones_denom(area_id, &bones_bottom_only);
    bool is_last = (subarea >= max_subarea);
    uint32_t prop_den = (area_id == 105) ? 2u : (area_id == 0 ? 7u : 10u);
    float farthest_dist = -1.0f;
    float farthest_x = 0.0f, farthest_y = 0.0f;
    float min_fx = 1e9f, max_fx = -1e9f, min_fy = 1e9f, max_fy = -1e9f;

    if (!wp || !wt || !tiles_32 || !width || !height) return;
    nt_world_props_init(wp);
    nt_rng_seed(&rng, seed ^ 0x50524F50u ^ ((uint32_t)(uint16_t)area_id << 8) ^ (uint32_t)subarea);

    for (cy = 0; cy < height; ++cy) {
        for (cx = 0; cx < width; ++cx) {
            size_t idx = (size_t)cy * (size_t)width + (size_t)cx;
            float fx, fy, dist;
            bool styleb;
            if (tiles_32[idx] != NT_TILE_FLOOR) continue;
            fx = (float)cx * 32.0f;
            fy = (float)cy * 32.0f;
            dist = hypotf((fx + 16.0f) - start_x, (fy + 16.0f) - start_y);
            styleb = (wt->floor_meta && (wt->floor_meta[idx] & NT_FLOOR_META_STYLEB_BIT) != 0u);

            if (dist > farthest_dist && !tile_has_sub_wall(wt, cx, cy)) {
                farthest_dist = dist;
                farthest_x = fx + 16.0f;
                farthest_y = fy + 16.0f;
            }
            if (fx < min_fx) min_fx = fx;
            if (fx + 32.0f > max_fx) max_fx = fx + 32.0f;
            if (fy < min_fy) min_fy = fy;
            if (fy + 32.0f > max_fy) max_fy = fy + 32.0f;

            /* 1. Floor Detail (scrPopulate.gml:26-30): random(6) < 1 */
            if (area_has_detail(area_id) && wp->detail_count < NT_WORLD_DETAIL_CAPACITY &&
                nt_rng_bounded(&rng, 6u) == 0u) {
                NtWorldDecal *d = &wp->details[wp->detail_count++];
                d->x = fx + (float)nt_rng_bounded(&rng, 32u);
                d->y = fy + (float)nt_rng_bounded(&rng, 32u);
                d->frame = (uint8_t)nt_rng_bounded(&rng, 8u);
                d->xscale = (nt_rng_bounded(&rng, 2u) == 0u) ? 1 : -1;
            }

            /* 2. Corridor Bones / Decals (scrPopulate.gml:38-177) */
            if (bones_den > 0u && cx > 0 && cx + 1 < width &&
                tiles_32[idx - 1u] != NT_TILE_FLOOR && tiles_32[idx + 1u] != NT_TILE_FLOOR &&
                nt_rng_bounded(&rng, bones_den) == 0u) {
                uint8_t f = (uint8_t)nt_rng_bounded(&rng, 8u);
                if (!bones_bottom_only && wp->bones_count + 2u <= NT_WORLD_BONES_CAPACITY) {
                    NtWorldDecal *dl = &wp->bones[wp->bones_count++];
                    NtWorldDecal *dr = &wp->bones[wp->bones_count++];
                    dl->x = fx; dl->y = fy; dl->frame = f; dl->xscale = 1;
                    dr->x = fx + 32.0f; dr->y = fy; dr->frame = f; dr->xscale = -1;
                }
                if (wp->bones_count + 2u <= NT_WORLD_BONES_CAPACITY) {
                    NtWorldDecal *dl = &wp->bones[wp->bones_count++];
                    NtWorldDecal *dr = &wp->bones[wp->bones_count++];
                    dl->x = fx; dl->y = fy + 16.0f; dl->frame = f; dl->xscale = 1;
                    dr->x = fx + 32.0f; dr->y = fy + 16.0f; dr->frame = f; dr->xscale = -1;
                }
            }

            /* 3. Destructible Props & TopDecals (scrPopProps.gml:34-136) */
            if (dist < 48.0f) continue; /* keep player spawn clear */
            if (tile_has_sub_wall(wt, cx, cy)) continue; /* never overlap small 16x16 interior walls */
            if (area_id == 107) continue; /* Crib has fixed props (Etapa F) */
            if (area_id == 7 && is_last) continue; /* Palace 7-3 has fixed props (Etapa F) */
            if (nt_rng_bounded(&rng, prop_den) != 0u) continue;

            {
                float px = fx + 16.0f;
                float py = fy + 16.0f;
                switch (area_id) {
                    case 0: { /* Campfire: NightCactus (3 variants) 2/4, NightBonePile 1/4, TopDecal 1/4 */
                        static const char *const nc[3] = { "NightCactus", "NightCactus2", "NightCactus3" };
                        uint32_t r = nt_rng_bounded(&rng, 4u);
                        if (r < 2u) (void)spawn_prop(wp, nc[nt_rng_bounded(&rng, 3u)], px, py, &rng);
                        else if (r == 2u) (void)spawn_prop(wp, "NightBonePile", px, py, &rng);
                        else add_top_decal(wp, wt, fx, fy, &rng);
                        break;
                    }
                    case 1: { /* Desert: BigSkull 1/60, BonePile (styleb 1/5), Cactus (6 variants) 3/4, TopDecal 1/4 */
                        static const char *const cac_a[3] = { "Cactus", "Cactus2", "Cactus3" };
                        static const char *const cac_b[3] = { "CactusB", "CactusB2", "CactusB3" };
                        if (nt_rng_bounded(&rng, 60u) == 0u) {
                            (void)spawn_prop(wp, "BigSkull", px, py, &rng);
                        } else if (styleb && nt_rng_bounded(&rng, 5u) == 0u) {
                            (void)spawn_prop(wp, "BonePile", px, py, &rng);
                        } else if (nt_rng_bounded(&rng, 4u) < 3u) {
                            const char *cname = styleb ?
                                cac_b[nt_rng_bounded(&rng, 3u)] :
                                cac_a[nt_rng_bounded(&rng, 3u)];
                            (void)spawn_prop(wp, cname, px, py, &rng);
                        } else {
                            add_top_decal(wp, wt, fx, fy, &rng);
                        }
                        break;
                    }
                    case 2: { /* Sewers (dist > 96): Pipe 4/7, TopDecal 1/7 (ToxicBarrel via combat) */
                        if (dist > 96.0f) {
                            uint32_t r = nt_rng_bounded(&rng, 5u);
                            if (r < 4u) (void)spawn_prop(wp, "Pipe", px, py, &rng);
                            else add_top_decal(wp, wt, fx, fy, &rng);
                        }
                        break;
                    }
                    case 3: { /* Scrapyards: Tires 3/7, Car 3/7, TopDecal 1/7 + Trap on open 16x16 wall (scrPopProps.gml:21-28) */
                        const bool open_floor = cx > 1 && cy > 1 && cx + 2 < width && cy + 2 < height &&
                            tiles_32[idx - 1u] == NT_TILE_FLOOR && tiles_32[idx + 1u] == NT_TILE_FLOOR &&
                            tiles_32[idx - width] == NT_TILE_FLOOR && tiles_32[idx + width] == NT_TILE_FLOOR;
                        if (open_floor && dist > 64.0f && nt_rng_bounded(&rng, 5u) == 0u) {
                            /* scrPopProps.gml:27: Trap sits at top-left (fx, fy) of its 16x16 Wall! */
                            if (spawn_prop(wp, "Trap", fx, fy, &rng)) {
                                size_t ti;
                                for (ti = NT_WORLD_PROP_CAPACITY; ti > 0u; --ti) {
                                    NtWorldProp *tp = &wp->prop_storage[ti - 1u];
                                    if (wp->prop_used[ti - 1u] && tp->def && strcmp(tp->def->name, "Trap") == 0 &&
                                        tp->trap_alarm == 0u) {
                                        tp->xscale = 1;
                                        tp->trap_side = (uint8_t)nt_rng_bounded(&rng, 2u);
                                        tp->trap_alarm = (uint8_t)(60u + nt_rng_bounded(&rng, 30u));
                                        tp->trap_fire = 0u;
                                        break;
                                    }
                                }
                            }
                        } else {
                            uint32_t r = nt_rng_bounded(&rng, 7u);
                            if (r < 3u) (void)spawn_prop(wp, "Tires", px, py, &rng);
                            else if (r < 6u) (void)spawn_prop(wp, "Car", px, py, &rng);
                            else add_top_decal(wp, wt, fx, fy, &rng);
                        }
                        break;
                    }
                    case 4: { /* Caves: BonePile (styleb 1/5), Crystal 2/4, Cocoon 1/4, TopDecal 1/4 */
                        if (styleb && nt_rng_bounded(&rng, 5u) == 0u) {
                            (void)spawn_prop(wp, "BonePile", px, py, &rng);
                        } else {
                            uint32_t r = nt_rng_bounded(&rng, 4u);
                            if (r < 2u) (void)spawn_prop(wp, "Crystal", px, py, &rng);
                            else if (r == 2u) (void)spawn_prop(wp, "Cocoon", px, py, &rng);
                            else add_top_decal(wp, wt, fx, fy, &rng);
                        }
                        break;
                    }
                    case 5: { /* City: SodaMachine/NewsStand (styleb, SodaMachine/Create_0.gml:4-13) 1/20, StreetLight/TopDecal 1/3, Hydrant/Icicle/FrozenCar (dist>128) */
                        if (nt_rng_bounded(&rng, 20u) == 0u) {
                            (void)spawn_prop(wp, styleb ? "NewsStand" : "SodaMachine", px, py, &rng);
                        } else if (nt_rng_bounded(&rng, 3u) == 0u) {
                            if (nt_rng_bounded(&rng, 2u) == 0u)
                                (void)spawn_prop(wp, "StreetLight", px, py, &rng);
                            else
                                add_top_decal(wp, wt, fx, fy, &rng);
                        } else if (dist > 128.0f) {
                            if (nt_rng_bounded(&rng, 2u) == 0u)
                                (void)spawn_prop(wp, styleb ? "Icicle" : "Hydrant", px, py, &rng); /* Hydrant/Create_0.gml:4-12 */
                            else
                                (void)spawn_prop(wp, "FrozenCar", px, py, &rng);
                        }
                        break;
                    }
                    case 6: { /* Labs: scrPopProps.gml:105-107 random(4)<1 -> 4/5 Tube, 1/5 MutantTube (Servers come from scrMakeFloor.gml:297-302) */
                        if (nt_rng_bounded(&rng, 4u) == 0u) {
                            if (nt_rng_bounded(&rng, 5u) == 0u)
                                (void)spawn_prop(wp, "MutantTube", px, py, &rng);
                            else
                                (void)spawn_prop(wp, "Tube", px, py, &rng);
                        }
                        break;
                    }
                    case 7: { /* Palace (!is_last): Pillar 1/3, SmallGenerator 1/3, TopDecal 1/3 */
                        uint32_t r = nt_rng_bounded(&rng, 3u);
                        if (r == 0u) (void)spawn_prop(wp, "Pillar", px, py, &rng);
                        else if (r == 1u) (void)spawn_prop(wp, "SmallGenerator", px, py, &rng);
                        else add_top_decal(wp, wt, fx, fy, &rng);
                        break;
                    }
                    case 100: /* Vault: Torch */
                        (void)spawn_prop(wp, "Torch", px, py, &rng);
                        break;
                    case 101: { /* Oasis: Anchor 1/40, WaterPlant / Coral / OasisBarrel */
                        if (nt_rng_bounded(&rng, 40u) == 0u) {
                            (void)spawn_prop(wp, "Anchor", px, py, &rng);
                        } else if (dist > 96.0f) {
                            uint32_t r = nt_rng_bounded(&rng, 4u);
                            if (r < 2u)
                                (void)spawn_prop(wp, "WaterPlant", px, py, &rng);
                            else if (r == 2u)
                                (void)spawn_prop(wp, "Coral", px, py, &rng);
                            else
                                (void)spawn_prop(wp, "OasisBarrel", px, py, &rng);
                        }
                        break;
                    }
                    case 102: { /* Pizza Sewers: PizzaBox 2/3, TopDecal 1/3 */
                        if (nt_rng_bounded(&rng, 3u) < 2u)
                            (void)spawn_prop(wp, "PizzaBox", px, py, &rng);
                        else
                            add_top_decal(wp, wt, fx, fy, &rng);
                        break;
                    }
                    case 103: { /* Mansion (dist > 64): MoneyPile 4/5, YVStatue 1/5 */
                        if (dist > 64.0f) {
                            if (nt_rng_bounded(&rng, 5u) < 4u)
                                (void)spawn_prop(wp, "MoneyPile", px, py, &rng);
                            else
                                (void)spawn_prop(wp, "YVStatue", px, py, &rng);
                        }
                        break;
                    }
                    case 104: { /* Cursed Caves: BonePile (styleb 1/5) else TopDecal */
                        if (styleb && nt_rng_bounded(&rng, 5u) == 0u)
                            (void)spawn_prop(wp, "BonePile", px, py, &rng);
                        else
                            add_top_decal(wp, wt, fx, fy, &rng);
                        break;
                    }
                    case 105: { /* Jungle: 1/30 BigFlower 2/3 / TopDecal 1/3; else Bush */
                        if (nt_rng_bounded(&rng, 30u) == 0u) {
                            if (nt_rng_bounded(&rng, 3u) < 2u)
                                (void)spawn_prop(wp, "BigFlower", px, py, &rng);
                            else
                                add_top_decal(wp, wt, fx, fy, &rng);
                        } else {
                            (void)spawn_prop(wp, "Bush", px, py, &rng);
                        }
                        break;
                    }
                    case 106: { /* HQ: PlantPot (!styleb && !is_last) + TopPot */
                        if (!styleb && !is_last)
                            (void)spawn_prop(wp, "PlantPot", px, py, &rng);
                        if (!is_last || nt_rng_bounded(&rng, 6u) == 0u)
                            add_top_decal(wp, wt, fx, fy, &rng);
                        break;
                    }
                    default: break;
                }
            }
        }
    }

    /* Scrapyards 3-1: guaranteed CarVenus at farthest floor (scrPopulate.gml:206-216) */
    if (area_id == 3 && subarea == 1 && farthest_dist > 64.0f) {
        nt_world_props_clear_near(wp, farthest_x, farthest_y, 28.0f);
        (void)spawn_prop(wp, "CarVenus", farthest_x, farthest_y, &rng);
    }
}

static bool spawn_prop_facing(NtWorldProps *wp, const char *name,
    float x, float y, int8_t xscale) {
    const NtPropDef *def = nt_prop_def_find(name);
    void *slot = NULL;
    NtWorldProp *p;
    if (!wp || !def) return false;
    (void)nt_pool_alloc(&wp->prop_pool, &slot);
    p = (NtWorldProp *)slot;
    if (!p) return false;
    p->def = def;
    p->x = x;
    p->y = y;
    p->hp = def->max_hp;
    p->xscale = xscale;
    p->hurt_timer = 0u;
    p->dead = false;
    p->anim_index = 0.0f;
    return true;
}

void nt_world_props_populate_fixed_structures(NtWorldProps *wp,
    int16_t area_id, uint8_t subarea, uint8_t max_subarea,
    float start_x, float start_y,
    uint16_t struct_x0, uint16_t struct_y0,
    uint16_t struct_x1, uint16_t struct_y1, uint32_t seed) {
    NtRng rng;
    if (!wp) return;
    nt_rng_seed(&rng, seed ^ 0xF1CED001u ^ (uint32_t)(uint16_t)area_id);

    /* 1. Palace 7-3 (FloorMaker/Step_0.gml:27-63 & GenCont/Destroy_0.gml:146)
       Note: nt_levelgen.c places the 8-tile hall at [origin_x-4 .. origin_x+3],
       so its exact horizontal center is origin_x * 32.0f (= start_x - 16.0f). */
    if (area_id == 7 && subarea >= max_subarea) {
        const float hall_x = (struct_x0 > 0u) ? ((float)struct_x0 * 32.0f) : (start_x - 16.0f);
        int row;
        /* GenCont/Destroy_0.gml:146: Carpet at (10016, 8586) vs Player (10016, 10016) -> y - 1430 */
        wp->has_carpet = true;
        wp->carpet_x = hall_x;
        wp->carpet_y = start_y - 1430.0f;
        /* FloorMaker/Step_0.gml:27-30: ThroneStatue pairs at rows 10, 15, 20, 25, 30 */
        for (row = 10; row <= 30; row += 5) {
            float sy = start_y - (float)row * 32.0f - 32.0f;
            (void)spawn_prop_facing(wp, "ThroneStatue", hall_x - 96.0f, sy, 1);
            (void)spawn_prop_facing(wp, "ThroneStatue", hall_x + 96.0f, sy, -1);
        }
        /* FloorMaker/Step_0.gml:33-63: 4 BigGeneratorInactive inside their 2x3 side alcoves.
           sprBigGeneratorInactive is 96x96 with xorigin=32 (asymmetric 32/64); on xscale=-1
           citro2d mirrors around xorigin (+32px shift), so right side anchors at hall_x + 128. */
        (void)spawn_prop_facing(wp, "BigGeneratorInactive", hall_x + 128.0f, start_y - 944.0f, -1);
        (void)spawn_prop_facing(wp, "BigGeneratorInactive", hall_x - 160.0f, start_y - 944.0f, 1);
        (void)spawn_prop_facing(wp, "BigGeneratorInactive", hall_x + 128.0f, start_y - 1104.0f, -1);
        (void)spawn_prop_facing(wp, "BigGeneratorInactive", hall_x - 160.0f, start_y - 1104.0f, 1);
        return;
    }

    /* 2. Y.V.'s Crib (area 107, GenCont/Alarm_2.gml:28-105) */
    if (area_id == 107) {
        const float lowx = (float)struct_x0 * 32.0f;
        const float lowy = (float)struct_y0 * 32.0f;
        const float highx = (float)struct_x1 * 32.0f;
        const float highy = (float)struct_y1 * 32.0f;
        int dx, dy;
        unsigned car_count = 0u;
        wp->has_carpet = true;
        wp->carpet_x = lowx + 16.0f;
        wp->carpet_y = lowy + 104.0f;
        (void)spawn_prop_facing(wp, "VenuzCouch", lowx + 16.0f, lowy + 104.0f, 1);
        (void)spawn_prop_facing(wp, "VenuzTV", lowx + 16.0f, lowy + 248.0f, 1);
        (void)spawn_prop_facing(wp, "MoneyPile", lowx + 16.0f - 64.0f, lowy + 104.0f, 1);
        (void)spawn_prop_facing(wp, "MoneyPile", lowx + 16.0f + 64.0f, lowy + 104.0f, -1);
        /* Upper 10x7 garage: GenCont/Alarm_2.gml:91-104 multiple CarVenusFixed (1/5 per tile, min 1) */
        for (dx = -5; dx < 5; ++dx) {
            for (dy = 0; dy < 7; ++dy) {
                float cx = highx + (float)dx * 32.0f + 16.0f;
                float cy = highy + 32.0f - (float)dy * 32.0f + 16.0f;
                if (hypotf(cx - start_x, cy - start_y) > 96.0f &&
                    (nt_rng_bounded(&rng, 5u) == 0u || car_count == 0u)) {
                    if (spawn_prop(wp, "CarVenusFixed", cx, cy, &rng)) ++car_count;
                }
            }
        }
        return;
    }

    /* 3. Crown Vault (area 100, GenCont/Alarm_2.gml:7-10, GenCont/Alarm_1.gml:70-74, CrownPickup/Create_0.gml:1-50) */
    if (area_id == 100) {
        const float vx = (float)struct_x0 * 32.0f + 16.0f;
        const float vy = (float)struct_y0 * 32.0f + 16.0f;
        /* GenCont/Alarm_1.gml:70-74: destroy any Torch within 240px of CrownPickup */
        nt_world_props_clear_near(wp, vx, vy, 240.0f);
        (void)spawn_prop_facing(wp, "CrownPed", vx, vy, 1);
        (void)spawn_prop_facing(wp, "ProtoChest", vx, vy + 48.0f, 1);
        return;
    }

    /* 4. IDPD HQ 106-3 (FloorMaker/Create_0.gml:89-92): 4 PlantPot next to the 4 interior Wall pillars */
    if (area_id == 106 && subarea >= max_subarea) {
        const float ox = (struct_x0 > 0u) ? ((float)struct_x0 * 32.0f) : (start_x - 16.0f);
        const float oy = (struct_y0 > 0u) ? ((float)struct_y0 * 32.0f) : (start_y - 16.0f);
        (void)spawn_prop_facing(wp, "PlantPot", ox - 64.0f + 8.0f, oy - 160.0f - 48.0f - 32.0f, 1);
        (void)spawn_prop_facing(wp, "PlantPot", ox - 64.0f + 8.0f, oy - 160.0f + 96.0f + 32.0f, 1);
        (void)spawn_prop_facing(wp, "PlantPot", ox + 80.0f + 8.0f, oy - 160.0f - 48.0f - 32.0f, -1);
        (void)spawn_prop_facing(wp, "PlantPot", ox + 80.0f + 8.0f, oy - 160.0f + 96.0f + 32.0f, -1);
    }
}

void nt_world_props_populate_vault_statues(NtWorldProps *wp,
    const uint16_t *sx, const uint16_t *sy, uint8_t count, float altar_x) {
    uint8_t i;
    if (!wp || !sx || !sy || count == 0u) return;
    for (i = 0; i < count; ++i) {
        float px = (float)sx[i] * 32.0f + 16.0f;
        float py = (float)sy[i] * 32.0f + 16.0f;
        int8_t facing = (px >= altar_x) ? -1 : 1;
        (void)spawn_prop_facing(wp, "VaultStatue", px, py, facing);
    }
}

void nt_world_props_populate_labs_servers(NtWorldProps *wp,
    const uint8_t *candidate_flags, uint16_t width, uint16_t height,
    float start_x, float start_y, uint32_t seed) {
    NtRng rng;
    uint16_t cx, cy;
    if (!wp || !candidate_flags || !width || !height) return;
    nt_rng_seed(&rng, seed ^ 0x53455256u);
    for (cy = 0; cy < height; ++cy) {
        for (cx = 0; cx < width; ++cx) {
            size_t idx = (size_t)cy * (size_t)width + (size_t)cx;
            float px, py;
            if (!(candidate_flags[idx] & NT_CANDIDATE_SERVER)) continue;
            px = (float)cx * 32.0f + 16.0f;
            py = (float)cy * 32.0f + 16.0f;
            if (hypotf(px - start_x, py - start_y) < 48.0f) continue;
            /* Server/Create_0.gml:14-22: 10% Terminal, 90% Server */
            (void)spawn_prop(wp, nt_rng_bounded(&rng, 10u) == 0u ? "Terminal" : "Server", px, py, &rng);
        }
    }
}

void nt_world_props_step(NtWorldProps *wp) {
    size_t i;
    if (!wp) return;
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p;
        if (!wp->prop_used[i]) continue;
        p = &wp->prop_storage[i];
        if (p->hurt_timer > 0u) --p->hurt_timer;
        p->anim_index += 0.4f;
    }
    for (i = 0; i < wp->debris_ring.count; ++i) {
        NtWorldDebris *d = &wp->debris_storage[i];
        if (d->life == 0u) continue;
        d->x += d->vx;
        d->y += d->vy;
        d->vx *= 0.86f;
        d->vy *= 0.86f;
        --d->life;
    }
}

static void emit_debris_burst(NtWorldProps *wp, float x, float y,
    uint8_t kind, unsigned count, NtRng *rng) {
    unsigned i;
    for (i = 0; i < count; ++i) {
        NtWorldDebris *d = (NtWorldDebris *)nt_ring_push(&wp->debris_ring);
        float ang, spd;
        if (!d) break;
        ang = (float)nt_rng_bounded(rng, 360u) * 0.01745329252f;
        spd = (kind == 1u) ? (3.0f + (float)nt_rng_bounded(rng, 40u) * 0.1f) :
                             (1.2f + (float)nt_rng_bounded(rng, 25u) * 0.12f);
        d->x = x;
        d->y = y;
        d->vx = cosf(ang) * spd;
        d->vy = sinf(ang) * spd;
        d->kind = kind;
        d->life = (kind == 1u) ? 255u : (uint8_t)(18u + nt_rng_bounded(rng, 18u));
    }
}

static bool prop_hits_circle(const NtWorldProp *p, float x, float y, float radius) {
    /* Exact GML msk* / spriteId bounding-box AABB (bbox - origin), respecting horizontal flip. */
    float x0, x1, y0, y1, cx, cy;
    if (!p || !p->def) return false;
    if (p->xscale < 0) {
        x0 = p->x - (float)p->def->mask_right;
        x1 = p->x - (float)p->def->mask_left;
    } else {
        x0 = p->x + (float)p->def->mask_left;
        x1 = p->x + (float)p->def->mask_right;
    }
    y0 = p->y + (float)p->def->mask_top;
    y1 = p->y + (float)p->def->mask_bottom;
    cx = x < x0 ? x0 : (x > x1 ? x1 : x);
    cy = y < y0 ? y0 : (y > y1 ? y1 : y);
    return hypotf(cx - x, cy - y) <= radius;
}

NtPropHitResult nt_world_props_damage_circle(NtWorldProps *wp,
    float x, float y, float radius, int32_t damage, uint32_t seed) {
    NtPropHitResult res;
    size_t i;
    memset(&res, 0, sizeof(res));
    if (!wp || damage <= 0) return res;

    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p;
        if (!wp->prop_used[i]) continue;
        p = &wp->prop_storage[i];
        if (!p->def || p->dead) continue;
        /* Trap is not a hitme/prop in GML: its collision is the 16x16 Wall underneath
           (Grenades bounce off the wall; explosions/rockets destroy the wall -> destroy Trap). */
        if (strcmp(p->def->name, "Trap") == 0) continue;
        if (!prop_hits_circle(p, x, y, radius)) continue;
        res.hit = true;
        res.x = p->x;
        res.y = p->y;
        if (!p->def->destructible ||
            (strcmp(p->def->name, "BigGeneratorInactive") == 0 && !wp->throne_generators_active)) {
            return res;
        }
        p->hp -= damage;
        p->hurt_timer = 4u;
        if (p->hp <= 0) {
            NtRng rng;
            nt_rng_seed(&rng, seed ^ (uint32_t)(i * 2654435761u));
            p->hp = 0;
            p->dead = true;
            p->anim_index = 0.0f;
            res.destroyed = true;
            res.fx = p->def->on_destroy;
            res.raddrop = (strcmp(p->def->name, "Tube") == 0) ? 10u :
                (strcmp(p->def->name, "CrystalProp") == 0 ? 4u : 0u);
            if (res.fx == NT_PROP_FX_DEBRIS_DUST) emit_debris_burst(wp, p->x, p->y, 0u, 10u, &rng);
            else if (res.fx == NT_PROP_FX_DEBRIS_SODA) emit_debris_burst(wp, p->x, p->y, 1u, 20u, &rng);
            else if (res.fx == NT_PROP_FX_DEBRIS_MONEY) emit_debris_burst(wp, p->x, p->y, 2u, 10u, &rng);
            else if (res.fx == NT_PROP_FX_DEBRIS_LEAVES) emit_debris_burst(wp, p->x, p->y, 3u, 5u, &rng);
            else emit_debris_burst(wp, p->x, p->y, 4u, 4u, &rng);
        }
        return res;
    }
    return res;
}

bool nt_world_props_blocks_circle(const NtWorldProps *wp,
    float x, float y, float radius) {
    size_t i;
    if (!wp) return false;
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *p;
        if (!wp->prop_used[i]) continue;
        p = &wp->prop_storage[i];
        if (!p->def || p->dead || p->def->destructible) continue;
        if (prop_hits_circle(p, x, y, radius)) return true;
    }
    return false;
}

void nt_world_props_on_terrain_destroyed(NtWorldProps *wp,
    float x, float y, float radius, uint32_t seed, bool leave_scorch) {
    NtRng rng;
    uint16_t i;
    if (!wp) return;
    nt_rng_seed(&rng, seed ^ 0x5C08C401u);
    if (leave_scorch) {
        /* Explosion/Create_0.gml:35-37: only real explosions create Scorch; scrWallDestroy does NOT. */
        NtWorldDecal *sc = (NtWorldDecal *)nt_ring_push(&wp->scorch_ring);
        if (sc) {
            sc->x = x;
            sc->y = y;
            sc->frame = 0u;
            sc->xscale = 1;
        }
    }
    emit_debris_burst(wp, x, y, 4u, 6u, &rng);
    /* Remove Bones / TopDecals overlapping destroyed walls */
    for (i = 0; i < wp->bones_count; ) {
        if (hypotf(wp->bones[i].x - x, wp->bones[i].y - y) <= radius + 12.0f) {
            wp->bones[i] = wp->bones[--wp->bones_count];
        } else {
            ++i;
        }
    }
    for (i = 0; i < wp->top_decal_count; ) {
        if (hypotf(wp->top_decals[i].x + 8.0f - x, wp->top_decals[i].y + 16.0f - y) <= radius + 12.0f) {
            wp->top_decals[i] = wp->top_decals[--wp->top_decal_count];
        } else {
            ++i;
        }
    }
}

void nt_world_props_clear_near(NtWorldProps *wp, float x, float y, float radius) {
    size_t i;
    if (!wp || radius <= 0.0f) return;
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p;
        NtHandle h;
        if (!wp->prop_used[i]) continue;
        p = &wp->prop_storage[i];
        if (hypotf(p->x - x, p->y - y) <= radius) {
            h.index = (uint16_t)i;
            h.generation = wp->prop_generations[i];
            (void)nt_pool_release(&wp->prop_pool, h);
        }
    }
}

void nt_world_props_clear_top_decals_near(NtWorldProps *wp, float x, float y, float radius) {
    uint16_t i;
    if (!wp || radius <= 0.0f) return;
    for (i = 0; i < wp->top_decal_count; ) {
        if (hypotf(wp->top_decals[i].x + 8.0f - x, wp->top_decals[i].y + 16.0f - y) <= radius) {
            wp->top_decals[i] = wp->top_decals[--wp->top_decal_count];
        } else {
            ++i;
        }
    }
}

static bool prop_is_explosive(const NtPropDef *def) {
    if (!def) return false;
    return def->on_destroy == NT_PROP_FX_EXPLOSION ||
        def->on_destroy == NT_PROP_FX_GREEN_EXPLOSION ||
        def->on_destroy == NT_PROP_FX_TOXIC_GAS ||
        def->on_destroy == NT_PROP_FX_WATER_MINE;
}

unsigned nt_world_props_populate_debug_area(NtWorldProps *wp,
    int16_t area_id, float origin_x, float origin_y, float max_row_width) {
    NtRng rng;
    size_t i;
    float cur_x = origin_x;
    float cur_y = origin_y;
    bool prev_explosive = false;
    unsigned spawned = 0u;
    if (!wp) return 0u;
    nt_world_props_init(wp);
    nt_rng_seed(&rng, 0xDEB06001u ^ (uint32_t)(uint16_t)area_id);
    for (i = 0; i < nt_prop_def_count; ++i) {
        const NtPropDef *def = &nt_prop_defs[i];
        bool is_exp;
        float step_x;
        if (def->primary_area_id != area_id || !def->destructible) continue;
        is_exp = prop_is_explosive(def);
        if (spawned > 0u) {
            /* Give explosive props wide spacing (88 px) so blast never chains to neighbor */
            step_x = (is_exp || prev_explosive) ? 88.0f : 48.0f;
            if (cur_x + step_x - origin_x > max_row_width) {
                cur_x = origin_x;
                cur_y += 88.0f;
            } else {
                cur_x += step_x;
            }
        }
        if (spawn_prop(wp, def->name, cur_x, cur_y, &rng)) {
            ++spawned;
            prev_explosive = is_exp;
        }
    }
    return spawned;
}

unsigned nt_world_props_explode_dead_in_rect(NtWorldProps *wp,
    float cx, float cy, float hw, float hh,
    void (*on_explode)(void *user, float x, float y), void *user)
{
    size_t i;
    unsigned count = 0u;
    if (!wp) return 0u;
    for (i = 0; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p;
        NtHandle h;
        if (!wp->prop_used[i]) continue;
        p = &wp->prop_storage[i];
        if (!p->dead) continue;
        if (p->x < cx - hw || p->x > cx + hw || p->y < cy - hh || p->y > cy + hh) continue;
        if (on_explode) on_explode(user, p->x, p->y);
        h.index = (uint16_t)i;
        h.generation = wp->prop_generations[i];
        (void)nt_pool_release(&wp->prop_pool, h);
        ++count;
    }
    return count;
}
