/* Every drawable kind is a class with one `draw` method, found in a table by its kind.
   A method returns true when it drew everything; false leaves the common sprite tail to run.
   Part of draw_entity.inc: it is included from there and is not compiled on its own. */

typedef struct NtDrawArgs {
    const DrawContext *context;
    NtGameDrawKind kind;
    const char *name;
    NtGameDrawState state;
    float angle;
    float image_index;
    float sx;
    float sy;
    const C2D_Sprite *source;
    bool ready;
} NtDrawArgs;

static void draw_game_entity_real(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index);

static bool draw_debug_dummy(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    C2D_DrawCircleSolid(sx, sy, 0.2f, 12.0f * NT_WORLD_SCALE,
        C2D_Color32(195, 54, 55, 255));
    C2D_DrawCircleSolid(sx, sy, 0.3f, 7.0f * NT_WORLD_SCALE,
        C2D_Color32(238, 220, 182, 255));
    C2D_DrawCircleSolid(sx, sy, 0.4f, 2.5f * NT_WORLD_SCALE,
        C2D_Color32(195, 54, 55, 255));
    return true;
    return false;
}

static bool draw_portal(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtPortalAtlasEntry *pentry = nt_portal_atlas_find(name);
        unsigned base = 0u, count = 0u, frame = (unsigned)floorf(angle);
        C2D_Sprite portal;
        if (g_portal_sheet && pentry) {
            if (state == NT_GAME_STATE_FIRE) {
                base = pentry->spawn_frame; count = pentry->spawn_count;
            } else if (state == NT_GAME_STATE_FADE) {
                base = pentry->disappear_frame; count = pentry->disappear_count;
            } else {
                base = pentry->idle_frame; count = pentry->idle_count;
            }
            if (count) {
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&portal, g_portal_sheet, base + frame);
                if (portal.image.subtex) {
                    /* image_xscale: the exit portal faces the player. */
                    C2D_SpriteSetCenter(&portal, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&portal, sx, sy);
                    C2D_SpriteSetScale(&portal,
                        image_index < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&portal);
                    return true;
                }
            }
        }
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && state == NT_GAME_STATE_FIRE) {
                base = atlas->portal_spawn_frame; count = atlas->portal_spawn_count;
            } else if (atlas && state == NT_GAME_STATE_FADE) {
                base = atlas->portal_disappear_frame; count = atlas->portal_disappear_count;
            } else if (atlas) {
                base = atlas->portal_idle_frame; count = atlas->portal_idle_count;
            }
            if (atlas && g_sheet && count) {
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&portal, g_sheet, base + frame);
                if (portal.image.subtex) {
                    C2D_SpriteSetPos(&portal,
                        sx - portal.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - portal.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&portal, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&portal);
                    return true;
                }
            }
        }
    }
    C2D_DrawCircleSolid(sx, sy, 0.2f, 13.0f,
        state == NT_GAME_STATE_FADE ? C2D_Color32(245, 230, 255, 100) :
        C2D_Color32(180, 90, 255, 220));
    C2D_DrawCircleSolid(sx, sy, 0.3f, 8.0f, C2D_Color32(20, 10, 38, 255));
    return true;
    return false;
}

static bool draw_enemy_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (kind == NT_GAME_DRAW_CORPSE && name && (strcmp(name, "LilHunterDead") == 0 ||
        strcmp(name, "FrogQueenDead") == 0)) {
        const NtBossAtlasEntry *lh = nt_boss_atlas_find(
            name[0] == 'L' ? NT_BOSS_LIL_HUNTER : NT_BOSS_FROG_QUEEN);
        C2D_SpriteSheet lsheet = lh ? ensure_boss_sheet(lh->sheet) : NULL;
        unsigned lf = (unsigned)floorf(image_index);
        if (!lsheet || !lh->dead_count) return true;
        if (lf >= lh->dead_count) lf = lh->dead_count - 1u;
        if (lh->dead_frame + lf < C2D_SpriteSheetCount(lsheet)) {
            C2D_Sprite ls;
            C2D_SpriteFromSheet(&ls, lsheet, lh->dead_frame + lf);
            if (ls.image.subtex && ls.image.subtex->width && ls.image.subtex->height) {
                C2D_SpriteSetCenter(&ls, (float)lh->dead_origin_x / (float)ls.image.subtex->width,
                    (float)lh->dead_origin_y / (float)ls.image.subtex->height);
                C2D_SpriteSetPos(&ls, sx, sy);
                C2D_SpriteSetScale(&ls, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ls);
            }
        }
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "ScrapBoss") == 0) {
        /* ScrapBossCorpse: one frame of sprScrapBossDead per piece, mirrored at random. */
        const NtBossAtlasEntry *dog = nt_boss_atlas_find(NT_BOSS_SCRAP);
        C2D_SpriteSheet dsheet = dog ? ensure_boss_sheet(dog->sheet) : NULL;
        unsigned df = (unsigned)floorf(image_index);
        C2D_Sprite ds;
        if (!dsheet || !dog->dead_count) return true;
        if (df >= dog->dead_count) df = dog->dead_count - 1u;
        if (dog->dead_frame + df >= C2D_SpriteSheetCount(dsheet)) return true;
        C2D_SpriteFromSheet(&ds, dsheet, dog->dead_frame + df);
        if (!ds.image.subtex || !ds.image.subtex->width || !ds.image.subtex->height) return true;
        C2D_SpriteSetCenter(&ds, (float)dog->dead_origin_x / (float)ds.image.subtex->width,
            (float)dog->dead_origin_y / (float)ds.image.subtex->height);
        C2D_SpriteSetPos(&ds, sx, sy);
        C2D_SpriteSetScale(&ds, angle > 90.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_DrawSprite(&ds);
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "Nothing2Part") == 0) {
        BFX(6, CAMP2_PART, BFX_LOOP(CAMP2_PART, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "AllyDead") == 0 &&
        g_char_sheet && nt_ability_atlas.ally_dead_count) {
        unsigned df = (unsigned)floorf(image_index);
        if (df >= nt_ability_atlas.ally_dead_count) df = nt_ability_atlas.ally_dead_count - 1u;
        if (nt_ability_atlas.ally_dead_frame + df < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite ac;
            C2D_SpriteFromSheet(&ac, g_char_sheet, nt_ability_atlas.ally_dead_frame + df);
            if (ac.image.subtex) {
                C2D_SpriteSetCenter(&ac, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ac, sx, sy);
                C2D_SpriteSetScale(&ac, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ac);
                return true;
            }
        }
    }
    if (!draw_enemy_sprite(name, state, sx, sy, angle, image_index)) {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        if (atlas && name && strcmp(name, "Mimic") == 0) { frame = atlas->mimic_frame; count = atlas->mimic_count; }
        else if (atlas && name && strcmp(name, "WepMimic") == 0) { frame = atlas->wep_mimic_frame; count = atlas->wep_mimic_count; }
        else if (atlas && name && strcmp(name, "SuperMimic") == 0) { frame = atlas->super_mimic_frame; count = atlas->super_mimic_count; }
        if (atlas && g_sheet && count) {
            C2D_Sprite sprite;
            C2D_SpriteFromSheet(&sprite, g_sheet, frame + (unsigned)floorf(image_index) % count);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                    sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 5.0f, C2D_Color32(190, 160, 80, 255));
    }
    return true;
    return false;
}

static bool draw_enemy_weapon(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int origin_x = 0, origin_y = 0;
        C2D_Sprite sprite;
        C2D_SpriteSheet sheet = g_sheet;
        if (name && g_mutation_sheet && (strcmp(name, "sprNecrogun") == 0 ||
            strcmp(name, "sprPopoFreakGun") == 0)) {
            const bool necro = name[3] == 'N';
            sheet = g_mutation_sheet;
            frame = necro ? nt_mutation_atlas.necro_gun_frame : nt_mutation_atlas.popo_freak_gun_frame;
            count = necro ? nt_mutation_atlas.necro_gun_count : nt_mutation_atlas.popo_freak_gun_count;
            origin_x = necro ? 10 : 0; /* sprNecrogun.yy / sprPopoFreakGun.yy */
            origin_y = necro ? 5 : 3;
        }
        if (atlas && sheet && name) {
            if (strcmp(name, "sprBanditGun") == 0) { frame = atlas->bandit_gun_frame; count = atlas->bandit_gun_count; origin_x = atlas->bandit_gun_origin_x; origin_y = atlas->bandit_gun_origin_y; }
            else if (strcmp(name, "sprSniperGun") == 0) { frame = atlas->sniper_gun_frame; count = atlas->sniper_gun_count; origin_x = atlas->sniper_gun_origin_x; origin_y = atlas->sniper_gun_origin_y; }
            else if (strcmp(name, "sprPipe") == 0) { frame = atlas->melee_weapon_frame; count = atlas->melee_weapon_count; origin_x = atlas->melee_weapon_origin_x; origin_y = atlas->melee_weapon_origin_y; }
            else if (strcmp(name, "sprAssassinNotice") == 0) { frame = atlas->melee_warning_frame; count = atlas->melee_warning_count; }
            else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; origin_x = atlas->shotgun_origin_x; origin_y = atlas->shotgun_origin_y; }
            else if (strcmp(name, "sprBuffGatorFlakCannon") == 0) { frame = atlas->flak_cannon_frame; count = atlas->flak_cannon_count; origin_x = atlas->flak_cannon_origin_x; origin_y = atlas->flak_cannon_origin_y; }
            else if (strcmp(name, "sprRavenGun") == 0) { frame = atlas->raven_gun_frame; count = atlas->raven_gun_count; origin_x = atlas->raven_gun_origin_x; origin_y = atlas->raven_gun_origin_y; }
            else if (strcmp(name, "sprPopoGun") == 0) { frame = atlas->popo_gun_frame; count = atlas->popo_gun_count; origin_x = atlas->popo_gun_origin_x; origin_y = atlas->popo_gun_origin_y; }
            else if (strcmp(name, "sprElitePopoGun") == 0) { frame = atlas->elite_popo_gun_frame; count = atlas->elite_popo_gun_count; origin_x = atlas->elite_popo_gun_origin_x; origin_y = atlas->elite_popo_gun_origin_y; }
            else if (strcmp(name, "sprPopoSlugger") == 0) { frame = atlas->popo_slugger_frame; count = atlas->popo_slugger_count; origin_x = atlas->popo_slugger_origin_x; origin_y = atlas->popo_slugger_origin_y; }
            else if (strcmp(name, "sprEnergyBaton") == 0) { frame = atlas->energy_baton_frame; count = atlas->energy_baton_count; origin_x = atlas->energy_baton_origin_x; origin_y = atlas->energy_baton_origin_y; }
            else if (strcmp(name, "sprPopoHeavyGun") == 0) { frame = atlas->popo_heavy_gun_frame; count = atlas->popo_heavy_gun_count; origin_x = atlas->popo_heavy_gun_origin_x; origin_y = atlas->popo_heavy_gun_origin_y; }
            else if (strcmp(name, "sprPopoPlasmaMinigun") == 0) { frame = atlas->popo_plasma_minigun_frame; count = atlas->popo_plasma_minigun_count; origin_x = atlas->popo_plasma_minigun_origin_x; origin_y = atlas->popo_plasma_minigun_origin_y; }
            else if (strcmp(name, "sprJungleBanditGun") == 0) { frame = atlas->jungle_bandit_gun_frame; count = atlas->jungle_bandit_gun_count; origin_x = atlas->jungle_bandit_gun_origin_x; origin_y = atlas->jungle_bandit_gun_origin_y; }
            else if (strcmp(name, "sprMolefishGun") == 0) { frame = atlas->molefish_gun_frame; count = atlas->molefish_gun_count; origin_x = atlas->molefish_gun_origin_x; origin_y = atlas->molefish_gun_origin_y; }
            else if (strcmp(name, "sprMolesargeGun") == 0) { frame = atlas->molesarge_gun_frame; count = atlas->molesarge_gun_count; origin_x = atlas->molesarge_gun_origin_x; origin_y = atlas->molesarge_gun_origin_y; }
            if (count) {
                C2D_SpriteFromSheet(&sprite, sheet,
                    frame + (strcmp(name, "sprAssassinNotice") == 0 ?
                        (unsigned)floorf((10.0f - fminf(image_index, 10.0f)) * 0.4f) % count : 0u));
                if (sprite.image.subtex) {
                    C2D_SpriteSetCenter(&sprite,
                        sprite.image.subtex->width ? (float)origin_x / sprite.image.subtex->width : 0.5f,
                        sprite.image.subtex->height ? (float)origin_y / sprite.image.subtex->height : 0.5f);
                    C2D_SpriteSetPos(&sprite, sx, sy);
                    {
                        const bool is_melee_wep = strcmp(name, "sprPipe") == 0 ||
                            strcmp(name, "sprEnergyBaton") == 0;
                        float norm = fmodf(angle, 360.0f);
                        bool flip_y;
                        if (norm < 0.0f) norm += 360.0f;
                        flip_y = is_melee_wep ? (image_index < 0.0f) :
                            (norm > 90.0f && norm < 270.0f);
                        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE,
                            flip_y ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                    }
                    if (strcmp(name, "sprAssassinNotice") != 0)
                        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                    C2D_DrawSprite(&sprite);
                    return true;
                }
            }
        }
        const float dx = cosf(angle * 0.01745329252f) * 15.0f;
        const float dy = -sinf(angle * 0.01745329252f) * 15.0f;
        /* Visible fallback if the atlas entry is unavailable. */
        C2D_DrawLine(sx, sy, C2D_Color32(225, 215, 190, 255), sx + dx, sy + dy,
            image_index > 0.0f ? C2D_Color32(255, 90, 70, 255) : C2D_Color32(130, 130, 145, 255),
            3.0f, 0.45f);
        return true;
    }
    return false;
}

static bool draw_enemy_sight(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Sniper/Draw_0.gml:4-14: sprLaserSight beam from rifle muzzle to Wall. */
        const float rad = angle * 0.01745329252f;
        const float ca = cosf(rad), sa = sinf(rad);
        const float muzzle_off = 10.0f * NT_WORLD_SCALE;
        const float mx = sx + ca * muzzle_off;
        const float my = sy - sa * muzzle_off;
        const float ray_len = (image_index > 10.0f ? (image_index - 10.0f) : 2.0f) * NT_WORLD_SCALE;
        if (g_char_sheet && nt_charselect_atlas.laser_sight_count &&
            nt_charselect_atlas.laser_sight_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite beam;
            C2D_SpriteFromSheet(&beam, g_char_sheet, nt_charselect_atlas.laser_sight_frame);
            if (beam.image.tex && beam.image.subtex && beam.image.subtex->width > 0) {
                const float w = (float)beam.image.subtex->width;
                C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                C2D_SpriteSetPos(&beam, mx, my);
                C2D_SpriteSetScale(&beam, ray_len / w, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&beam, -rad);
                C2D_DrawSprite(&beam);
                return true;
            }
        }
        C2D_DrawLine(mx, my, C2D_Color32(255, 65, 70, 245),
            mx + ca * ray_len, my - sa * ray_len,
            C2D_Color32(255, 45, 50, 230), 1.5f, 0.45f);
        return true;
    }
    return false;
}

static bool draw_enemy_explosion(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite sprite;
        if (atlas && g_sheet && atlas->sniper_explosion_count) {
            unsigned frame = (unsigned)floorf(angle * 9.2f);
            if (frame >= atlas->sniper_explosion_count) frame = atlas->sniper_explosion_count - 1u;
            C2D_SpriteFromSheet(&sprite, g_sheet, atlas->sniper_explosion_frame + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                    sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.3f, (4.0f + image_index * 12.0f) * NT_WORLD_SCALE,
            C2D_Color32(255, 150, 45, 180));
        C2D_DrawCircleSolid(sx, sy, 0.4f, (2.0f + image_index * 5.0f) * NT_WORLD_SCALE,
            C2D_Color32(255, 235, 170, 230));
    }
    return true;
    return false;
}

static bool draw_plasma_impact(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite sprite;
        if (atlas && g_sheet && atlas->plasma_impact_count) {
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= atlas->plasma_impact_count) frame = atlas->plasma_impact_count - 1u;
            C2D_SpriteFromSheet(&sprite, g_sheet, atlas->plasma_impact_frame + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, sx, sy);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        /* The visible fallback is also recorded by the asset pipeline. */
        C2D_DrawCircleSolid(sx, sy, 0.35f, 10.0f * NT_WORLD_SCALE,
            C2D_Color32(90, 235, 230, 200));
    }
    return true;
    return false;
}

static bool draw_enemy_slash(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite slash;
        if (atlas && g_sheet) {
            const unsigned frame = atlas->slash_projectile_count ?
                (unsigned)floorf(image_index) % atlas->slash_projectile_count : 0u;
            C2D_SpriteFromSheet(&slash, g_sheet, atlas->slash_projectile_frame + frame);
            if (slash.image.subtex) {
                C2D_SpriteSetCenter(&slash, 0.5f, 0.5f);
                C2D_SpriteSetPos(&slash, sx, sy);
                C2D_SpriteSetScale(&slash, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&slash, -angle * 0.01745329252f);
                C2D_DrawSprite(&slash);
                return true;
            }
        }
        C2D_DrawLine(sx - 5.0f, sy - 5.0f, C2D_Color32(255, 235, 205, 230),
            sx + 5.0f, sy + 5.0f, C2D_Color32(255, 120, 80, 60), 4.0f, 0.42f);
    }
    return true;
    return false;
}

static bool draw_floor_explosion(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->exploder_explo_count) {
            C2D_Sprite ex;
            unsigned frame = (unsigned)floorf(angle * (float)atlas->exploder_explo_count);
            if (frame >= atlas->exploder_explo_count) frame = atlas->exploder_explo_count - 1u;
            C2D_SpriteFromSheet(&ex, g_sheet, atlas->exploder_explo_frame + frame);
            if (ex.image.subtex) {
                C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ex, sx, sy);
                C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ex);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.35f, 3.0f + angle * 8.0f,
            C2D_Color32(110, 230, 120, 175));
        return true;
    }
    return false;
}

static bool draw_enemy_bullet1_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        C2D_Sprite sprite;
        if (atlas) {
            switch (kind) {
            case NT_GAME_DRAW_ENEMY_BULLET2: frame = atlas->enemy_projectile2_frame; count = atlas->enemy_projectile2_count; break;
            case NT_GAME_DRAW_ENEMY_BULLET3: frame = atlas->enemy_projectile3_frame; count = atlas->enemy_projectile3_count; break;
            case NT_GAME_DRAW_ENEMY_BULLET4: frame = atlas->enemy_projectile4_frame; count = atlas->enemy_projectile4_count; break;
            case NT_GAME_DRAW_FIRED_MAGGOT: frame = atlas->enemy_fired_maggot_frame; count = atlas->enemy_fired_maggot_count; break;
            case NT_GAME_DRAW_IDPD_BULLET: frame = atlas->enemy_idpd_bullet_frame; count = atlas->enemy_idpd_bullet_count; break;
            case NT_GAME_DRAW_POPO_SLUG: frame = atlas->enemy_popo_slug_frame; count = atlas->enemy_popo_slug_count; break;
            case NT_GAME_DRAW_POPO_PLASMA: frame = atlas->enemy_popo_plasma_frame; count = atlas->enemy_popo_plasma_count; break;
            case NT_GAME_DRAW_JOCK_ROCKET: frame = atlas->enemy_jock_rocket_frame; count = atlas->enemy_jock_rocket_count; break;
            case NT_GAME_DRAW_GOLD_ROCKET: frame = atlas->enemy_gold_rocket_frame; count = atlas->enemy_gold_rocket_count; break;
            case NT_GAME_DRAW_POPO_ROCKET: frame = atlas->enemy_popo_rocket_frame; count = atlas->enemy_popo_rocket_count; break;
            case NT_GAME_DRAW_FIREBALL: frame = atlas->enemy_fireball_frame; count = atlas->enemy_fireball_count; break;
            case NT_GAME_DRAW_GUARDIAN_BULLET: frame = atlas->enemy_guardian_bullet_frame; count = atlas->enemy_guardian_bullet_count; break;
            case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET: frame = atlas->enemy_explo_guardian_bullet_frame; count = atlas->enemy_explo_guardian_bullet_count; break;
            case NT_GAME_DRAW_ENEMY_LASER: frame = atlas->enemy_laser_frame; count = atlas->enemy_laser_count; break;
            case NT_GAME_DRAW_CAR_THROW: frame = atlas->enemy_car_throw_frame; count = atlas->enemy_car_throw_count; break;
            case NT_GAME_DRAW_RED_CAR_THROW:
                if (atlas->enemy_red_car_throw_count) {
                    frame = atlas->enemy_red_car_throw_frame;
                    count = atlas->enemy_red_car_throw_count;
                } else {
                    frame = atlas->enemy_car_throw_frame;
                    count = atlas->enemy_car_throw_count;
                }
                break;
            case NT_GAME_DRAW_POPO_SLASH: frame = atlas->enemy_popo_slash_frame; count = atlas->enemy_popo_slash_count; break;
            case NT_GAME_DRAW_POPO_SHIELD: frame = atlas->enemy_popo_shield_frame; count = atlas->enemy_popo_shield_count; break;
            case NT_GAME_DRAW_ELITE_SHIELD: frame = atlas->enemy_elite_shield_frame; count = atlas->enemy_elite_shield_count; break;
            case NT_GAME_DRAW_ELITE_FLAME: frame = NT_EXTRA_ELITE_FLAME_FRAME; count = NT_EXTRA_ELITE_FLAME_COUNT; break;
            case NT_GAME_DRAW_POPO_SHIELD_END: frame = NT_EXTRA_POPO_SHIELD_END_FRAME; count = NT_EXTRA_POPO_SHIELD_END_COUNT; break;
            case NT_GAME_DRAW_ELITE_SHIELD_END: frame = NT_EXTRA_ELITE_SHIELD_END_FRAME; count = NT_EXTRA_ELITE_SHIELD_END_COUNT; break;
            case NT_GAME_DRAW_PLAYER_BUBBLE: frame = NT_EXTRA_BUBBLE_FRAME; count = NT_EXTRA_BUBBLE_COUNT; break;
            case NT_GAME_DRAW_BUBBLE_POP: frame = NT_EXTRA_BUBBLE_POP_FRAME; count = NT_EXTRA_BUBBLE_POP_COUNT; break;
            case NT_GAME_DRAW_POPO_NADE: frame = atlas->popo_nade_frame; count = atlas->popo_nade_count; break;
            case NT_GAME_DRAW_ENEMY_FLAK: frame = NT_EXTRA_ENEMY_FLAK_FRAME; count = NT_EXTRA_ENEMY_FLAK_COUNT; break; /* every area (BuffGator lives outside the Sewers) */
            case NT_GAME_DRAW_BIG_GUARDIAN_BULLET: frame = atlas->big_guardian_bullet_frame; count = atlas->big_guardian_bullet_count; break;
            case NT_GAME_DRAW_INSPECTOR_CONTROL: frame = atlas->inspector_control_frame; count = atlas->inspector_control_count; break;
            case NT_GAME_DRAW_TRAP_FIRE: frame = atlas->trap_fire_frame; count = atlas->trap_fire_count; break;
            default: frame = atlas->enemy_projectile1_frame; count = atlas->enemy_projectile1_count; break;
            }
        }
        const C2D_SpriteSheet fx_sheet = (kind == NT_GAME_DRAW_ELITE_FLAME ||
            kind == NT_GAME_DRAW_POPO_SHIELD_END || kind == NT_GAME_DRAW_ELITE_SHIELD_END ||
            kind == NT_GAME_DRAW_PLAYER_BUBBLE || kind == NT_GAME_DRAW_BUBBLE_POP ||
            kind == NT_GAME_DRAW_ENEMY_FLAK) ?
            extra_sheet() : g_sheet;
        if (atlas && g_sheet && fx_sheet && count) {
            /* PopoShield/Other_7.gml:9-10: shield appear plays ONCE and holds on last frame (never loops!).
               2-frame bullets: frame 0 is spawn flash; frame 1 is the actual flying bullet! */
            const unsigned anim = (kind == NT_GAME_DRAW_POPO_NADE) ? 0u :
                ((kind == NT_GAME_DRAW_POPO_SHIELD || kind == NT_GAME_DRAW_ELITE_SHIELD ||
                  kind == NT_GAME_DRAW_POPO_SHIELD_END || kind == NT_GAME_DRAW_ELITE_SHIELD_END ||
                  kind == NT_GAME_DRAW_TRAP_FIRE) ?
                    ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u) :
                (count == 2u ? (image_index >= 1.0f ? 1u : 0u) :
                    ((unsigned)floorf(image_index) % count)));
            if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 30.0f &&
                atlas->idpd_portal_count) {
                /* PopoNade/Step_0.gml:1-6: surrounding blue IDPD warning ring before detonation! */
                C2D_Sprite ring;
                const unsigned rf = (unsigned)floorf(30.0f - image_index) % atlas->idpd_portal_count;
                C2D_SpriteFromSheet(&ring, g_sheet, atlas->idpd_portal_frame + rf);
                if (ring.image.subtex) {
                    C2D_SpriteSetCenter(&ring, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ring, sx, sy);
                    C2D_SpriteSetScale(&ring, 0.75f * NT_WORLD_SCALE, 0.75f * NT_WORLD_SCALE);
                    C2D_DrawSprite(&ring);
                }
            }
            C2D_SpriteFromSheet(&sprite, fx_sheet, frame + anim);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, sx, sy);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                if (kind != NT_GAME_DRAW_PLAYER_BUBBLE && kind != NT_GAME_DRAW_BUBBLE_POP &&
                    kind != NT_GAME_DRAW_POPO_SHIELD && kind != NT_GAME_DRAW_ELITE_SHIELD &&
                    kind != NT_GAME_DRAW_INSPECTOR_CONTROL && kind != NT_GAME_DRAW_POPO_NADE)
                    C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 20.0f) {
                    /* PopoNade/Create_0.gml:6 flash_at=20 + Grenade/Draw_0.gml:4-11 */
                    C2D_ImageTint tint;
                    const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                        C2D_Color32(15, 25, 45, 255) : C2D_Color32(255, 255, 255, 255);
                    C2D_PlainImageTint(&tint, c, 1.0f);
                    C2D_DrawSpriteTinted(&sprite, &tint);
                } else {
                    C2D_DrawSprite(&sprite);
                }
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f, C2D_Color32(255, 170, 80, 255));
        return true;
    }
    return false;
}

static bool draw_bullet_hit(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->bullet_hit_count) {
            C2D_Sprite impact;
            unsigned frame = (unsigned)floorf(angle);
            const float rotation = (angle - floorf(angle)) * 360.0f;
            if (frame >= atlas->bullet_hit_count) frame = atlas->bullet_hit_count - 1u;
            C2D_SpriteFromSheet(&impact, g_sheet, atlas->bullet_hit_frame + frame);
            if (impact.image.subtex) {
                C2D_SpriteSetPos(&impact,
                    sx - atlas->bullet_hit_origin_x * NT_WORLD_SCALE,
                    sy - atlas->bullet_hit_origin_y * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&impact, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&impact, -rotation * 0.01745329252f);
                C2D_DrawSprite(&impact);
            }
        }
        return true;
    }
    return false;
}

static bool draw_player(NtDrawArgs *self)
{
    const DrawContext *context = self->context;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtEntity *player = nt_game_player(&g_game);
        const NtAreaAtlas *atlas = current_atlas();
        const uint8_t body_skin = g_game.partner_in_turn ? g_coop_partner_skin : g_run_skin;
        const bool skinned = body_skin && g_skin_sheet &&
            g_game.player_race_id <= NT_RACE_ROGUE;
        const C2D_SpriteSheet body_sheet = skinned ? g_skin_sheet : g_char_sheet;
        /* Player/Other_4.gml: Rebel B puts the hood up in the Frozen City. */
        const bool hooded = skinned && g_game.player_race_id == NT_RACE_REBEL && g_game.current_area_id == 5;
        const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(
            (uint8_t)(g_game.player_race_id + (hooded ? 32u : skinned ? 16u : 0u)));
        const bool walking = player && fabsf(player->vx) + fabsf(player->vy) > 0.05f;
        /* The walk cycle of the host runs on a global counter; the partner's runs on its own frame index. */
        const unsigned walk_phase = g_game.partner_in_turn ? (unsigned)floorf(image_index) : g_player_walk_frame;
        C2D_Sprite body;
        bool body_ready = false;
        float norm_aim = fmodf(angle, 360.0f);
        if (norm_aim < 0.0f) norm_aim += 360.0f;
        const bool weapon_back = norm_aim > 0.0f && norm_aim < 180.0f;
        if (state == NT_GAME_STATE_DEAD && !(g_game.players[0].active && g_game.players[0].headless)) {
            /* The countdown starts at this mutant's own length (longer ones wrapped around and froze). */
            const NtPlayableCharacter *dc = nt_playable_character_by_id(g_game.player_race_id);
            const unsigned total = dc ? dc->dead_ticks : nt_base_character.death_animation_ticks;
            const unsigned elapsed = total > g_game.player_death_animation_ticks ?
                total - g_game.player_death_animation_ticks : 0u;
            unsigned frame = (unsigned)((float)elapsed * 0.4f);
            if (body_sheet && cspr && cspr->dead_count) {
                if (frame >= cspr->dead_count) frame = cspr->dead_count - 1u;
                C2D_SpriteFromSheet(&body, body_sheet, cspr->dead_frame + frame);
                body_ready = body.image.subtex != NULL;
            } else if (atlas && g_sheet && atlas->player_dead_count) {
                if (frame >= atlas->player_dead_count) frame = atlas->player_dead_count - 1u;
                C2D_SpriteFromSheet(&body, g_sheet, atlas->player_dead_frame + frame);
                body_ready = body.image.subtex != NULL;
            }
            if (body_ready) {
                C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
                C2D_SpriteSetPos(&body, sx, sy);
                C2D_SpriteSetScale(&body, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&body);
                return true;
            }
        }
        if (atlas && g_sheet && !g_game.portal_sucking) {
            const float pfacing = (norm_aim > 90.0f && norm_aim < 270.0f) ? -1.0f : 1.0f;
            const NtWeaponData *cur_w = nt_game_current_weapon(&g_game);
            /* Player/Draw_0.gml:69-83: red laser sight for ALL Ammo.Bolts weapons except Disc Gun (26/100)! */
            if (cur_w && cur_w->ammo_type == 3u && cur_w->id != 18u && player) {
                const float lrad = angle * 0.01745329252f;
                const float ldx = cosf(lrad), ldy = -sinf(lrad);
                float dist = 0.0f;
                while (dist < 2000.0f) {
                    const float wx = player->x + ldx * dist;
                    const float wy = player->y + ldy * dist;
                    if (g_world_tiles_ready && !g_debug_map_mode &&
                        nt_world_sub_is_wall(&g_world_tiles, (int)floorf(wx / 16.0f), (int)floorf(wy / 16.0f)))
                        break;
                    dist += 4.0f;
                }
                C2D_DrawLine(sx, sy, C2D_Color32(255, 45, 45, 180),
                    sx + ldx * dist * NT_WORLD_SCALE, sy + ldy * dist * NT_WORLD_SCALE,
                    C2D_Color32(255, 45, 45, 180), 1.5f, 0.12f);
            }
            draw_player_back_weapon(sx, sy, pfacing, atlas);
        }
        /* Steroids holds the second gun 4 px higher, behind the body. */
        if (atlas && g_sheet && g_game.player_race_id == NT_RACE_STEROIDS &&
            !g_game.portal_sucking && nt_game_secondary_weapon(&g_game))
            draw_held_weapon(nt_game_secondary_weapon(&g_game), sx, sy - 4.0f * NT_WORLD_SCALE,
                angle, atlas, g_game.secondary_recoil, true);
        if (atlas && g_sheet && weapon_back && state != NT_GAME_STATE_GHOST) draw_player_weapon(sx, sy, angle, atlas);
        if (body_sheet && cspr) {
            if ((state == NT_GAME_STATE_HURT || state == NT_GAME_STATE_GHOST) && cspr->hurt_count) {
                unsigned frame = (unsigned)image_index;
                if (state == NT_GAME_STATE_GHOST) frame %= cspr->hurt_count; /* a fallen ally loops its hurt frames */
                else if (frame >= cspr->hurt_count) frame = cspr->hurt_count - 1u;
                C2D_SpriteFromSheet(&body, body_sheet, cspr->hurt_frame + frame);
                body_ready = body.image.subtex != NULL;
            } else if (walking && cspr->walk_count) {
                C2D_SpriteFromSheet(&body, body_sheet,
                    cspr->walk_frame + (walk_phase % cspr->walk_count));
                body_ready = body.image.subtex != NULL;
            } else if (cspr->idle_count) {
                C2D_SpriteFromSheet(&body, body_sheet,
                    cspr->idle_frame + ((unsigned)floorf(image_index) % cspr->idle_count));
                body_ready = body.image.subtex != NULL;
            }
        }
        if (!body_ready) {
            if (state == NT_GAME_STATE_HURT && atlas && g_sheet && atlas->player_hurt_count) {
                unsigned frame = (unsigned)image_index;
                if (frame >= atlas->player_hurt_count) frame = atlas->player_hurt_count - 1u;
                C2D_SpriteFromSheet(&body, g_sheet, atlas->player_hurt_frame + frame);
                body_ready = true;
            } else if (walking && atlas && atlas->player_walk_count) {
                const unsigned frame = atlas->player_walk_frame +
                    walk_phase % atlas->player_walk_count;
                C2D_SpriteFromSheet(&body, g_sheet, frame);
                body_ready = true;
            } else if (g_player_ready) {
                body = g_player_sprite;
                body_ready = true;
            }
        }
        if (g_char_sheet && g_game.players[0].active && g_game.players[0].headless &&
            nt_ability_atlas.chicken_hl_idle_count) {
            unsigned f0 = nt_ability_atlas.chicken_hl_idle_frame;
            unsigned fc = nt_ability_atlas.chicken_hl_idle_count;
            unsigned fi = (unsigned)floorf(g_enemy_anim_accum) % fc;
            if (state == NT_GAME_STATE_HURT && nt_ability_atlas.chicken_hl_hurt_count) {
                f0 = nt_ability_atlas.chicken_hl_hurt_frame;
                fc = nt_ability_atlas.chicken_hl_hurt_count;
                fi = (unsigned)floorf(image_index);
                if (fi >= fc) fi = fc - 1u;
            } else if (walking && nt_ability_atlas.chicken_hl_walk_count) {
                f0 = nt_ability_atlas.chicken_hl_walk_frame;
                fc = nt_ability_atlas.chicken_hl_walk_count;
                fi = g_player_walk_frame % fc;
            }
            if (f0 + fi < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_SpriteFromSheet(&body, g_char_sheet, f0 + fi);
                body_ready = body.image.subtex != NULL;
            }
        }
        if (body_ready) {
            C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
            C2D_SpriteSetPos(&body, sx, sy);
            C2D_SpriteSetScale(&body, norm_aim > 90.0f && norm_aim < 270.0f ? -1.0f : 1.0f, 1.0f);
            if (g_game.portal_sucking)
                C2D_SpriteSetRotation(&body, -g_game.portal_entry_rotation * 0.01745329252f);
            else if (g_game.players[0].active && g_game.players[0].roll_ticks > 0u)
                C2D_SpriteSetRotation(&body, g_game.players[0].roll_angle * 0.01745329252f);
            if (state == NT_GAME_STATE_GHOST) { /* Player/Step_0.gml: image_alpha = 0.5 while waiting for a revive */
                C2D_ImageTint ghost_tint;
                C2D_AlphaImageTint(&ghost_tint, 0.5f);
                C2D_DrawSpriteTinted(&body, &ghost_tint);
            } else {
                C2D_DrawSprite(&body);
            }
        } else {
            C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
                C2D_Color32(70, 200, 255, 255));
        }
        if (atlas && g_sheet && !weapon_back && !g_game.portal_sucking && state != NT_GAME_STATE_GHOST)
            draw_player_weapon(sx, sy, angle, atlas);
        draw_weapon_swap(sx, sy, angle);
        /* Player mutation sprites & FX (SubTopCont/Draw_0.gml:60-73, StrongSpiritRefill, HammerHead, GammaGuts, etc.) */
        if (g_mutation_sheet && !g_game.portal_sucking) {
            const size_t mcnt = C2D_SpriteSheetCount(g_mutation_sheet);
            size_t fi;
            /* Strong Spirit halo (SubTopCont/Draw_0.gml:61-68) */
            if (nt_game_has_mutation(&g_game, NT_MUT_STRONG_SPIRIT) &&
                (g_game.strong_spirit_ready || g_game.strong_spirit_index < 8.0f) &&
                nt_mutation_atlas.strong_spirit_count) {
                unsigned sf = (unsigned)floorf(g_game.strong_spirit_index);
                if (sf >= nt_mutation_atlas.strong_spirit_count) sf = nt_mutation_atlas.strong_spirit_count - 1u;
                if ((unsigned)(nt_mutation_atlas.strong_spirit_frame + sf) < mcnt) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.strong_spirit_frame + sf);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy + (-2.0f + sinf(g_game.strong_spirit_anim)) * NT_WORLD_SCALE);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            /* GammaGuts/Draw_0: a faint additive aura that stays on the mutant. */
            if (nt_game_has_mutation(&g_game, NT_MUT_GAMMA_GUTS) && nt_mutation_atlas.gamma_guts_count) {
                const unsigned gf = nt_mutation_atlas.gamma_guts_frame +
                    (unsigned)g_enemy_anim_accum % nt_mutation_atlas.gamma_guts_count;
                if (gf < mcnt) draw_gamma(gf, sx, sy, 0.1f);
            }
            /* Hammerhead charging aura while pushing against a wall (SubTopCont/Draw_0.gml:70-72) */
            if (nt_game_has_mutation(&g_game, NT_MUT_HAMMERHEAD) &&
                g_game.hammerhead_charges > 0u && g_game.hammerhead_hold > 0.0f &&
                nt_mutation_atlas.hammer_head_near_count) {
                unsigned hf = ((unsigned)(g_game.hammerhead_hold * 0.4f)) % nt_mutation_atlas.hammer_head_near_count;
                if ((unsigned)(nt_mutation_atlas.hammer_head_near_frame + hf) < mcnt) {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.hammer_head_near_frame + hf);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            /* Transient player/world mutation proc FX */
            for (fi = 0; fi < NT_GAME_PLAYER_FX_CAPACITY; ++fi) {
                const NtPlayerFx *fx = &g_game.player_fx[fi];
                unsigned base = 0u, cnt = 0u, fr;
                float fxsx, fxsy;
                if (fx->kind == NT_PFX_NONE) continue;
                switch (fx->kind) {
                    case NT_PFX_STRONG_SPIRIT_REFILL: base = nt_mutation_atlas.strong_spirit_refill_frame; cnt = nt_mutation_atlas.strong_spirit_refill_count; break;
                    case NT_PFX_HAMMERHEAD:           base = nt_mutation_atlas.hammer_head_frame; cnt = nt_mutation_atlas.hammer_head_count; break;
                    case NT_PFX_GAMMA_BLAST:          base = nt_mutation_atlas.gamma_blast_frame; cnt = nt_mutation_atlas.gamma_blast_count; break;
                    case NT_PFX_BLOODLUST:            base = nt_mutation_atlas.blood_lust_frame; cnt = nt_mutation_atlas.blood_lust_count; break;
                    case NT_PFX_SHARP_TEETH:          base = nt_mutation_atlas.sharp_teeth_frame; cnt = nt_mutation_atlas.sharp_teeth_count; break;
                    case NT_PFX_RECYCLE_GLAND:        base = nt_mutation_atlas.recycle_gland_frame; cnt = nt_mutation_atlas.recycle_gland_count; break;
                    case NT_PFX_LUCKY_SHOT:           base = nt_mutation_atlas.lucky_shot_frame; cnt = nt_mutation_atlas.lucky_shot_count; break;
                    case NT_PFX_RABBIT_PAW:           base = nt_mutation_atlas.rabbit_paw_frame; cnt = nt_mutation_atlas.rabbit_paw_count; break;
                    case NT_PFX_IMPACT_WRISTS:        base = nt_mutation_atlas.impact_wrists_frame; cnt = nt_mutation_atlas.impact_wrists_count; break;
                    default: break;
                }
                if (!cnt) continue;
                fr = (unsigned)floorf(fx->frame);
                if (fr >= cnt) fr = cnt - 1u;
                if (base + fr >= mcnt) continue;
                fxsx = fx->follow_player ? sx : (fx->x * NT_WORLD_SCALE - context->camera_x);
                fxsy = fx->follow_player ? sy : (fx->y * NT_WORLD_SCALE - context->camera_y);
                if (fx->kind == NT_PFX_GAMMA_BLAST) {
                    draw_gamma(base + fr, fxsx, fxsy, 0.2f);
                    continue;
                }
                {
                    C2D_Sprite sp;
                    C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + fr);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, fxsx, fxsy);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_player_proj(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet && name) {
        size_t pi;
        const NtWeaponAtlasEntry *pe = NULL;
        for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
            if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, name) == 0) {
                pe = &nt_proj_atlas_entries[pi];
                break;
            }
        }
        if (pe && pe->count && pe->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite pr;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= pe->count) frame = frame % pe->count;
            C2D_SpriteFromSheet(&pr, g_weapon_sheet, pe->frame + frame);
            if (pr.image.subtex) {
                C2D_SpriteSetCenter(&pr, 0.5f, 0.5f);
                C2D_SpriteSetPos(&pr, sx, sy);
                C2D_SpriteSetScale(&pr, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&pr, -angle * 0.01745329252f);
                C2D_DrawSprite(&pr);
            }
        }
    }
    return true;
    return false;
}

static bool draw_smoke_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet) {
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_SMOKE) { base = nt_weapon_fx_atlas.smoke_frame; count = nt_weapon_fx_atlas.smoke_count; }
        else if (kind == NT_GAME_DRAW_BOLT_TRAIL) { base = nt_weapon_fx_atlas.bolt_trail_frame; count = nt_weapon_fx_atlas.bolt_trail_count; }
        else if (kind == NT_GAME_DRAW_PLASMA_TRAIL) { base = nt_weapon_fx_atlas.plasma_trail_frame; count = nt_weapon_fx_atlas.plasma_trail_count; }
        else if (kind == NT_GAME_DRAW_DUST) { base = nt_weapon_fx_atlas.dust_frame; count = nt_weapon_fx_atlas.dust_count; }
        else if (kind == NT_GAME_DRAW_MELEE_HIT_WALL) { base = nt_weapon_fx_atlas.melee_hit_wall_frame; count = nt_weapon_fx_atlas.melee_hit_wall_count; }
        else if (kind == NT_GAME_DRAW_DEFLECT) { base = nt_weapon_fx_atlas.deflect_frame; count = nt_weapon_fx_atlas.deflect_count; }
        else if (kind == NT_GAME_DRAW_FEATHER) { base = nt_weapon_fx_atlas.feather_frame; count = nt_weapon_fx_atlas.feather_count; }
        else if (kind == NT_GAME_DRAW_LEAF) { base = nt_weapon_fx_atlas.leaf_frame; count = nt_weapon_fx_atlas.leaf_count; }
        else if (kind == NT_GAME_DRAW_SHOT_SHELL) { base = nt_weapon_fx_atlas.shot_shell_frame; count = nt_weapon_fx_atlas.shot_shell_count; }
        if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite fx;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= count) frame = count - 1u;
            C2D_SpriteFromSheet(&fx, g_weapon_sheet, base + frame);
            if (fx.image.subtex) {
                C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                C2D_SpriteSetPos(&fx, sx, sy);
                C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                C2D_DrawSprite(&fx);
            }
        }
    }
    return true;
    return false;
}

static bool draw_pickup_fade(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->pickup_fade_count) {
            C2D_Sprite fade;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= atlas->pickup_fade_count) frame = atlas->pickup_fade_count - 1u;
            C2D_SpriteFromSheet(&fade, g_sheet, atlas->pickup_fade_frame + frame);
            if (fade.image.subtex) {
                C2D_SpriteSetPos(&fade, sx - 8.0f * NT_WORLD_SCALE,
                    sy - 8.0f * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fade);
            }
        }
        return true;
    }
    return false;
}

static bool draw_bullet(NtDrawArgs *self)
{
    const C2D_Sprite *source = self->source;
    bool ready = self->ready;
    source = &g_bullet1_sprite; ready = g_bullet1_ready;
    { self->source = source; self->ready = ready; return false; }
    self->source = source; self->ready = ready;
    return false;
}

static bool draw_pellet(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    const C2D_Sprite *source = self->source;
    bool ready = self->ready;
    if (state == NT_GAME_STATE_FADE) {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->bullet2_disappear_count) {
            C2D_Sprite fade;
            unsigned frame = (unsigned)image_index;
            if (frame >= atlas->bullet2_disappear_count)
                frame = atlas->bullet2_disappear_count - 1u;
            C2D_SpriteFromSheet(&fade, g_sheet, atlas->bullet2_disappear_frame + frame);
            if (fade.image.subtex) {
                C2D_SpriteSetCenter(&fade, 0.5f, 0.5f);
                C2D_SpriteSetPos(&fade, sx, sy);
                C2D_SpriteSetRotation(&fade, -angle * 0.01745329252f);
                C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fade);
                { self->source = source; self->ready = ready; return true; }
            }
        }
    }
    source = &g_bullet2_sprite; ready = g_bullet2_ready;
    { self->source = source; self->ready = ready; return false; }
    self->source = source; self->ready = ready;
    return false;
}

static bool draw_heavy_shell(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet && nt_weapon_fx_atlas.heavy_shell_count) {
        C2D_Sprite hs;
        C2D_SpriteFromSheet(&hs, g_weapon_sheet, nt_weapon_fx_atlas.heavy_shell_frame);
        if (hs.image.subtex) {
            C2D_SpriteSetCenter(&hs, 0.5f, 0.5f);
            C2D_SpriteSetPos(&hs, sx, sy);
            C2D_SpriteSetScale(&hs, NT_WORLD_SCALE, NT_WORLD_SCALE);
            C2D_SpriteSetRotation(&hs, angle * 0.01745329252f);
            C2D_DrawSprite(&hs);
        }
    }
    return true;
    return false;
}

static bool draw_shell(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite casing;
        if (atlas && g_sheet && atlas->shell_casing_count) {
            C2D_SpriteFromSheet(&casing, g_sheet, atlas->shell_casing_frame);
            if (casing.image.subtex) {
                C2D_SpriteSetPos(&casing,
                    sx - atlas->shell_casing_origin_x,
                    sy - atlas->shell_casing_origin_y);
                C2D_SpriteSetRotation(&casing, angle * 0.01745329252f);
                C2D_DrawSprite(&casing);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 1.5f, C2D_Color32(225, 110, 60, 255));
    }
    return true;
    return false;
}

static bool draw_bolt_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite projectile;
        unsigned frame = !atlas ? 0u :
            (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_frame :
            kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_frame :
            kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_frame :
            kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_frame : atlas->slash_projectile_frame);
        const unsigned count = !atlas ? 0u :
            (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_count :
            kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_count :
            kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_count :
            kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_count : atlas->slash_projectile_count);
        if (atlas && g_sheet) {
            const float pscale = (kind == NT_GAME_DRAW_PLASMA && image_index > 0.2f) ?
                image_index * NT_WORLD_SCALE : NT_WORLD_SCALE;
            if (count > 1u && kind != NT_GAME_DRAW_GRENADE && kind != NT_GAME_DRAW_PLASMA)
                frame += (unsigned)floorf(image_index) % count;
            else if (kind == NT_GAME_DRAW_PLASMA && count > 1u)
                frame += ((unsigned)g_enemy_anim_accum & 1u); /* PlasmaBall/Create_0.gml:11 animate 0..1 */
            C2D_SpriteFromSheet(&projectile, g_sheet, frame);
            if (projectile.image.subtex) {
                C2D_SpriteSetCenter(&projectile, 0.5f, 0.5f);
                C2D_SpriteSetPos(&projectile, sx, sy);
                C2D_SpriteSetScale(&projectile, pscale, pscale);
                C2D_SpriteSetRotation(&projectile, -angle * 0.01745329252f);
                if (kind == NT_GAME_DRAW_GRENADE && image_index > 0.0f && image_index <= 10.0f) {
                    /* Grenade/Create_0.gml:12 flash_at=10 + Grenade/Draw_0.gml:4-11 */
                    C2D_ImageTint tint;
                    const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                        C2D_Color32(15, 15, 15, 255) : C2D_Color32(255, 255, 255, 255);
                    C2D_PlainImageTint(&tint, c, 1.0f);
                    C2D_DrawSpriteTinted(&projectile, &tint);
                } else {
                    C2D_DrawSprite(&projectile);
                }
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f * NT_WORLD_SCALE,
            kind == NT_GAME_DRAW_GRENADE ? C2D_Color32(240, 125, 60, 255) :
            kind == NT_GAME_DRAW_PLASMA ? C2D_Color32(70, 235, 230, 255) :
            kind == NT_GAME_DRAW_SLASH ? C2D_Color32(245, 245, 245, 255) :
            C2D_Color32(225, 205, 140, 255));
        return true;
    }
    return false;
}

static bool draw_pickup(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (name && strcmp(name, "Health") == 0) {
            if (atlas && g_sheet && atlas->pickup_health_count) {
                C2D_Sprite pickup;
                unsigned frame = atlas->pickup_health_count ?
                    (unsigned)floorf(image_index) % atlas->pickup_health_count : 0u;
                C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_health_frame + frame);
                if (pickup.image.subtex) {
                    C2D_SpriteSetPos(&pickup, sx - atlas->pickup_health_origin_x,
                        sy - atlas->pickup_health_origin_y);
                    C2D_DrawSprite(&pickup);
                    return true;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(90, 235, 125, 255));
            return true;
        }
        if (name && strcmp(name, "CursedAmmo") == 0) {
            draw_extra_at(NT_EXTRA_CURSED_AMMO_FRAME +
                (unsigned)image_index % NT_EXTRA_CURSED_AMMO_COUNT, sx, sy, 5.0f, 5.0f);
            return true;
        }
        if (name && strcmp(name, "Ammo") == 0) {
            if (atlas && g_sheet && atlas->pickup_ammo_count) {
                C2D_Sprite pickup;
                unsigned frame = atlas->pickup_ammo_count ?
                    (unsigned)floorf(image_index) % atlas->pickup_ammo_count : 0u;
                C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_ammo_frame + frame);
                if (pickup.image.subtex) {
                    C2D_SpriteSetPos(&pickup, sx - atlas->pickup_ammo_origin_x,
                        sy - atlas->pickup_ammo_origin_y);
                    C2D_DrawSprite(&pickup);
                    return true;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(255, 210, 70, 255));
            return true;
        }
        {
            const NtWeaponAtlasEntry *wentry = name ? nt_weapon_atlas_find_sprite(name) : NULL;
            if (g_weapon_sheet && wentry && wentry->count &&
                wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite gun;
                const unsigned anim = (unsigned)floorf(image_index) % wentry->count;
                C2D_SpriteFromSheet(&gun, g_weapon_sheet, wentry->frame + anim);
                if (gun.image.subtex) {
                    C2D_SpriteSetCenter(&gun,
                        gun.image.subtex->width ? (float)wentry->origin_x / gun.image.subtex->width : 0.5f,
                        gun.image.subtex->height ? (float)wentry->origin_y / gun.image.subtex->height : 0.5f);
                    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                    /* WepPickup/Draw_0.gml:12-17: 1px white outline during glint while ammo==true */
                    if (state == NT_GAME_STATE_FIRE && image_index > 1.0f && wentry->count > 1u) {
                        C2D_Sprite out_sp;
                        C2D_ImageTint wt;
                        C2D_SpriteFromSheet(&out_sp, g_weapon_sheet, wentry->frame + 1u);
                        if (out_sp.image.subtex) {
                            C2D_SpriteSetCenter(&out_sp,
                                out_sp.image.subtex->width ? (float)wentry->origin_x / out_sp.image.subtex->width : 0.5f,
                                out_sp.image.subtex->height ? (float)wentry->origin_y / out_sp.image.subtex->height : 0.5f);
                            C2D_SpriteSetScale(&out_sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&out_sp, -angle * 0.01745329252f);
                            C2D_PlainImageTint(&wt, C2D_Color32(255, 255, 255, 255), 1.0f);
                            C2D_SpriteSetPos(&out_sp, sx - 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx + 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx, sy - 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx, sy + 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                        }
                    }
                    C2D_SpriteSetPos(&gun, sx, sy);
                    C2D_DrawSprite(&gun);
                    return true;
                }
            }
        }
        {
            unsigned frame = atlas ? atlas->revolver_frame : 0u;
            unsigned count = atlas ? atlas->revolver_count : 0u;
            int16_t ox = atlas ? atlas->revolver_origin_x : 0;
            int16_t oy = atlas ? atlas->revolver_origin_y : 0;
            if (atlas && name) {
                if (strcmp(name, "sprMachinegun") == 0) { frame = atlas->machinegun_frame; count = atlas->machinegun_count; ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y; }
                else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y; }
                else if (strcmp(name, "sprCrossbow") == 0) { frame = atlas->crossbow_frame; count = atlas->crossbow_count; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y; }
                else if (strcmp(name, "sprNader") == 0) { frame = atlas->grenade_launcher_frame; count = atlas->grenade_launcher_count; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y; }
                else if (strcmp(name, "sprPlasmaGun") == 0) { frame = atlas->plasma_gun_frame; count = atlas->plasma_gun_count; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y; }
                else if (strcmp(name, "sprShovel") == 0) { frame = atlas->shovel_frame; count = atlas->shovel_count; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y; }
            }
            if (atlas && g_sheet && count) {
                C2D_Sprite gun;
                const unsigned anim = (unsigned)floorf(image_index) % count;
                C2D_SpriteFromSheet(&gun, g_sheet, frame + anim);
                if (gun.image.subtex) {
                    C2D_SpriteSetCenter(&gun,
                        gun.image.subtex->width ? (float)ox / gun.image.subtex->width : 0.5f,
                        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
                    C2D_SpriteSetPos(&gun, sx, sy);
                    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                    C2D_DrawSprite(&gun);
                    return true;
                }
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 7.0f, C2D_Color32(255, 220, 120, 255));
    }
    return true;
    return false;
}

static bool draw_chest(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int16_t ox = 8, oy = 8;
        if (name && strcmp(name, "RogueChest") == 0 && g_char_sheet &&
            nt_ability_atlas.rogue_chest_count &&
            nt_ability_atlas.rogue_chest_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_char_sheet,
                nt_ability_atlas.rogue_chest_frame +
                ((unsigned)floorf(image_index) % nt_ability_atlas.rogue_chest_count));
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "IDPDChest") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_IDPD_CHEST_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GiantAmmoChest") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_GIANT_AMMO_CHEST_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GoldChest") == 0 && g_weapon_sheet &&
            nt_weapon_fx_atlas.gold_chest_count &&
            nt_weapon_fx_atlas.gold_chest_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_weapon_sheet,
                nt_weapon_fx_atlas.gold_chest_frame +
                ((unsigned)floorf(image_index) % nt_weapon_fx_atlas.gold_chest_count));
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChest") == 0 && current_area_id() == 101) {
            if (strcmp(name, "WeaponChest") == 0) { /* WeaponChest/Create_0.gml */
                draw_extra_at(NT_EXTRA_CLAM_CHEST_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_CLAM_CHEST_COUNT,
                    sx, sy, 16.0f, 16.0f);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChest") == 0 && g_game.player_race_id == NT_RACE_STEROIDS &&
            nt_game_has_ultra(&g_game, NT_RACE_STEROIDS, 1u)) {
            if (strcmp(name, "WeaponChest") == 0) { /* WeaponChest/Create_0.gml */
                draw_extra_at(NT_EXTRA_ULTRA_CHEST_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_ULTRA_CHEST_COUNT,
                    sx, sy, 12.0f, 12.0f);
                return true;
            }
        }
        if (atlas && name) {
            if (strcmp(name, "WeaponChest") == 0) { frame = atlas->chest_weapon_frame; count = atlas->chest_weapon_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
            else if (strcmp(name, "BigWeaponChest") == 0) { frame = atlas->chest_weapon_big_frame; count = atlas->chest_weapon_big_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
            else if (strcmp(name, "CursedChest") == 0) { frame = atlas->chest_cursed_frame; count = atlas->chest_cursed_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
            else if (strcmp(name, "CursedBigChest") == 0) { frame = atlas->chest_cursed_big_frame; count = atlas->chest_cursed_big_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
            else if (strcmp(name, "AmmoChest") == 0) { frame = atlas->chest_ammo_frame; count = atlas->chest_ammo_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
            else if (strcmp(name, "AmmoChestMystery") == 0) { frame = atlas->chest_ammo_mystery_frame; count = atlas->chest_ammo_mystery_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
            else if (strcmp(name, "HealthChest") == 0) { frame = atlas->chest_health_frame; count = atlas->chest_health_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
            else if (strcmp(name, "GiantWeaponChest") == 0) { frame = atlas->chest_giant_weapon_frame; count = atlas->chest_giant_weapon_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
        }
        if (atlas && g_sheet && count) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_sheet, frame + ((unsigned)floorf(image_index) % count));
            if (chest.image.subtex) {
                C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                    sy - oy * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
            name && strstr(name, "Weapon") ? C2D_Color32(185, 130, 65, 255) :
            (name && strstr(name, "Ammo") ? C2D_Color32(210, 185, 70, 255) :
                C2D_Color32(190, 70, 80, 255)));
    }
    return true;
    return false;
}

static bool draw_chest_open(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int16_t ox = 8, oy = 8;
        if (name && strcmp(name, "RogueChestOpen") == 0 && g_char_sheet &&
            nt_ability_atlas.rogue_chest_open_count &&
            nt_ability_atlas.rogue_chest_open_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_char_sheet, nt_ability_atlas.rogue_chest_open_frame);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "IDPDChestOpen") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_IDPD_CHEST_OPEN_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GiantAmmoChestOpen") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_GIANT_AMMO_CHEST_OPEN_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GoldChestOpen") == 0 && g_weapon_sheet &&
            nt_weapon_fx_atlas.gold_chest_open_count &&
            nt_weapon_fx_atlas.gold_chest_open_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_weapon_sheet, nt_weapon_fx_atlas.gold_chest_open_frame);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChestOpen") == 0 && current_area_id() == 101) {
            draw_extra_at(NT_EXTRA_CLAM_CHEST_OPEN_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_CLAM_CHEST_OPEN_COUNT,
                sx, sy, 16.0f, 16.0f);
            return true;
        }
        if (name && strcmp(name, "WeaponChestOpen") == 0 && g_game.player_race_id == NT_RACE_STEROIDS &&
            nt_game_has_ultra(&g_game, NT_RACE_STEROIDS, 1u)) {
            draw_extra_at(NT_EXTRA_ULTRA_CHEST_OPEN_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_ULTRA_CHEST_OPEN_COUNT,
                sx, sy, 12.0f, 12.0f);
            return true;
        }
        if (atlas && name) {
            if (strcmp(name, "WeaponChestOpen") == 0) { frame = atlas->chest_weapon_open_frame; count = atlas->chest_weapon_open_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
            else if (strcmp(name, "BigWeaponChestOpen") == 0) { frame = atlas->chest_weapon_big_open_frame; count = atlas->chest_weapon_big_open_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
            else if (strcmp(name, "CursedChestOpen") == 0) { frame = atlas->chest_cursed_open_frame; count = atlas->chest_cursed_open_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
            else if (strcmp(name, "CursedBigChestOpen") == 0) { frame = atlas->chest_cursed_big_open_frame; count = atlas->chest_cursed_big_open_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
            else if (strcmp(name, "AmmoChestOpen") == 0) { frame = atlas->chest_ammo_open_frame; count = atlas->chest_ammo_open_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
            else if (strcmp(name, "AmmoChestMysteryOpen") == 0) { frame = atlas->chest_ammo_mystery_open_frame; count = atlas->chest_ammo_mystery_open_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
            else if (strcmp(name, "HealthChestOpen") == 0) { frame = atlas->chest_health_open_frame; count = atlas->chest_health_open_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
            else if (strcmp(name, "GiantWeaponChestOpen") == 0) { frame = atlas->chest_giant_weapon_open_frame; count = atlas->chest_giant_weapon_open_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
        }
        if (atlas && g_sheet && count) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_sheet,
                frame + ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u));
            if (chest.image.subtex) {
                C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                    sy - oy * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
            C2D_Color32(235, 210, 150, 220));
    }
    return true;
    return false;
}

static bool draw_chest_fx_open(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->chest_fx_open_count) {
            C2D_Sprite fx;
            unsigned f = (unsigned)floorf(image_index);
            if (f >= atlas->chest_fx_open_count) f = atlas->chest_fx_open_count - 1u;
            C2D_SpriteFromSheet(&fx, g_sheet, atlas->chest_fx_open_frame + f);
            if (fx.image.subtex) {
                C2D_SpriteSetPos(&fx, sx - atlas->chest_fx_open_origin_x * NT_WORLD_SCALE,
                    sy - atlas->chest_fx_open_origin_y * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fx);
                return true;
            }
        }
    }
    return true;
    return false;
}

static bool draw_revive_circle(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->revive_circle_count) {
            C2D_Sprite rc;
            unsigned f = (unsigned)floorf(image_index) % atlas->revive_circle_count;
            C2D_SpriteFromSheet(&rc, g_sheet, atlas->revive_circle_frame + f);
            if (rc.image.subtex) {
                C2D_SpriteSetCenter(&rc, 0.5f, 0.5f);
                C2D_SpriteSetPos(&rc, sx, sy);
                C2D_SpriteSetScale(&rc, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&rc);
                return true;
            }
        }
        /* Red Necromancer summoning circle fallback when outside Area 6. */
        C2D_DrawCircleSolid(sx, sy, 0.25f, 16.0f * NT_WORLD_SCALE, C2D_Color32(220, 15, 50, 125));
        C2D_DrawCircleSolid(sx, sy, 0.26f, 10.0f * NT_WORLD_SCALE, C2D_Color32(255, 60, 80, 180));
        return true;
    }
    return false;
}

static bool draw_rad_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_mutation_sheet) {
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_RAD) { base = nt_mutation_atlas.rad_frame; count = nt_mutation_atlas.rad_count; }
        else if (kind == NT_GAME_DRAW_BIG_RAD) { base = nt_mutation_atlas.big_rad_frame; count = nt_mutation_atlas.big_rad_count; }
        else if (kind == NT_GAME_DRAW_LEVEL_UP) { base = nt_mutation_atlas.level_up_frame; count = nt_mutation_atlas.level_up_count; }
        else if (kind == NT_GAME_DRAW_RAD_EAT) {
            const bool big = name && strcmp(name, "BigRadEat") == 0;
            const bool plut = (state == NT_GAME_STATE_FIRE);
            if (big && plut) { base = nt_mutation_atlas.eat_big_rad_plut_frame; count = nt_mutation_atlas.eat_big_rad_plut_count; }
            else if (big) { base = nt_mutation_atlas.eat_big_rad_frame; count = nt_mutation_atlas.eat_big_rad_count; }
            else if (plut) { base = nt_mutation_atlas.eat_rad_plut_frame; count = nt_mutation_atlas.eat_rad_plut_count; }
            else { base = nt_mutation_atlas.eat_rad_frame; count = nt_mutation_atlas.eat_rad_count; }
        }
        if (count && base < C2D_SpriteSheetCount(g_mutation_sheet)) {
            C2D_Sprite sp;
            unsigned frame = (unsigned)floorf(image_index);
            if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD) frame %= count;
            else if (frame >= count) frame = count - 1u;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + frame);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, sx, sy);
                C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD)
                    C2D_SpriteSetRotationDegrees(&sp, -angle);
                C2D_DrawSprite(&sp);
            }
        }
    }
    return true;
    return false;
}

static bool draw_small_explosion_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet) {
        unsigned base = 0u, count = 0u, frame;
        if (kind == NT_GAME_DRAW_SMALL_EXPLOSION) { base = nt_weapon_fx_atlas.small_explosion_frame; count = nt_weapon_fx_atlas.small_explosion_count; }
        else if (kind == NT_GAME_DRAW_GREEN_EXPLOSION) { base = nt_weapon_fx_atlas.green_explosion_frame; count = nt_weapon_fx_atlas.green_explosion_count; }
        else if (kind == NT_GAME_DRAW_MEAT_EXPLOSION) { base = nt_weapon_fx_atlas.meat_explosion_frame; count = nt_weapon_fx_atlas.meat_explosion_count; }
        else { base = nt_weapon_fx_atlas.blood_streak_frame; count = nt_weapon_fx_atlas.blood_streak_count; }
        if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite sp;
            frame = (unsigned)floorf(image_index);
            if (frame >= count) frame = count - 1u;
            if (base + frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_SpriteFromSheet(&sp, g_weapon_sheet, base + frame);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, sx, sy);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    if (kind == NT_GAME_DRAW_BLOOD_STREAK)
                        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
                    C2D_DrawSprite(&sp);
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_big_guardian_bullet(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(1, THRONE_BIGBALL, BFX_LOOP(THRONE_BIGBALL, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_lh_bouncer(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = (float)(g_enemy_anim_accum * 4.5);
    BFX(3, HUNTER_BOUNCER, 1u % NT_BFX_HUNTER_BOUNCER_COUNT, sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_mom_ball(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    BFX(4, MOM_BALL, BFX_LOOP(MOM_BALL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_win(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    const unsigned f = (unsigned)image_index;
    if (!name) return true;
    if (strcmp(name, "Die") == 0) BFX(10, WIN_DIE, BFX_ONCE(WIN_DIE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Wait") == 0) BFX(10, WIN_WAIT, BFX_LOOP(WIN_WAIT, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Collapse") == 0) BFX(10, WIN_COLLAPSE, BFX_ONCE(WIN_COLLAPSE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgIdle") == 0) BFX(10, WIN_MSGIDLE, BFX_LOOP(WIN_MSGIDLE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgSigh") == 0) BFX(10, WIN_MSGSIGH, BFX_ONCE(WIN_MSGSIGH, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgWalk") == 0) BFX(10, WIN_MSGWALK, BFX_LOOP(WIN_MSGWALK, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "DeskTurn") == 0) BFX(10, WIN_DESK_TURN, BFX_ONCE(WIN_DESK_TURN, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Tv") == 0) { /* drawn above the walls, see draw_deferred_tv */
        g_deferred_tv_frame = (int)f;
        g_deferred_tv_x = sx;
        g_deferred_tv_y = sy;
    } else
        draw_win_seat(g_game.player_race_id, strcmp(name, "GoSit") == 0, f, sx, sy);
    return true;
}
    return false;
}

static bool draw_throne2_prop(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name && strcmp(name, "Pipes") == 0) {
        BFX(2, ACTIVATE_PIPES, 0u, sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && strcmp(name, "CampfireOff") == 0) {
        /* scrCampfireMenuCreate: in dead mode `instance_destroy(LogMenu, false)` removes the lit log. */
        BFX(6, CAMP2_OFF, 0u, sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    switch ((unsigned)image_index) { /* sprMutant<race>Dead, last frame */
#define DEAD(n) case n: BFX(6, CAMP2_DEAD##n, NT_BFX_CAMP2_DEAD##n##_COUNT - 1u, sx, sy, 1.0f, 1.0f, false); break
        DEAD(1); DEAD(2); DEAD(3); DEAD(4); DEAD(5); DEAD(6);
        DEAD(7); DEAD(8); DEAD(9); DEAD(10); DEAD(11); DEAD(12);
#undef DEAD
        default: break;
    }
    return true;
    return false;
}

static bool draw_nothing2_appear(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    unsigned f = (unsigned)image_index;
    if (f >= NT_BFX_APPEAR_ALL_COUNT) f = NT_BFX_APPEAR_ALL_COUNT - 1u;
    draw_bfx(f < 14u ? 8u : 9u, f < 14u ? f : f - 14u, sx, sy, (float)NT_BFX_APPEAR_ALL_OX,
        (float)NT_BFX_APPEAR_ALL_OY, 1.0f, 1.0f, false);
    return true;
}
    return false;
}

static bool draw_throne2_ball(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_BALL, BFX_LOOP(NOTHING2_BALL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_guardian_spawn(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_GSPAWN, BFX_ONCE(NOTHING2_GSPAWN, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_frog_heal(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(4, MOM_HEAL, BFX_ONCE(MOM_HEAL, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_acid_streak(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = -angle;
    BFX(4, MOM_ACID, BFX_ONCE(MOM_ACID, image_index), sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_big_guardian_spawn(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_BIGSPAWN, BFX_ONCE(NOTHING2_BIGSPAWN, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_throne_volley(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = -angle; /* Nothing/Alarm_2.gml: image_angle = direction */
    BFX(1, THRONE_VOLLEY, BFX_LOOP(THRONE_VOLLEY, image_index), sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_boss(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name && (unsigned)state == 31u && strcmp(name, "ScrapBoss") == 0) {
        BFX(5, DOG_EXPLODE, BFX_LOOP(DOG_EXPLODE, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "FrogQueen") == 0) {
        BFX(4, MOM_DYING, BFX_ONCE(MOM_DYING, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && strcmp(name, "Nothing2") == 0) {
        unsigned a;
        for (a = 8u; a <= 9u; ++a) /* the appear sheets are only needed once */
            if (g_bfx_sheet[a]) { C2D_SpriteSheetFree(g_bfx_sheet[a]); g_bfx_sheet[a] = NULL; }
        if ((unsigned)state == 3u)
            BFX(7, NOTHING2_DEATH, BFX_LOOP(NOTHING2_DEATH, image_index), sx, sy, 1.0f, 1.0f, false);
        else if ((unsigned)state == 2u)
            BFX(7, NOTHING2_HURT, BFX_LOOP(NOTHING2_HURT, image_index), sx, sy, 1.0f, 1.0f, false);
        else
            BFX(7, NOTHING2_IDLE, BFX_LOOP(NOTHING2_IDLE, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "Nothing") == 0) {
        draw_throne(sx, sy, (unsigned)state, image_index);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "TechnoMancer") == 0) {
        draw_technomancer(sx, sy, (unsigned)state, image_index);
        return true;
    }
    if (name) {
        const NtBossData *bd = nt_boss_by_gml_name(name);
        const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
        C2D_SpriteSheet bsheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
        if (ba && bsheet) {
            const bool white = (unsigned)state >= 40u; /* Van hit flash */
            const unsigned slot = (unsigned)state % 40u;
            unsigned base = ba->idle_frame, count = ba->idle_count;
            int16_t ox = ba->idle_origin_x, oy = ba->idle_origin_y;
            if (slot == 3u && ba->dead_count) {
                base = ba->dead_frame; count = ba->dead_count;
                ox = ba->dead_origin_x; oy = ba->dead_origin_y;
            } else if (slot == 8u && nt_boss_fx_atlas.sleep_hurt_count) {
                base = nt_boss_fx_atlas.sleep_hurt_frame; count = nt_boss_fx_atlas.sleep_hurt_count;
            } else if ((slot == 2u || slot == 30u) && ba->hurt_count) {
                base = ba->hurt_frame; count = ba->hurt_count;
                ox = ba->hurt_origin_x; oy = ba->hurt_origin_y;
            } else if (slot == 4u && ba->fire_count) {
                base = ba->fire_frame; count = ba->fire_count;
            } else if (slot == 5u && ba->sp1_count) {
                base = ba->sp1_frame; count = ba->sp1_count;
            } else if (slot == 6u && ba->sp2_count) {
                base = ba->sp2_frame; count = ba->sp2_count;
            } else if (slot == 7u && ba->sp3_count) {
                base = ba->sp3_frame; count = ba->sp3_count;
            } else if (slot == 9u && ba->gun_count) {
                base = ba->gun_frame; count = ba->gun_count;
            } else if (slot == 1u && ba->walk_count) {
                base = ba->walk_frame; count = ba->walk_count;
                ox = ba->walk_origin_x; oy = ba->walk_origin_y;
            }
            if (count > 0u) {
                unsigned f = (unsigned)floorf(image_index);
                if (slot == 3u) {
                    if (f >= count) f = count - 1u;
                } else {
                    f = f % count;
                }
                if (base + f < C2D_SpriteSheetCount(bsheet)) {
                    C2D_Sprite bsp;
                    C2D_SpriteFromSheet(&bsp, bsheet, base + f);
                    if (bsp.image.subtex && bsp.image.subtex->width && bsp.image.subtex->height) {
                        const float flip_x = slot != 30u && angle >= 90.0f && angle <= 270.0f ?
                            -NT_WORLD_SCALE : NT_WORLD_SCALE;
                        C2D_SpriteSetPos(&bsp, sx, sy);
                        C2D_SpriteSetScale(&bsp, flip_x, NT_WORLD_SCALE);
                        sprite_origin_pivot(&bsp, (float)ox, (float)oy, flip_x, NT_WORLD_SCALE);
                        if (slot == 30u) C2D_SpriteRotateDegrees(&bsp, -angle); /* GML turns CCW */
                        if (white) {
                            C2D_ImageTint tint;
                            C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, 255), 1.0f);
                            C2D_DrawSpriteTinted(&bsp, &tint);
                        } else {
                            C2D_DrawSprite(&bsp);
                        }
                        ++g_sprites_drawn_frame;
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_boss_gun(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name) {
        C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
        const NtBossData *bd = nt_boss_by_gml_name(name);
        const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
        if (g1sheet && ba && ba->gun_count && ba->gun_frame < C2D_SpriteSheetCount(g1sheet)) {
            C2D_Sprite gsp;
            C2D_SpriteFromSheet(&gsp, g1sheet, ba->gun_frame);
            if (gsp.image.subtex && gsp.image.subtex->width && gsp.image.subtex->height) {
                C2D_SpriteSetCenter(&gsp,
                    (float)ba->gun_origin_x / (float)gsp.image.subtex->width,
                    (float)ba->gun_origin_y / (float)gsp.image.subtex->height);
                C2D_SpriteSetPos(&gsp, sx, sy);
                C2D_SpriteSetScale(&gsp, NT_WORLD_SCALE, image_index < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&gsp, -angle * 0.01745329252f);
                C2D_DrawSprite(&gsp);
                ++g_sprites_drawn_frame;
            }
        }
    }
    return true;
    return false;
}

static bool draw_yung_cuz(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        unsigned base = NT_EXTRA_CUZ_IDLE_FRAME, cnt = NT_EXTRA_CUZ_IDLE_COUNT;
        C2D_SpriteSheet sheet = extra_sheet();
        if (strcmp(name, "sprCuzHorn") == 0) { base = NT_EXTRA_CUZ_HORN_FRAME; cnt = NT_EXTRA_CUZ_HORN_COUNT; }
        else if (strcmp(name, "sprCuzCry") == 0) { base = NT_EXTRA_CUZ_CRY_FRAME; cnt = NT_EXTRA_CUZ_CRY_COUNT; }
        else if (strcmp(name, "sprCuzInteract") == 0) { base = NT_EXTRA_CUZ_HEYA_FRAME; cnt = NT_EXTRA_CUZ_HEYA_COUNT; }
        else if (strcmp(name, "sprCuzInteractFrom") == 0) { base = NT_EXTRA_CUZ_FROM_FRAME; cnt = NT_EXTRA_CUZ_FROM_COUNT; }
        else if (strcmp(name, "sprCuzInteractTo") == 0) { base = NT_EXTRA_CUZ_TO_FRAME; cnt = NT_EXTRA_CUZ_TO_COUNT; }
        /* VenuzCouch/Create_0.gml: the second cousin (Y.V.) games at x - 12, 33 px left of
           Y.C., whenever the player is not Y.V. */
        if (sheet && g_game.cuz_mirrored) {
            C2D_Sprite yv;
            C2D_SpriteFromSheet(&yv, sheet, NT_EXTRA_YV_GAMING_FRAME +
                (unsigned)(g_game.run_ticks * 2u / 5u) % NT_EXTRA_YV_GAMING_COUNT);
            if (yv.image.subtex) {
                C2D_SpriteSetCenter(&yv, 0.5f, 0.5f);
                C2D_SpriteSetPos(&yv, sx - 33.0f * NT_WORLD_SCALE, sy);
                C2D_SpriteSetScale(&yv, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&yv);
                ++g_sprites_drawn_frame;
            }
        }
        if (sheet && cnt) {
            C2D_Sprite csp;
            C2D_SpriteFromSheet(&csp, sheet, base + (unsigned)floorf(image_index) % cnt);
            C2D_SpriteSetCenter(&csp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&csp, sx, sy);
            C2D_SpriteSetScale(&csp, angle > 90.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
                NT_WORLD_SCALE);
            C2D_DrawSprite(&csp);
            ++g_sprites_drawn_frame;
        }
    }
    return true;
    return false;
}

static bool draw_van_flame(NtDrawArgs *self) /* BlueFlame: sprBlueFlame, origin (4,6), image_speed 0.4 */
{
    draw_extra_at(NT_EXTRA_BLUE_FLAME_FRAME + (unsigned)(g_enemy_anim_accum * 0.4f) % NT_EXTRA_BLUE_FLAME_COUNT,
        self->sx, self->sy, 4.0f, 6.0f);
    return true;
}

static bool draw_boss_blue_fire_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (kind == NT_GAME_DRAW_BIGDOG_MISSILE) { /* ScrapBossMissile/Draw_0: body + trail */
        g_bfx_rotation = -angle;
        BFX(5, DOG_TRAIL, BFX_LOOP(DOG_TRAIL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
        if (image_index < 0.0f)
            BFX(5, DOG_HURT, BFX_LOOP(DOG_HURT, -image_index - 1.0f), sx, sy, 1.0f, 1.0f, false);
        g_bfx_rotation = 0.0f;
        if (image_index < 0.0f) return true;
    }
    {
        C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
        if (g1sheet) {
            const unsigned base = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                nt_boss_fx_atlas.blue_fire_frame : nt_boss_fx_atlas.bigdog_missile_frame;
            const unsigned cnt = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                nt_boss_fx_atlas.blue_fire_count : nt_boss_fx_atlas.bigdog_missile_count;
            if (cnt > 0u) {
                const unsigned f = (unsigned)floorf(image_index) % cnt;
                if (base + f < C2D_SpriteSheetCount(g1sheet)) {
                    C2D_Sprite fx;
                    C2D_SpriteFromSheet(&fx, g1sheet, base + f);
                    if (fx.image.subtex) {
                        C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&fx, sx, sy);
                        C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                        C2D_DrawSprite(&fx);
                        ++g_sprites_drawn_frame;
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_crystal_shield_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_char_sheet) {
        const size_t ccnt = C2D_SpriteSheetCount(g_char_sheet);
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD) {
            if (state == NT_GAME_STATE_FADE) { base = nt_ability_atlas.shield_dis_frame; count = nt_ability_atlas.shield_dis_count; }
            else { base = nt_ability_atlas.shield_frame; count = nt_ability_atlas.shield_count; }
        } else if (kind == NT_GAME_DRAW_MIND_POWER) { base = nt_ability_atlas.mind_power_frame; count = nt_ability_atlas.mind_power_count; }
        else if (kind == NT_GAME_DRAW_ROBOT_EAT) { base = nt_ability_atlas.robot_eat_frame; count = nt_ability_atlas.robot_eat_count; }
        else if (kind == NT_GAME_DRAW_MONEY_FX) { base = nt_ability_atlas.money_frame; count = nt_ability_atlas.money_count; }
        else if (kind == NT_GAME_DRAW_TANGLE_KILL) { base = nt_ability_atlas.tangle_kill_frame; count = nt_ability_atlas.tangle_kill_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_AMMO) { base = nt_ability_atlas.rogue_ammo_frame; count = nt_ability_atlas.rogue_ammo_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) { base = nt_ability_atlas.rogue_explo_frame; count = nt_ability_atlas.rogue_explo_count; }
        else if (kind == NT_GAME_DRAW_TANGLE_SEED) { base = nt_ability_atlas.tangle_seed_frame; count = nt_ability_atlas.tangle_seed_count; }
        else if (kind == NT_GAME_DRAW_TANGLE) { base = nt_ability_atlas.tangle_frame; count = nt_ability_atlas.tangle_count; }
        else if (kind == NT_GAME_DRAW_ALLY) {
            if (state == NT_GAME_STATE_TELL && nt_ability_atlas.ally_appear_count) {
                base = nt_ability_atlas.ally_appear_frame; count = nt_ability_atlas.ally_appear_count;
            } else if (state == NT_GAME_STATE_HURT && nt_ability_atlas.ally_hurt_count) {
                base = nt_ability_atlas.ally_hurt_frame; count = nt_ability_atlas.ally_hurt_count;
            } else if (state == NT_GAME_STATE_WALK && nt_ability_atlas.ally_walk_count) {
                base = nt_ability_atlas.ally_walk_frame; count = nt_ability_atlas.ally_walk_count;
            } else {
                base = nt_ability_atlas.ally_idle_frame; count = nt_ability_atlas.ally_idle_count;
            }
        }
        else if (kind == NT_GAME_DRAW_ALLY_GUN) { base = nt_ability_atlas.ally_gun_frame; count = nt_ability_atlas.ally_gun_count; }
        else if (kind == NT_GAME_DRAW_ALLY_DAMAGE) { base = nt_ability_atlas.ally_dmg_frame; count = nt_ability_atlas.ally_dmg_count; }
        else if (kind == NT_GAME_DRAW_ALLY_BULLET) { base = nt_ability_atlas.ally_bullet_frame; count = nt_ability_atlas.ally_bullet_count; }
        else if (kind == NT_GAME_DRAW_HORROR_BULLET) { base = nt_ability_atlas.horror_bullet_frame; count = nt_ability_atlas.horror_bullet_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_STRIKE) { base = nt_ability_atlas.rogue_strike_frame; count = nt_ability_atlas.rogue_strike_count; }
        if (count > 0u) {
            unsigned f = (unsigned)floorf(image_index);
            /* Tangle/Other_7.gml:1-2: stops on last frame (no loop!). */
            if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD || kind == NT_GAME_DRAW_ROBOT_EAT ||
                kind == NT_GAME_DRAW_ROGUE_EXPLOSION || kind == NT_GAME_DRAW_TANGLE ||
                kind == NT_GAME_DRAW_ALLY_DAMAGE) {
                if (f >= count) f = count - 1u;
            } else {
                f = f % count;
            }
            if (base + f < ccnt) {
                C2D_Sprite ab;
                C2D_SpriteFromSheet(&ab, g_char_sheet, base + f);
                if (ab.image.subtex) {
                    C2D_SpriteSetCenter(&ab, 0.5f, 0.5f);
                    {
                        float draw_x = sx;
                        /* CrystalShield/Draw_0.gml:38: shake horizontally when time >= 28 before expiring! */
                        if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD && state != NT_GAME_STATE_FADE &&
                            g_game.players[0].active && g_game.players[0].shield_active &&
                            g_game.players[0].shield_time >= 38.0f) {
                            const float amp = ((g_game.players[0].shield_time - 36.0f) / 14.0f) * NT_WORLD_SCALE;
                            const int phase = ((int)(g_enemy_anim_accum * 19.0f) % 3) - 1;
                            draw_x += (float)phase * amp;
                        }
                        C2D_SpriteSetPos(&ab, draw_x, sy);
                    }
                    if (kind == NT_GAME_DRAW_ALLY || kind == NT_GAME_DRAW_ALLY_GUN) {
                        float na = fmodf(angle, 360.0f);
                        if (na < 0.0f) na += 360.0f;
                        const bool flip = na > 90.0f && na < 270.0f;
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE,
                            (kind == NT_GAME_DRAW_ALLY_GUN && flip) ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                        if (kind == NT_GAME_DRAW_ALLY && flip)
                            C2D_SpriteSetScale(&ab, -NT_WORLD_SCALE, NT_WORLD_SCALE);
                    } else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) {
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE * 1.35f, NT_WORLD_SCALE * 1.35f);
                    } else {
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    }
                    if (kind == NT_GAME_DRAW_ALLY_BULLET || kind == NT_GAME_DRAW_HORROR_BULLET ||
                        kind == NT_GAME_DRAW_ROGUE_STRIKE || kind == NT_GAME_DRAW_ALLY_GUN) {
                        C2D_SpriteSetRotation(&ab, -angle * 0.01745329252f);
                    }
                    C2D_DrawSprite(&ab);
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_zap_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    /* Lightning/Draw_0.gml, LightningSpawn, LightningHit */
    unsigned frame = 0u, count = 0u;
    float cx = 0.5f, xs = NT_WORLD_SCALE, ys = NT_WORLD_SCALE, rot = 0.0f;
    C2D_Sprite sp;
    if (!g_weapon_sheet) return true;
    if (kind == NT_GAME_DRAW_ZAP) {
        size_t pi;
        for (pi = 0; pi < nt_proj_atlas_count; ++pi)
            if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLightning") == 0) {
                frame = nt_proj_atlas_entries[pi].frame;
                count = nt_proj_atlas_entries[pi].count;
                break;
            }
    } else if (kind == NT_GAME_DRAW_ZAP_SPAWN) {
        frame = nt_weapon_fx_atlas.lightning_spawn_frame;
        count = nt_weapon_fx_atlas.lightning_spawn_count;
    } else {
        frame = nt_weapon_fx_atlas.lightning_hit_frame;
        count = nt_weapon_fx_atlas.lightning_hit_count;
    }
    if (!count) return true;
    frame += (unsigned)image_index % count;
    if (frame >= C2D_SpriteSheetCount(g_weapon_sheet)) return true;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, frame);
    if (!sp.image.subtex || !sp.image.subtex->width) return true;
    if (kind == NT_GAME_DRAW_ZAP) {
        /* state = segment length; yscale = (1 + random(1.5)) / 2 */
        cx = 0.0f;
        xs = (float)state * NT_WORLD_SCALE / (float)sp.image.subtex->width;
        ys *= (1.0f + (float)(rand() % 150) * 0.01f) * 0.5f;
        rot = -angle * 0.01745329252f;
    } else if (kind == NT_GAME_DRAW_ZAP_SPAWN) rot = -angle * 0.01745329252f;
    C2D_SpriteSetCenter(&sp, cx, 0.5f);
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, xs, ys);
    C2D_SpriteSetRotation(&sp, rot);
    C2D_DrawSprite(&sp);
    if (kind == NT_GAME_DRAW_ZAP) draw_beam_glow(sp);
    return true;
}
    return false;
}

static bool draw_enemy_zap(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    const NtAreaAtlas *atlas = current_atlas();
    C2D_Sprite sp;
    if (!atlas || !g_sheet || !atlas->enemy_lightning_count) return true;
    C2D_SpriteFromSheet(&sp, g_sheet, atlas->enemy_lightning_frame +
        (unsigned)image_index % atlas->enemy_lightning_count);
    if (!sp.image.subtex || !sp.image.subtex->width) return true;
    C2D_SpriteSetCenter(&sp, 0.0f, 0.5f);
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, (float)state * NT_WORLD_SCALE / (float)sp.image.subtex->width,
        (1.0f + (float)(rand() % 150) * 0.01f) * 0.5f * NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
    C2D_DrawSprite(&sp);
    draw_beam_glow(sp);
    return true;
}
    return false;
}

static bool draw_disc_trail(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_DISC_TRAIL_FRAME + (unsigned)image_index % NT_EXTRA_DISC_TRAIL_COUNT,
        sx, sy, 6.0f, 6.0f);
    return true;
    return false;
}

static bool draw_laser_brain(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_LASER_BRAIN_FRAME + (unsigned)image_index % NT_EXTRA_LASER_BRAIN_COUNT,
        sx, sy, 8.0f, 8.0f);
    return true;
    return false;
}

static bool draw_impact(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
#define NT_HIT(n, o) { NT_EXTRA_##n##_FRAME, NT_EXTRA_##n##_COUNT, o }
        static const struct { unsigned first, count; float origin; } hit[11] = {
            NT_HIT(HIT_SHELL, 8.0f), NT_HIT(HIT_HEAVY, 12.0f), NT_HIT(HIT_ULTRA, 12.0f),
            NT_HIT(HIT_ULTRASHELL, 8.0f), NT_HIT(HIT_SLUG, 16.0f), NT_HIT(HIT_HEAVYSLUG, 24.0f),
            NT_HIT(HIT_SUPERFLAK, 24.0f), NT_HIT(HIT_IDPD, 8.0f), NT_HIT(HIT_SCORPION, 12.0f),
            NT_HIT(FADE_SLUG, 12.0f), NT_HIT(FADE_HEAVYSLUG, 16.0f)};
#undef NT_HIT
        const unsigned code = (unsigned)image_index, v = code / 100u;
        unsigned frame = code % 100u;
        C2D_Sprite sp;
        if (v < 1u || v > 11u || !extra_sheet()) return true;
        if (frame >= hit[v - 1u].count) frame = hit[v - 1u].count - 1u;
        C2D_SpriteFromSheet(&sp, extra_sheet(), hit[v - 1u].first + frame);
        if (!sp.image.subtex || !sp.image.subtex->width) return true;
        C2D_SpriteSetCenter(&sp, hit[v - 1u].origin / (float)sp.image.subtex->width,
            hit[v - 1u].origin / (float)sp.image.subtex->height);
        C2D_SpriteSetPos(&sp, sx, sy);
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
        C2D_DrawSprite(&sp);
    }
    return true;
    return false;
}

static bool draw_inspector_control(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* Inspector/Draw_0.gml:4: sprInspectorControl 32x32 origin (16,23), any area */
    draw_extra_at(NT_EXTRA_INSPECTOR_CONTROL_FRAME + (unsigned)image_index % NT_EXTRA_INSPECTOR_CONTROL_COUNT,
        sx, sy, 16.0f, 23.0f);
    return true;
    return false;
}

static bool draw_heal_fx(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* HealFX: sprHealFX 16x20 origin (8,10), once, rising */
    draw_extra_at(NT_EXTRA_HEAL_FX_FRAME + ((unsigned)image_index < NT_EXTRA_HEAL_FX_COUNT ?
        (unsigned)image_index : NT_EXTRA_HEAL_FX_COUNT - 1u), sx, sy, 8.0f, 10.0f);
    return true;
    return false;
}

static bool draw_laser_spark(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* LaserCharge/Create_0: image_index = random(4), image_speed = 0 */
    draw_extra_at(NT_EXTRA_LASER_CHARGE_FRAME + (unsigned)image_index % NT_EXTRA_LASER_CHARGE_COUNT,
        sx, sy, 3.0f, 3.0f);
    return true;
    return false;
}

static bool draw_throw_hit(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* ThrowHit/Create_0: image_angle = random_angle */
    {
        C2D_Sprite sp;
        unsigned frame = (unsigned)image_index;
        if (!extra_sheet()) return true;
        if (frame >= NT_EXTRA_THROW_HIT_COUNT) frame = NT_EXTRA_THROW_HIT_COUNT - 1u;
        C2D_SpriteFromSheet(&sp, extra_sheet(), NT_EXTRA_THROW_HIT_FRAME + frame);
        if (!sp.image.subtex || !sp.image.subtex->width) return true;
        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sp, sx, sy);
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
        C2D_DrawSprite(&sp);
    }
    return true;
    return false;
}

static bool draw_curse(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_CURSE_FRAME + (unsigned)image_index % NT_EXTRA_CURSE_COUNT,
        sx, sy, 4.0f, 4.0f);
    return true;
    return false;
}

static bool draw_crown(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Idle and walk of crowns 2..13 are packed back to back from CROWN2_IDLE. */
        static const unsigned first[12][2] = {
#define NT_CROWN_PAIR(n) { NT_EXTRA_CROWN##n##_IDLE_FRAME, NT_EXTRA_CROWN##n##_WALK_FRAME }
            NT_CROWN_PAIR(2), NT_CROWN_PAIR(3), NT_CROWN_PAIR(4), NT_CROWN_PAIR(5),
            NT_CROWN_PAIR(6), NT_CROWN_PAIR(7), NT_CROWN_PAIR(8), NT_CROWN_PAIR(9),
            NT_CROWN_PAIR(10), NT_CROWN_PAIR(11), NT_CROWN_PAIR(12), NT_CROWN_PAIR(13)
#undef NT_CROWN_PAIR
        };
        const unsigned id = (unsigned)angle;
        const bool walk = state == NT_GAME_STATE_WALK;
        if (id < 2u || id > 13u) return true;
        draw_extra_at(first[id - 2u][walk ? 1 : 0] +
            (walk ? (unsigned)image_index % NT_EXTRA_CROWN2_WALK_COUNT : 0u),
            sx, sy, 8.0f, 8.0f);
    }
    return true;
    return false;
}

static bool draw_gold_sparkle(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_GOLD_SPARKLE_FRAME +
        (unsigned)image_index % NT_EXTRA_GOLD_SPARKLE_COUNT, sx, sy, 8.0f, 8.0f);
    return true;
    return false;
}

static bool draw_laser_charge(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    /* LaserCannon: sprPlasmaBall growing from 0.2 by 0.02 a frame. */
    size_t pi;
    for (pi = 0; pi < nt_proj_atlas_count; ++pi)
        if (g_weapon_sheet && strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprPlasmaBall") == 0) {
            C2D_Sprite sp;
            C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_proj_atlas_entries[pi].frame);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, sx, sy);
                C2D_SpriteSetScale(&sp, image_index * NT_WORLD_SCALE, image_index * NT_WORLD_SCALE);
                C2D_DrawSprite(&sp);
            }
            break;
        }
    return true;
}
    return false;
}

static bool draw_player_laser_beam(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Laser/Create_0.gml:14-15 + Draw_0.gml:4-6: sprLaserStart + sprLaser (1.2x or 1.6x w/ Laser Brain) + sprLaserEnd */
        const float len = image_index * NT_WORLD_SCALE;
        const float rad = angle * 0.01745329252f;
        if (g_weapon_sheet && len > 1.0f) {
            const size_t wcnt = C2D_SpriteSheetCount(g_weapon_sheet);
            size_t pi;
            const NtWeaponAtlasEntry *pe = NULL;
            for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
                if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLaser") == 0) {
                    pe = &nt_proj_atlas_entries[pi];
                    break;
                }
            }
            if (pe && pe->count && pe->frame < wcnt) {
                C2D_Sprite beam;
                C2D_SpriteFromSheet(&beam, g_weapon_sheet, pe->frame);
                if (beam.image.subtex && beam.image.subtex->width) {
                    const float lb = nt_game_has_mutation(&g_game, NT_MUT_LASER_BRAIN) ? 0.15f : 0.05f;
                    /* Laser/Step_0.gml: image_yscale 1.2 (1.6) - 0.25 per frame */
                    const float thick = fmaxf(0.1f, 0.25f * (float)state - lb) * NT_WORLD_SCALE;
                    C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&beam, sx, sy);
                    C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                    C2D_SpriteSetRotation(&beam, -rad);
                    C2D_DrawSprite(&beam);
                    draw_beam_glow(beam);
                }
            }
            if (nt_weapon_fx_atlas.laser_start_count && nt_weapon_fx_atlas.laser_start_frame < wcnt) {
                C2D_Sprite sp;
                unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_start_count;
                if (nt_weapon_fx_atlas.laser_start_frame + f < wcnt) {
                    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_start_frame + f);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&sp, -rad);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            if (nt_weapon_fx_atlas.laser_end_count && nt_weapon_fx_atlas.laser_end_frame < wcnt) {
                C2D_Sprite sp;
                unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_end_count;
                if (nt_weapon_fx_atlas.laser_end_frame + f < wcnt) {
                    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_end_frame + f);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx + cosf(rad) * len, sy - sinf(rad) * len);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&sp, -rad);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_enemy_laser_beam(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Laser/Step_0.gml:4-8: sprEnemyLaser stretched along raycast length! */
        const NtAreaAtlas *atlas = current_atlas();
        const float len = image_index * NT_WORLD_SCALE;
        const float cr = angle * 0.01745329252f;
        /* Laser/Draw_0.gml: spr_start at the origin, spr_end at the impact. */
        draw_extra_at(NT_EXTRA_ELASER_START_FRAME, sx, sy, 6.0f, 6.0f);
        draw_extra_at(NT_EXTRA_ELASER_END_FRAME, sx + cosf(cr) * len, sy - sinf(cr) * len,
            8.0f, 8.0f);
        if (atlas && g_sheet && atlas->enemy_laser_count && len > 1.0f) {
            C2D_Sprite beam;
            C2D_SpriteFromSheet(&beam, g_sheet, atlas->enemy_laser_frame);
            if (beam.image.subtex && beam.image.subtex->width) {
                const float thick = fmaxf(0.35f, (float)state * 0.22f) * NT_WORLD_SCALE;
                C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                C2D_SpriteSetPos(&beam, sx, sy);
                C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                C2D_SpriteSetRotation(&beam, -angle * 0.01745329252f);
                C2D_DrawSprite(&beam);
                draw_beam_glow(beam);
                return true;
            }
        }
        {
            const float rad = angle * 0.01745329252f;
            const float ex = sx + cosf(rad) * len;
            const float ey = sy - sinf(rad) * len;
            const float w = fmaxf(1.2f, (float)state * 1.1f);
            C2D_DrawLine(sx, sy, C2D_Color32(255, 50, 90, 235),
                ex, ey, C2D_Color32(255, 50, 90, 235), w + 2.0f, 0.46f);
            C2D_DrawLine(sx, sy, C2D_Color32(255, 235, 245, 255),
                ex, ey, C2D_Color32(255, 235, 245, 255), fmaxf(1.0f, w * 0.45f), 0.47f);
        }
        return true;
    }
    return false;
}

static bool draw_enemy_lightning(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* LightningCrystal/Alarm_2.gml: jagged multi-segment sprLightning chain! */
        const NtAreaAtlas *atlas = current_atlas();
        const float rad = angle * 0.01745329252f;
        const float dx = cosf(rad), dy = -sinf(rad);
        const float px = -dy, py = dx;
        const int segs = 10;
        const float step_len = (image_index * NT_WORLD_SCALE) / (float)segs;
        float cx = sx, cy = sy;
        int s;
        for (s = 1; s <= segs; ++s) {
            const float hash = sinf((float)(s * 37 + (int)state * 13) + angle);
            const float jitter = (s == segs) ? 0.0f : hash * 10.0f;
            const float nx = sx + dx * step_len * (float)s + px * jitter;
            const float ny = sy + dy * step_len * (float)s + py * jitter;
            if (atlas && g_sheet && atlas->enemy_lightning_count) {
                C2D_Sprite bolt;
                const float seg_d = hypotf(nx - cx, ny - cy);
                const float seg_a = atan2f(ny - cy, nx - cx);
                C2D_SpriteFromSheet(&bolt, g_sheet, atlas->enemy_lightning_frame +
                    ((unsigned)(s + (int)state) % atlas->enemy_lightning_count));
                if (bolt.image.subtex && bolt.image.subtex->width) {
                    C2D_SpriteSetCenter(&bolt, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&bolt, cx, cy);
                    C2D_SpriteSetScale(&bolt, seg_d / (float)bolt.image.subtex->width, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&bolt, seg_a);
                    C2D_DrawSprite(&bolt);
                    draw_beam_glow(bolt);
                }
            } else {
                C2D_DrawLine(cx, cy, C2D_Color32(80, 195, 255, 240),
                    nx, ny, C2D_Color32(80, 195, 255, 240), 3.6f, 0.46f);
                C2D_DrawLine(cx, cy, C2D_Color32(240, 252, 255, 255),
                    nx, ny, C2D_Color32(240, 252, 255, 255), 1.6f, 0.47f);
            }
            cx = nx; cy = ny;
        }
        return true;
    }
    return false;
}

static bool draw_raven_flight(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Defer flying Ravens to Layer 4d (after WallTop) so they fly cleanly ABOVE walls. */
        if (g_deferred_raven_count < 8u && name) {
            DeferredRavenDraw *dr = &g_deferred_ravens[g_deferred_raven_count++];
            dr->name = name;
            dr->sx = sx;
            dr->sy = sy;
            dr->angle = angle;
            dr->image_index = image_index;
        }
        return true;
    }
    return false;
}

static bool draw_ground_flame(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* sprGroundFlame / sprGroundFlameDisappear (9x12, origin 4,6) live in the global extra atlas,
           so they draw in every area (Palace generators, Throne room, ...). */
        const bool fading = state == NT_GAME_STATE_DEAD;
        const unsigned count = fading ? NT_EXTRA_GROUND_FLAME_OUT_COUNT : NT_EXTRA_GROUND_FLAME_COUNT;
        unsigned frame = (unsigned)floorf(image_index);
        frame = fading ? (frame < count ? frame : count - 1u) : frame % count;
        draw_extra_at((fading ? NT_EXTRA_GROUND_FLAME_OUT_FRAME : NT_EXTRA_GROUND_FLAME_FRAME) + frame,
            sx, sy, 4.0f, 6.0f);
        return true;
    }
    return false;
}

static bool draw_toxic_gas(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->toxic_gas_count) {
            C2D_Sprite gas;
            C2D_SpriteFromSheet(&gas, g_sheet, atlas->toxic_gas_frame +
                ((unsigned)floorf(image_index) % atlas->toxic_gas_count));
            if (gas.image.subtex) {
                C2D_SpriteSetCenter(&gas, 0.5f, 0.5f);
                C2D_SpriteSetPos(&gas, sx, sy);
                C2D_SpriteSetScale(&gas, 0.85f * NT_WORLD_SCALE, 0.85f * NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&gas, angle * 0.01745329252f);
                C2D_DrawSprite(&gas);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.25f, 7.0f * NT_WORLD_SCALE, C2D_Color32(95, 220, 75, 165));
        return true;
    }
    return false;
}

static bool draw_popo_explosion(NtDrawArgs *self)
{
    const unsigned count = nt_weapon_fx_atlas.popo_explosion_count;
    unsigned f = (unsigned)floorf(self->angle * (float)count); /* sprPopoExplo, in every area */
    C2D_Sprite ex;
    if (!g_weapon_sheet || !count) return false;
    if (f >= count) f = count - 1u;
    if (nt_weapon_fx_atlas.popo_explosion_frame + f >= C2D_SpriteSheetCount(g_weapon_sheet)) return false;
    C2D_SpriteFromSheet(&ex, g_weapon_sheet, nt_weapon_fx_atlas.popo_explosion_frame + f);
    if (!ex.image.subtex) return false;
    C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
    C2D_SpriteSetPos(&ex, self->sx, self->sy);
    C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&ex);
    return true;
}

static bool draw_idpd_portal(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        const bool closing = name && strcmp(name, "IDPDPortalClose") == 0;
        const unsigned frame = atlas ? (closing ? atlas->idpd_portal_close_frame : atlas->idpd_portal_frame) : 0u;
        const unsigned count = atlas ? (closing ? atlas->idpd_portal_close_count : atlas->idpd_portal_count) : 0u;
        if (atlas && g_sheet && count) {
            C2D_Sprite ip;
            C2D_SpriteFromSheet(&ip, g_sheet, frame + ((unsigned)floorf(image_index) % count));
            if (ip.image.subtex) {
                C2D_SpriteSetCenter(&ip, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ip, sx, sy);
                C2D_SpriteSetScale(&ip, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ip);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.40f, 14.0f * NT_WORLD_SCALE, C2D_Color32(60, 150, 255, 220));
        return true;
    }
    return false;
}

typedef bool (*NtDrawMethod)(NtDrawArgs *self);

static const NtDrawMethod k_draw_classes[] = {
    [NT_GAME_DRAW_DEBUG_DUMMY] = draw_debug_dummy,
    [NT_GAME_DRAW_PORTAL] = draw_portal,
    [NT_GAME_DRAW_ENEMY] = draw_enemy_group,
    [NT_GAME_DRAW_CORPSE] = draw_enemy_group,
    [NT_GAME_DRAW_ENEMY_WEAPON] = draw_enemy_weapon,
    [NT_GAME_DRAW_ENEMY_SIGHT] = draw_enemy_sight,
    [NT_GAME_DRAW_ENEMY_EXPLOSION] = draw_enemy_explosion,
    [NT_GAME_DRAW_PLASMA_IMPACT] = draw_plasma_impact,
    [NT_GAME_DRAW_ENEMY_SLASH] = draw_enemy_slash,
    [NT_GAME_DRAW_FLOOR_EXPLOSION] = draw_floor_explosion,
    [NT_GAME_DRAW_ENEMY_BULLET1] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET2] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET3] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET4] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_FIRED_MAGGOT] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_IDPD_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SLUG] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_PLASMA] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_JOCK_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_GOLD_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_FIREBALL] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_GUARDIAN_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_LASER] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_CAR_THROW] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_RED_CAR_THROW] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SLASH] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SHIELD] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_SHIELD] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_FLAME] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SHIELD_END] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_SHIELD_END] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_PLAYER_BUBBLE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_BUBBLE_POP] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_NADE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_FLAK] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_TRAP_FIRE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_BULLET_HIT] = draw_bullet_hit,
    [NT_GAME_DRAW_PLAYER] = draw_player,
    [NT_GAME_DRAW_PLAYER_PROJ] = draw_player_proj,
    [NT_GAME_DRAW_SMOKE] = draw_smoke_group,
    [NT_GAME_DRAW_BOLT_TRAIL] = draw_smoke_group,
    [NT_GAME_DRAW_PLASMA_TRAIL] = draw_smoke_group,
    [NT_GAME_DRAW_DUST] = draw_smoke_group,
    [NT_GAME_DRAW_MELEE_HIT_WALL] = draw_smoke_group,
    [NT_GAME_DRAW_DEFLECT] = draw_smoke_group,
    [NT_GAME_DRAW_FEATHER] = draw_smoke_group,
    [NT_GAME_DRAW_LEAF] = draw_smoke_group,
    [NT_GAME_DRAW_SHOT_SHELL] = draw_smoke_group,
    [NT_GAME_DRAW_PICKUP_FADE] = draw_pickup_fade,
    [NT_GAME_DRAW_BULLET] = draw_bullet,
    [NT_GAME_DRAW_PELLET] = draw_pellet,
    [NT_GAME_DRAW_HEAVY_SHELL] = draw_heavy_shell,
    [NT_GAME_DRAW_SHELL] = draw_shell,
    [NT_GAME_DRAW_BOLT] = draw_bolt_group,
    [NT_GAME_DRAW_GRENADE] = draw_bolt_group,
    [NT_GAME_DRAW_PLASMA] = draw_bolt_group,
    [NT_GAME_DRAW_SLASH] = draw_bolt_group,
    [NT_GAME_DRAW_HEAVY_SLASH] = draw_bolt_group,
    [NT_GAME_DRAW_PICKUP] = draw_pickup,
    [NT_GAME_DRAW_CHEST] = draw_chest,
    [NT_GAME_DRAW_CHEST_OPEN] = draw_chest_open,
    [NT_GAME_DRAW_CHEST_FX_OPEN] = draw_chest_fx_open,
    [NT_GAME_DRAW_REVIVE_CIRCLE] = draw_revive_circle,
    [NT_GAME_DRAW_RAD] = draw_rad_group,
    [NT_GAME_DRAW_BIG_RAD] = draw_rad_group,
    [NT_GAME_DRAW_RAD_EAT] = draw_rad_group,
    [NT_GAME_DRAW_LEVEL_UP] = draw_rad_group,
    [NT_GAME_DRAW_SMALL_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_GREEN_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_MEAT_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_BLOOD_STREAK] = draw_small_explosion_group,
    [NT_GAME_DRAW_BIG_GUARDIAN_BULLET] = draw_big_guardian_bullet,
    [NT_GAME_DRAW_LH_BOUNCER] = draw_lh_bouncer,
    [NT_GAME_DRAW_MOM_BALL] = draw_mom_ball,
    [NT_GAME_DRAW_WIN] = draw_win,
    [NT_GAME_DRAW_THRONE2_PROP] = draw_throne2_prop,
    [NT_GAME_DRAW_NOTHING2_APPEAR] = draw_nothing2_appear,
    [NT_GAME_DRAW_THRONE2_BALL] = draw_throne2_ball,
    [NT_GAME_DRAW_GUARDIAN_SPAWN] = draw_guardian_spawn,
    [NT_GAME_DRAW_FROG_HEAL] = draw_frog_heal,
    [NT_GAME_DRAW_ACID_STREAK] = draw_acid_streak,
    [NT_GAME_DRAW_BIG_GUARDIAN_SPAWN] = draw_big_guardian_spawn,
    [NT_GAME_DRAW_THRONE_VOLLEY] = draw_throne_volley,
    [NT_GAME_DRAW_BOSS] = draw_boss,
    [NT_GAME_DRAW_BOSS_GUN] = draw_boss_gun,
    [NT_GAME_DRAW_YUNG_CUZ] = draw_yung_cuz,
    [NT_GAME_DRAW_BOSS_BLUE_FIRE] = draw_boss_blue_fire_group,
    [NT_GAME_DRAW_VAN_FLAME] = draw_van_flame,
    [NT_GAME_DRAW_BIGDOG_MISSILE] = draw_boss_blue_fire_group,
    [NT_GAME_DRAW_CRYSTAL_SHIELD] = draw_crystal_shield_group,
    [NT_GAME_DRAW_MIND_POWER] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROBOT_EAT] = draw_crystal_shield_group,
    [NT_GAME_DRAW_MONEY_FX] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE_KILL] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_AMMO] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_EXPLOSION] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE_SEED] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_BULLET] = draw_crystal_shield_group,
    [NT_GAME_DRAW_HORROR_BULLET] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_STRIKE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_GUN] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_DAMAGE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ZAP] = draw_zap_group,
    [NT_GAME_DRAW_ZAP_SPAWN] = draw_zap_group,
    [NT_GAME_DRAW_ZAP_HIT] = draw_zap_group,
    [NT_GAME_DRAW_ENEMY_ZAP] = draw_enemy_zap,
    [NT_GAME_DRAW_DISC_TRAIL] = draw_disc_trail,
    [NT_GAME_DRAW_LASER_BRAIN] = draw_laser_brain,
    [NT_GAME_DRAW_IMPACT] = draw_impact,
    [NT_GAME_DRAW_INSPECTOR_CONTROL] = draw_inspector_control,
    [NT_GAME_DRAW_HEAL_FX] = draw_heal_fx,
    [NT_GAME_DRAW_LASER_SPARK] = draw_laser_spark,
    [NT_GAME_DRAW_THROW_HIT] = draw_throw_hit,
    [NT_GAME_DRAW_CURSE] = draw_curse,
    [NT_GAME_DRAW_CROWN] = draw_crown,
    [NT_GAME_DRAW_GOLD_SPARKLE] = draw_gold_sparkle,
    [NT_GAME_DRAW_LASER_CHARGE] = draw_laser_charge,
    [NT_GAME_DRAW_PLAYER_LASER_BEAM] = draw_player_laser_beam,
    [NT_GAME_DRAW_ENEMY_LASER_BEAM] = draw_enemy_laser_beam,
    [NT_GAME_DRAW_ENEMY_LIGHTNING] = draw_enemy_lightning,
    [NT_GAME_DRAW_RAVEN_FLIGHT] = draw_raven_flight,
    [NT_GAME_DRAW_GROUND_FLAME] = draw_ground_flame,
    [NT_GAME_DRAW_TOXIC_GAS] = draw_toxic_gas,
    [NT_GAME_DRAW_POPO_EXPLOSION] = draw_popo_explosion,
    [NT_GAME_DRAW_IDPD_PORTAL] = draw_idpd_portal,
};
