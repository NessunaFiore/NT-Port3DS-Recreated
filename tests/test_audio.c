/* Audio rules against the GML values (scripts/snd_play*, MusCont, scrFire). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "nt_audio.h"
#include "nt_boss_data.h"
#include "nt_gameplay.h"
#include "nt_settings.h"

static NtGame g_game;

static bool near_value(float a, float b) { return fabsf(a - b) < 0.001f; }

static int play(NtMixer *m, const NtAudioSettings *s, uint16_t id, NtSfxMode mode, float distance)
{
    const NtSfxEvent e = { id, (uint8_t)mode, 0.2f, 1.0f, distance };
    return nt_mixer_apply(m, s, &e);
}

static void test_tables(void)
{
    const NtWeaponSound *revolver = nt_weapon_sound(1u);
    const NtObjectSound *bandit = nt_object_sound("Bandit");
    assert(revolver && revolver->sound[0] == NT_SND_sndPistol && revolver->mode[0] == NT_SFX_GUN);
    assert(revolver->swap == NT_SND_sndSwapPistol);
    assert(revolver->shift == 6 && revolver->shake == 5); /* scrFire.gml: scr_weapon_post(_, 6, 5, 4) */
    assert(bandit && bandit->hurt == NT_SND_sndBanditHit && bandit->dead == NT_SND_sndBanditDie);
    assert(nt_object_sound("enemy") && nt_object_sound("enemy")->hurt == NT_SND_sndHitFlesh);
    assert(nt_object_sound("NoSuchObject") == NULL);
}

static void test_mixer(void)
{
    NtMixer m;
    NtAudioSettings s;
    int a, b, i;
    nt_audio_settings_default(&s);
    nt_mixer_init(&m, 1u);
    /* One instance per asset (audio_stop_sound before every play). */
    a = play(&m, &s, NT_SND_sndAmmoPickup, NT_SFX_PLAY, 0.0f);
    b = play(&m, &s, NT_SND_sndAmmoPickup, NT_SFX_PLAY, 0.0f);
    assert(a >= 0 && a == b && nt_mixer_active_voices(&m) == 1u);
    /* snd_play_gun ducks the emitter to 0.3; pitch in 0.9..1.1. */
    for (i = 0; i < 100; ++i) {
        b = play(&m, &s, NT_SND_sndPistol, NT_SFX_GUN, 0.0f);
        assert(m.voices[b].pitch >= 0.899f && m.voices[b].pitch <= 1.101f);
    }
    assert(near_value(m.mainvol, 0.3f));
    assert(near_value(nt_mixer_voice_gain(&m, &s, (size_t)a), 0.3f * nt_sound_info[NT_SND_sndAmmoPickup].volume));
    nt_mixer_tick(&m); /* lerp(0.3, 1, 0.4) */
    assert(near_value(m.mainvol, 0.58f));
    /* snd_play_hit attenuates over 320 px and is not on the ducked emitter. */
    b = play(&m, &s, NT_SND_sndBanditHit, NT_SFX_HIT, 160.0f);
    assert(near_value(nt_mixer_voice_gain(&m, &s, (size_t)b), 0.5f * nt_sound_info[NT_SND_sndBanditHit].volume));
    b = play(&m, &s, NT_SND_sndBanditHit, NT_SFX_HIT, 400.0f);
    assert(near_value(nt_mixer_voice_gain(&m, &s, (size_t)b), 0.0f));
    /* The loop voice is never stolen and the pool never exceeds its limit. */
    a = play(&m, &s, NT_SND_sndPortalLoop, NT_SFX_LOOP, 0.0f);
    for (i = 1; i < 60; ++i) (void)play(&m, &s, (uint16_t)i, NT_SFX_PLAY, 0.0f);
    assert(nt_mixer_active_voices(&m) == NT_AUDIO_SFX_VOICES);
    assert(m.voices[a].active && m.voices[a].id == NT_SND_sndPortalLoop);
}

static void test_queue(void)
{
    NtSfxQueue q;
    unsigned i;
    memset(&q, 0, sizeof(q));
    nt_sfx_push(&q, NT_SND_sndPistol, NT_SFX_GUN, 0.2f, 1.0f, 0.0f);
    nt_sfx_push(&q, NT_SND_sndPistol, NT_SFX_GUN, 0.2f, 1.0f, 0.0f);
    nt_sfx_push(&q, NT_SND_NONE, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    assert(q.count == 1u);
    for (i = 2u; i < 100u; ++i) nt_sfx_push(&q, (uint16_t)i, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    assert(q.count == NT_SFX_QUEUE_CAPACITY && q.dropped > 0u);
}

static void test_music(void)
{
    NtMusicState st;
    NtMusicInput in;
    NtSfxQueue q;
    int i;
    memset(&q, 0, sizeof(q));
    memset(&in, 0, sizeof(in));
    nt_music_init(&st);
    in.scene = NT_MUSIC_SCENE_MENU;
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_musThemeA && !st.song_loop && q.count == 1u);
    for (i = 0; i < 20000 && st.song == NT_SND_musThemeA; ++i) nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_musThemeB && st.amb == NT_SND_amb0);
    in.scene = NT_MUSIC_SCENE_GAME; /* campfire: silence + amb0b */
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_musBoss4Silence && st.amb == NT_SND_amb0b);
    in.area = 1;
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_mus1 && st.amb == NT_SND_amb1 && st.song_loop);
    in.boss_alive = 1u;
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_musBoss1);
    in.boss_alive = 0u;
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_sndBossWin && !st.song_loop);
    for (i = 0; i < 178; ++i) nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_sndBossWin);
    nt_music_step(&st, &in, &q); /* tick 180 */
    assert(st.song == NT_SND_musBossDead);
    in.ducked = 1u;
    for (i = 0; i < 20; ++i) nt_music_step(&st, &in, &q);
    assert(st.ambfilter > 0.09f && st.ambfilter < 0.21f);
    in.scene = NT_MUSIC_SCENE_GAMEOVER;
    nt_music_step(&st, &in, &q);
    assert(st.song == NT_SND_NONE && st.amb == NT_SND_amb1);
}

static bool queued(const NtSfxQueue *q, uint16_t id)
{
    size_t i;
    for (i = 0u; i < q->count; ++i) if (q->events[i].id == id) return true;
    return false;
}

static void test_screenshake(void)
{
    NtGameInput input;
    int i;
    memset(&input, 0, sizeof(input));
    nt_game_init(&g_game, 77u);
    nt_game_camera_kick(&g_game, 0.0f, 6.0f, 5.0f);
    assert(near_value(g_game.shake, 5.0f) && near_value(g_game.shake_view_x, 6.0f));
    nt_game_step(&g_game, input); /* BackCont/Step_0.gml:120-126 */
    assert(near_value(g_game.shake, 4.0f) && near_value(g_game.shake_view_x, 4.0f));
    g_game.shake = 20.0f;
    nt_game_step(&g_game, input);
    assert(near_value(g_game.shake, 16.0f));
    for (i = 0; i < 100; ++i) nt_game_step(&g_game, input);
    /* BackCont/Step_0.gml: round(1 - 1*0.4) = 1, so a 1 px camshift remains, as in GML. */
    assert(near_value(g_game.shake, 0.0f) && near_value(g_game.shake_view_x, 1.0f));
    assert(fabsf(g_game.camera_offset_x - 1.0f) < 0.01f);
}

static void test_gameplay_emits(void)
{
    nt_game_init(&g_game, 1234u);
    g_game.sfx.count = 0u;
    nt_game_spawn_explosion_typed(&g_game, 100.0f, 100.0f, NT_EXPLO_SMALL);
    assert(queued(&g_game.sfx, NT_SND_sndExplosionS));
    g_game.sfx.count = 0u;
    (void)nt_game_damage_player(&g_game, 1.0f, 0.0f);
    assert(queued(&g_game.sfx, NT_SND_sndMutant1Hurt));
}

static void test_enemy_fire(void)
{
    NtGameInput input;
    bool heard = false;
    int i;
    memset(&input, 0, sizeof(input));
    assert(nt_game_enemy_fire_sound("Scorpion") == NT_SND_sndScorpionFire);
    assert(nt_game_enemy_fire_sound("Maggot") == NT_SND_NONE);
    assert(nt_game_debug_cell_start(&g_game, "Scorpion", 77u));
    for (i = 0; i < 900 && !heard; ++i) {
        /* Scorpion/Alarm_1.gml retreats and only fires within 210 px: keep it in range of the dummy. */
        size_t e;
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e)
            if (g_game.enemy_used[e]) {
                NtEntity *body = nt_entity_get(&g_game.entities, g_game.enemy_storage[e].entity);
                if (body) { body->x = g_game.debug_dummy_x + 128.0f; body->y = g_game.debug_dummy_y; }
            }
        g_game.sfx.count = 0u;
        nt_game_step(&g_game, input);
        heard = queued(&g_game.sfx, NT_SND_sndScorpionFire);
    }
    assert(g_game.hostile_shots > 0u && heard);
}

/* Regresion: en Azahar la primera lectura de sndPortalLoop costaba 86 ms en un frame. */
static void test_pinned_cache(void)
{
    size_t i;
    uint32_t bytes = 0u;
    bool portal = false;
    for (i = 0u; i < nt_audio_pinned_count; ++i) {
        const uint16_t id = nt_audio_pinned[i];
        assert(id > NT_SND_NONE && id < NT_SND_COUNT);
        portal = portal || id == NT_SND_sndPortalLoop;
        /* DSP-ADPCM mono 22050 Hz: 8 bytes por 14 muestras. */
        bytes += (uint32_t)(nt_sound_info[id].seconds * 22050.0f / 14.0f * 8.0f);
    }
    assert(portal && bytes < NT_AUDIO_SFX_ARENA_BYTES / 2u);
    assert(nt_audio_ring_place(100u, 50u, 1000u, 200u) == 100u);
    assert(nt_audio_ring_place(900u, 50u, 1000u, 200u) == 50u);
}

static void test_settings(void)
{
    NtSettings settings, loaded;
    NtAudioSettings audio;
    char text[512];
    nt_settings_default(&settings);
    assert(settings.percent[NT_SETTING_MASTER] == 100u && settings.percent[NT_SETTING_AUTOAIM] == 0u);
    /* Numbered lists clamp at their ends; a slider touch cannot overshoot them. */
    assert(settings.percent[NT_SETTING_CROSSHAIR] == 0u && settings.percent[NT_SETTING_SIDEART] == 1u);
    nt_settings_step(&settings, NT_SETTING_CROSSHAIR, -1);
    assert(settings.percent[NT_SETTING_CROSSHAIR] == 0u);
    nt_settings_set(&settings, NT_SETTING_SIDEART, 90);
    assert(settings.percent[NT_SETTING_SIDEART] == NT_SETTINGS_SIDEARTS - 1);
    nt_settings_step(&settings, NT_SETTING_SIDEART, -1);
    assert(settings.percent[NT_SETTING_SIDEART] == NT_SETTINGS_SIDEARTS - 2);
    nt_settings_default(&settings);
    /* co-op colour: auto keeps red/blue per seat, a preset wins on either seat and is saved */
    assert(nt_coop_color(0u, 0u) == 0xFC3800u && nt_coop_color(0u, 1u) == 0x4696FFu);
    assert(nt_coop_color(3u, 0u) == nt_coop_color(3u, 1u) && nt_coop_color(3u, 0u) == 0x46C846u);
    assert(nt_coop_color(200u, 1u) == 0x4696FFu);
    nt_settings_parse(&settings, "coopcolor=5\n");
    assert(settings.percent[NT_SETTING_COOP_COLOR] == 5u);
    nt_settings_default(&settings);
    nt_settings_step(&settings, NT_SETTING_MUSIC, -1);
    nt_settings_step(&settings, NT_SETTING_SHAKE, 1);
    nt_settings_step(&settings, NT_SETTING_CLOCK, -1); /* a toggle, not a slider */
    assert(settings.percent[NT_SETTING_CLOCK] == 0u);
    nt_settings_set(&settings, NT_SETTING_CLOCK, 60);
    assert(settings.percent[NT_SETTING_CLOCK] == 100u);
    assert(settings.percent[NT_SETTING_MUSIC] == 90u && settings.percent[NT_SETTING_SHAKE] == 100u);
    assert(nt_settings_format(&settings, text, sizeof(text)) > 0u);
    nt_settings_default(&loaded);
    nt_settings_parse(&loaded, text);
    assert(memcmp(&loaded, &settings, sizeof(settings)) == 0);
    nt_settings_parse(&loaded, "music=999\nsfx=abc\nfoo=1\nvolume=30\r\n");
    assert(loaded.percent[NT_SETTING_MUSIC] == 90u && loaded.percent[NT_SETTING_SFX] == 100u);
    nt_settings_audio(&loaded, &audio);
    /* Rebinding swaps: fire moves from R to L, the active skill gets R. */
    nt_settings_step(&settings, NT_SETTING_KEY_FIRE, 1);
    assert(settings.percent[NT_SETTING_KEY_FIRE] == NT_BUTTON_L);
    assert(settings.percent[NT_SETTING_KEY_ACTIVE] == NT_BUTTON_R);
    nt_settings_set(&settings, NT_SETTING_KEY_FIRE, 100);
    assert(settings.percent[NT_SETTING_KEY_FIRE] == NT_BUTTON_L);
    /* Assigning a button directly: the control that had it takes the old one. */
    nt_settings_bind(&settings, NT_SETTING_KEY_PICKUP, NT_BUTTON_L);
    assert(settings.percent[NT_SETTING_KEY_PICKUP] == NT_BUTTON_L);
    assert(settings.percent[NT_SETTING_KEY_FIRE] == NT_BUTTON_A);
    nt_settings_bind(&settings, NT_SETTING_KEY_PICKUP, NT_BUTTON_COUNT); /* out of range */
    nt_settings_bind(&settings, NT_SETTING_MUSIC, NT_BUTTON_X); /* not a control */
    assert(settings.percent[NT_SETTING_KEY_PICKUP] == NT_BUTTON_L);
    assert(settings.percent[NT_SETTING_MUSIC] == 90u);
    assert(near_value(audio.master, 0.3f) && near_value(audio.music, 0.9f));
    /* Added options: the Y.V horn is a fifth control (default X) and the auto-aim reticle is off. */
    nt_settings_default(&settings);
    assert(settings.percent[NT_SETTING_KEY_HORN] == NT_BUTTON_X && nt_settings_is_key(NT_SETTING_KEY_HORN));
    assert(settings.percent[NT_SETTING_AIM_RETICLE] == 0u && nt_settings_is_toggle(NT_SETTING_AIM_RETICLE));
    nt_settings_bind(&settings, NT_SETTING_KEY_HORN, NT_BUTTON_R); /* fire had R: it takes X */
    assert(settings.percent[NT_SETTING_KEY_HORN] == NT_BUTTON_R && settings.percent[NT_SETTING_KEY_FIRE] == NT_BUTTON_X);
    nt_settings_set(&settings, NT_SETTING_AIM_RETICLE, 100);
    {
        char text[512];
        NtSettings loaded;
        assert(nt_settings_format(&settings, text, sizeof(text)) > 0u);
        nt_settings_default(&loaded);
        nt_settings_parse(&loaded, text);
        assert(loaded.percent[NT_SETTING_AIM_RETICLE] == 100u && loaded.percent[NT_SETTING_KEY_HORN] == NT_BUTTON_R);
    }
}

static void test_portal_sparks(void)
{
    NtGameInput input;
    size_t i, live = 0u;
    memset(&input, 0, sizeof(input));
    assert(nt_game_debug_cell_start(&g_game, "Maggot", 9u));
    g_game.sfx_portal_on = 0u;
    assert(nt_game_portal_spawn(&g_game, NT_PORTAL_EXIT_NORMAL, 100.0f, 100.0f, false).index != UINT16_MAX);
    g_game.portal_active = true;
    g_game.portal_x = g_game.portal_y = 100.0f;
    nt_game_step(&g_game, input);
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) live += g_game.portal_sparks[i].active;
    assert(live >= 4u);
    /* Sparks live at most 5 frames / 0.3 = 17 ticks once the portal is gone. */
    nt_game_init(&g_game, 10u);
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) assert(!g_game.portal_sparks[i].active);
}

static void test_mutation_sounds(void)
{
    uint8_t id;
    assert(nt_game_mutation_sound(NT_MUT_RHINO_SKIN) == NT_SND_sndMutRhinoSkin);
    assert(nt_game_mutation_sound(NT_MUT_HEAVY_HEART) == NT_SND_sndMutHeavyHeart);
    for (id = 1u; id <= NT_MUT_HEAVY_HEART; ++id) assert(nt_game_mutation_sound(id) != NT_SND_NONE);
    assert(nt_game_mutation_sound(0u) == NT_SND_NONE && nt_game_mutation_sound(200u) == NT_SND_NONE);
    nt_game_init(&g_game, 5u);
    g_game.mutation_screen_active = 1u;
    g_game.mutation_offer_count = 1u;
    g_game.mutation_offers[0] = NT_MUT_EXTRA_FEET;
    g_game.sfx.count = 0u;
    assert(nt_game_select_mutation_offer(&g_game, 0u));
    assert(queued(&g_game.sfx, NT_SND_sndMutExtraFeet));
}

static void test_mutant_voices(void)
{
    uint8_t race;
    unsigned kind;
    for (race = 1u; race <= 12u; ++race)
        for (kind = 0u; kind < (unsigned)NT_MUTANT_SOUND_COUNT; ++kind)
            assert(nt_game_mutant_sound(race, (NtMutantSound)kind) != NT_SND_NONE);
    assert(nt_game_mutant_sound(3u, NT_MUTANT_SLCT) == NT_SND_sndMutant3Slct);
    assert(nt_game_mutant_sound(0u, NT_MUTANT_SLCT) == NT_SND_NONE);
    assert(nt_game_reload_sound(NULL) == NT_SND_NONE);
    assert(nt_game_enemy_tell_sound("Sniper") == NT_SND_sndSniperTarget);
    assert(nt_game_enemy_tell_sound("Bandit") == NT_SND_NONE);
    assert(nt_game_enemy_tell_sound(NULL) == NT_SND_NONE);
    {
        NtSettings settings;
        nt_settings_default(&settings);
        nt_settings_set(&settings, NT_SETTING_MUSIC, 47);
        assert(settings.percent[NT_SETTING_MUSIC] == 50u);
        nt_settings_set(&settings, NT_SETTING_MUSIC, 140);
        assert(settings.percent[NT_SETTING_MUSIC] == 100u);
        nt_settings_set(&settings, NT_SETTING_MUSIC, -20);
        assert(settings.percent[NT_SETTING_MUSIC] == 0u);
    }
}

static void test_boss_voices(void)
{
    NtGameInput input;
    NtGameBoss *boss;
    memset(&input, 0, sizeof(input));
    nt_game_init(&g_game, 7u);
    (void)nt_game_spawn_boss(&g_game, NT_BOSS_BANDIT, 200.0f, 200.0f, 0u);
    boss = &g_game.boss_storage[0];
    g_game.sfx.count = 0u;
    nt_game_step(&g_game, input);
    assert(!queued(&g_game.sfx, NT_SND_sndBigBanditIntro)); /* before BanditBoss/Alarm_5 */
    boss->intro_done = 1u;
    g_game.sfx.count = 0u;
    nt_game_step(&g_game, input);
    assert(queued(&g_game.sfx, NT_SND_sndBigBanditIntro));
    boss->hp = boss->max_hp / 3;
    g_game.sfx.count = 0u;
    nt_game_step(&g_game, input);
    assert(queued(&g_game.sfx, NT_SND_sndBigBanditHalfHP));
    g_game.sfx.count = 0u;
    nt_game_step(&g_game, input);
    assert(!queued(&g_game.sfx, NT_SND_sndBigBanditHalfHP));
}

int main(void)
{
    test_boss_voices();
    test_tables();
    test_mixer();
    test_queue();
    test_music();
    test_gameplay_emits();
    test_screenshake();
    test_enemy_fire();
    test_pinned_cache();
    test_settings();
    test_portal_sparks();
    test_mutation_sounds();
    test_mutant_voices();
    puts("audio rules ok");
    return 0;
}
