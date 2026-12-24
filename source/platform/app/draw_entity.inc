/* Lights and drawing of every game entity.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* scrDarkness: most circles add random(n) each frame, so their edge flickers. Cosmetic only: no game RNG. */
static float light_flicker(float x, float y, unsigned n)
{
    uint32_t h = (uint32_t)g_game.run_ticks * 2654435761u ^ (uint32_t)(int)x * 73856093u ^ (uint32_t)(int)y * 19349663u;
    h ^= h >> 13;
    return (float)(h % n);
}

/* A light whose two radii flicker: black circle + random(3), gray circle + random(gray). */
static void add_light(float x, float y, float inner, float outer, unsigned gray)
{
    nt_light_add(&g_lights, x, y, inner + light_flicker(x, y, 3u), outer + light_flicker(y, x, gray));
}

/* scrDarkness radii {black circle, gray circle} for things the world draws. */
static void collect_light(NtGameDrawKind kind, const char *name, float x, float y)
{
    switch (kind) {
    case NT_GAME_DRAW_ENEMY_EXPLOSION:
    case NT_GAME_DRAW_FLOOR_EXPLOSION:
    case NT_GAME_DRAW_GREEN_EXPLOSION:
    case NT_GAME_DRAW_POPO_EXPLOSION:
    case NT_GAME_DRAW_ROGUE_EXPLOSION: add_light(x, y, 110.0f, 160.0f, 4u); break;
    case NT_GAME_DRAW_SMALL_EXPLOSION: add_light(x, y, 110.0f, 80.0f, 4u); break;
    case NT_GAME_DRAW_MEAT_EXPLOSION: add_light(x, y, 40.0f, 140.0f, 4u); break;
    case NT_GAME_DRAW_PORTAL:
        if (name && strcmp(name, "IDPDSpawn") == 0) add_light(x, y, 20.0f, 60.0f, 8u);
        else add_light(x, y, 40.0f, 120.0f, 8u);
        break;
    case NT_GAME_DRAW_TANGLE: add_light(x, y, 20.0f, 110.0f, 4u); break;
    case NT_GAME_DRAW_ALLY: nt_light_add(&g_lights, x, y, 30.0f, 90.0f + light_flicker(x, y, 4u)); break;
    case NT_GAME_DRAW_POPO_NADE:
    case NT_GAME_DRAW_JOCK_ROCKET: add_light(x, y, 30.0f, 70.0f, 4u); break;
    case NT_GAME_DRAW_PLAYER_PROJ: /* Flame 30/70; FlameShell has only the black circle */
        if (name && strstr(name, "FlameShell")) add_light(x, y, 30.0f, 30.0f, 3u);
        else if (name && strstr(name, "Flame") && !strstr(name, "Ball")) add_light(x, y, 30.0f, 70.0f, 4u);
        break;
    default: break;
    }
}

/* Players first so they are never dropped, then lit props. */
static void begin_darkness(const NtEntity *player, float camera_x, float camera_y)
{
    const bool coop = g_game.active_player_count > 1u;
    const bool guest = local_is_guest();
    const bool eyes = (guest ? g_game.partner.state.race_id : g_game.player_race_id) == NT_RACE_EYES;
    const bool alive = coop ? !nt_game_player_is_ghost(&g_game, guest ? 1u : 0u) : player && player->hp > 0;
    const NtEntity *both[2];
    size_t i;
    g_glow_count = 0u;
    nt_light_reset(&g_lights, (!alive || eyes) ? 0.5f : 1.0f);
    both[0] = coop ? nt_entity_get_const(&g_game.entities, g_game.player) : (alive ? player : NULL);
    both[1] = coop ? nt_entity_get_const(&g_game.entities, g_game.partner.player) : NULL;
    for (i = 0u; i < 2u; ++i) /* Player and Revive: 45 (Eyes 80) lit, 130 dim */
        if (both[i])
            add_light(both[i]->x * NT_WORLD_SCALE - camera_x, both[i]->y * NT_WORLD_SCALE - camera_y,
                eyes ? 80.0f : 45.0f, 130.0f, 4u);
    if (!g_world_tiles_ready || !nt_area_is_dark(current_area_id())) return;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *prop = &g_world_props.prop_storage[i];
        float x, y, inner = 30.0f, outer = 90.0f;
        if (!g_world_props.prop_used[i] || !prop->def || prop->dead) continue;
        if (strcmp(prop->def->name, "Terminal") == 0) {
            inner = 20.0f;
            outer = 60.0f;
        } else if (strcmp(prop->def->name, "Torch") != 0 && strcmp(prop->def->name, "Barrel") != 0 &&
            strcmp(prop->def->name, "Crystal") != 0) {
            continue;
        }
        x = prop->x * NT_WORLD_SCALE - camera_x;
        y = prop->y * NT_WORLD_SCALE - camera_y;
        if (x > -outer && y > -outer && x < 400.0f + outer && y < 240.0f + outer)
        {
            if (strcmp(prop->def->name, "Crystal") == 0) nt_light_add(&g_lights, x, y, inner, outer);
            else add_light(x, y, inner, outer, 4u);
        }
    }
    add_floor_lights(camera_x, camera_y);
    /* TopDecalCave (caves): glowing crystals on the walls. */
    if (current_area_id() == 4 || current_area_id() == 104)
        for (i = 0u; i < g_world_props.top_decal_count; ++i)
            nt_light_add(&g_lights,
                g_world_props.top_decals[i].x * NT_WORLD_SCALE - camera_x,
                (g_world_props.top_decals[i].y - 8.0f) * NT_WORLD_SCALE - camera_y, 45.0f, 120.0f);
    if (g_game.vault_pickup_active) /* CrownPickup */
        nt_light_add(&g_lights, g_game.vault_pickup_x * NT_WORLD_SCALE - camera_x,
            g_game.vault_pickup_y * NT_WORLD_SCALE - camera_y, 32.0f, 72.0f);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) { /* HyperCrystal */
        const NtGameBoss *boss = &g_game.boss_storage[i];
        if (!g_game.boss_used[i] || !boss->active || boss->dead || boss->boss_id != NT_BOSS_HYPER_CRYSTAL)
            continue;
        nt_light_add(&g_lights, boss->x * NT_WORLD_SCALE - camera_x,
            boss->y * NT_WORLD_SCALE - camera_y,
            30.0f + boss->orbit_dist / 10.0f, 30.0f + boss->orbit_dist);
    }
}

/* Subtractive surface of the GML: hard-edged circles drawn as 2 px rows, like its 320x240 surface. */
static void draw_darkness(void)
{
    enum { ROW = 2 };
    static NtLightSpan spans[NT_LIGHT_SPAN_CAPACITY];
    int row;
    if (!nt_area_is_dark(current_area_id())) return;
    for (row = 0; row < 240; row += ROW) {
        const unsigned n = nt_light_row(&g_lights, (float)row + 1.0f, 400.0f,
            spans, NT_LIGHT_SPAN_CAPACITY);
        unsigned i;
        for (i = 0u; i < n; ++i) {
            const float x0 = floorf(spans[i].x0 * 0.5f + 0.5f) * 2.0f;
            const float x1 = floorf(spans[i].x1 * 0.5f + 0.5f) * 2.0f;
            if (x1 <= x0) continue;
            /* depth 0: later sprites (crosshair) stay on top */
            C2D_DrawRectSolid(x0, (float)row, 0.0f, x1 - x0, (float)ROW,
                C2D_Color32(0, 0, 0, (u8)(spans[i].darkness * 255.0f)));
        }
    }
}

/* scrDarkness: sewer styleb floors glow (draw_circle r=32 at the tile centre). */
static void add_floor_lights(float camera_x, float camera_y)
{
    const int area = current_area_id();
    const float tile = TILE_SIZE * NT_WORLD_SCALE;
    int x, y;
    if ((area != 2 && area != 102) || !g_world_tiles_ready || !g_game.tiles) return;
    for (y = (int)floorf(camera_y / tile) - 1; y <= (int)floorf((camera_y + 240.0f) / tile) + 1; ++y) {
        for (x = (int)floorf(camera_x / tile) - 1; x <= (int)floorf((camera_x + 400.0f) / tile) + 1; ++x) {
            size_t idx;
            if (x < 0 || y < 0 || x >= (int)g_game.map_width || y >= (int)g_game.map_height) continue;
            idx = (size_t)y * (size_t)g_game.map_width + (size_t)x;
            if (g_game.tiles[idx] != NT_TILE_FLOOR ||
                !(g_world_tiles.floor_meta[idx] & NT_FLOOR_META_STYLEB_BIT)) continue;
            nt_light_add(&g_lights, (float)x * tile + 16.0f - camera_x,
                (float)y * tile + 16.0f - camera_y, 0.0f, 32.0f);
        }
    }
}

static bool g_shadow_pass; /* nt_game_draw runs once only to lay the shadows (BackCont/scrShadows) */

static uint32_t area_shadow_color(int area)
{
    switch (area) { /* scrAreaGetShadowColor */
    case 2: return C2D_Color32(0x08, 0x0d, 0x01, 102);
    case 4: return C2D_Color32(0x06, 0x02, 0x0c, 102);
    case 5: return C2D_Color32(0x0e, 0x13, 0x44, 102);
    case 7: return C2D_Color32(0x0d, 0x01, 0x01, 102);
    case 100: return C2D_Color32(0x00, 0x03, 0x0e, 102);
    case 101: return C2D_Color32(0x01, 0x2b, 0x43, 102);
    case 102: return C2D_Color32(0x09, 0x00, 0x12, 102);
    case 103: case 107: return C2D_Color32(0x12, 0x00, 0x14, 102);
    case 104: return C2D_Color32(0x42, 0x00, 0x00, 102);
    case 105: return C2D_Color32(0x14, 0x00, 0x01, 102);
    case 106: return C2D_Color32(0x00, 0x24, 0x8c, 102);
    default: return C2D_Color32(0, 0, 0, 102);
    }
}

/* spr_shadow / spr_shadow_x / spr_shadow_y of the objects that change hitme's shd24. */
static void shadow_def(const char *name, unsigned *size, float *dx, float *dy)
{
    static const struct { const char *name; uint8_t size; int8_t dx, dy; } defs[] = {
        {"BanditBoss", 32, 0, 4}, {"BigMaggot", 32, 0, 0}, {"BigSkull", 32, 0, 0}, {"Crab", 48, 0, 0},
        {"CrownGuardian", 24, 0, 4}, {"DogGuardian", 64, 0, 7}, {"ExploGuardian", 32, 0, 8},
        {"FireBaller", 32, 0, 0}, {"SuperFireBaller", 32, 0, 0}, {"FrogQueen", 64, 0, 8},
        {"GoldScorpion", 32, 0, 4}, {"GoldSnowTank", 32, 0, 3}, {"Guardian", 24, 0, 4},
        {"HyperCrystal", 64, 0, 16}, {"Jock", 32, 0, 0}, {"JungleFly", 32, 0, 0}, {"Last", 48, 0, 0},
        {"Maggot", 16, 0, 0}, {"RadMaggot", 16, 0, 0}, {"PopoFreak", 32, 0, 4}, {"Ratking", 32, 0, 4},
        {"RhinoFreak", 24, -2, 4}, {"Salamander", 32, 0, 0}, {"Scorpion", 32, 0, 4},
        {"ScrapBoss", 96, 0, 0}, {"BecomeScrapBoss", 96, 0, 0}, {"SnowBot", 24, 0, 1},
        {"SnowTank", 32, 0, 5}, {"Van", 96, 0, -8}, {"LaserCrystal", 24, 0, 4},
        {"InvLaserCrystal", 24, 0, 4}, {"LightningCrystal", 24, 0, 4}, {"Anchor", 48, 0, 0},
        {"BigDogMissile", 24, 0, 3}, {"ScrapBossMissile", 24, 0, 3}
    };
    size_t i;
    *size = 24u; *dx = 0.0f; *dy = 0.0f;
    for (i = 0u; i < sizeof(defs) / sizeof(defs[0]); ++i)
        if (name && strcmp(name, defs[i].name) == 0) {
            *size = defs[i].size; *dx = (float)defs[i].dx; *dy = (float)defs[i].dy;
            return;
        }
}

static void draw_entity_shadow(const DrawContext *context, NtGameDrawKind kind, const char *name,
    float sx, float sy)
{
    static const struct { unsigned size; unsigned frame; } sheets[] = {
        {16, NT_EXTRA_SHD16_FRAME}, {24, NT_EXTRA_SHD24_FRAME}, {32, NT_EXTRA_SHD32_FRAME},
        {48, NT_EXTRA_SHD48_FRAME}, {64, NT_EXTRA_SHD64_FRAME}, {96, NT_EXTRA_SHD96_FRAME}
    };
    unsigned size = 24u, i;
    float dx = 0.0f, dy = 0.0f;
    C2D_Sprite sp;
    C2D_ImageTint tint;
    (void)context;
    if (kind == NT_GAME_DRAW_CHEST || kind == NT_GAME_DRAW_CHEST_OPEN) dy = -1.0f; /* chestprop */
    else if (kind == NT_GAME_DRAW_CAR_THROW) size = 32u;
    else if (kind == NT_GAME_DRAW_ENEMY || kind == NT_GAME_DRAW_PLAYER || kind == NT_GAME_DRAW_PARTNER) shadow_def(name, &size, &dx, &dy);
    else return;
    for (i = 0u; i < sizeof(sheets) / sizeof(sheets[0]); ++i) {
        if (sheets[i].size != size) continue;
        C2D_SpriteFromSheet(&sp, extra_sheet(), sheets[i].frame);
        if (!sp.image.subtex) return;
        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sp, floorf(sx + dx * NT_WORLD_SCALE), floorf(sy + dy * NT_WORLD_SCALE));
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_PlainImageTint(&tint, area_shadow_color(current_area_id()), 1.0f);
        C2D_DrawSpriteTinted(&sp, &tint);
        return;
    }
}

static void draw_game_entity(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    if (g_shadow_pass) {
        const DrawContext *ctx = (const DrawContext *)user;
        draw_entity_shadow(ctx, kind, name, x * NT_WORLD_SCALE - ctx->camera_x, y * NT_WORLD_SCALE - ctx->camera_y);
        return;
    }
    if (kind == NT_GAME_DRAW_THRONE2_PROP && name && strcmp(name, "IceFlower") == 0) {
        const DrawContext *ctx = (const DrawContext *)user;
        draw_ice_flower(floorf(x * NT_WORLD_SCALE - ctx->camera_x), floorf(y * NT_WORLD_SCALE - ctx->camera_y));
        return;
    }
    draw_game_entity_real(user, kind, name, state, x, y, angle, image_index);
}

#include "draw_classes.inc"

static void draw_game_entity_real(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    const DrawContext *context = (const DrawContext *)user;
    float sx = x * NT_WORLD_SCALE - context->camera_x;
    float sy = y * NT_WORLD_SCALE - context->camera_y;
    const C2D_Sprite *source = NULL;
    if (kind == NT_GAME_DRAW_PARTNER) { /* co-op: draw with the partner's own race, skin and weapon */
        nt_game_draw_swap_partner(&g_game, true);
        draw_game_entity_real(user, NT_GAME_DRAW_PLAYER, name, state, x, y, angle, image_index);
        nt_game_draw_swap_partner(&g_game, false);
        return;
    }
    collect_light(kind, name, sx, sy);
    collect_glow(kind, sx, sy);
    bool ready = false;
    {
        NtDrawArgs self;
        self.context = context;
        self.kind = kind;
        self.name = name;
        self.state = state;
        self.angle = angle;
        self.image_index = image_index;
        self.sx = sx;
        self.sy = sy;
        self.source = source;
        self.ready = ready;
        if ((size_t)kind < sizeof(k_draw_classes) / sizeof(k_draw_classes[0]) && k_draw_classes[kind] &&
            k_draw_classes[kind](&self)) return;
        sx = self.sx; sy = self.sy; source = self.source; ready = self.ready;
    }
    if (source && ready && source->image.subtex) {
        C2D_Sprite sprite = *source;
        /* Draw Bullet1 / Bullet2 at native 1:1 GML pixel dimensions (not stretched 16x16). */
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
        C2D_DrawSprite(&sprite);
    } else if (kind == NT_GAME_DRAW_PLAYER) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
            C2D_Color32(70, 200, 255, 255));
    } else if (kind == NT_GAME_DRAW_BULLET || kind == NT_GAME_DRAW_PELLET) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, 2.0f, C2D_Color32(255, 220, 120, 255));
    }
}
