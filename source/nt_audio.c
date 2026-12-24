#include "nt_audio.h"
#include <string.h>

void nt_sfx_push(NtSfxQueue *queue, uint16_t id, NtSfxMode mode, float random_pitch,
    float gain, float distance)
{
    NtSfxEvent *event = NULL;
    size_t i;
    if (!queue || id == NT_SND_NONE || id >= NT_SND_COUNT) return;
    for (i = 0u; i < queue->count; ++i)
        if (queue->events[i].id == id) { event = &queue->events[i]; break; }
    if (!event) {
        if (queue->count >= NT_SFX_QUEUE_CAPACITY) { ++queue->dropped; return; }
        event = &queue->events[queue->count++];
    }
    event->id = id;
    event->mode = (uint8_t)mode;
    event->random_pitch = random_pitch;
    event->gain = gain;
    event->distance = distance;
}

void nt_audio_settings_default(NtAudioSettings *settings)
{
    if (!settings) return;
    settings->master = settings->music = settings->ambient = settings->sfx = 1.0f;
}

void nt_mixer_init(NtMixer *mixer, uint32_t seed)
{
    if (!mixer) return;
    memset(mixer, 0, sizeof(*mixer));
    mixer->mainvol = 1.0f;
    mixer->rng = seed ? seed : 0x9E3779B9u;
}

/* Audio-only RNG: never touches combat or level generation streams. */
static float mixer_random(NtMixer *mixer, float max)
{
    uint32_t x = mixer->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    mixer->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f) * max;
}

static int find_voice(const NtMixer *mixer, uint16_t id)
{
    size_t i;
    for (i = 0u; i < NT_AUDIO_SFX_VOICES; ++i)
        if (mixer->voices[i].active && mixer->voices[i].id == id) return (int)i;
    return -1;
}

static int pick_voice(NtMixer *mixer)
{
    size_t i;
    int oldest = -1;
    for (i = 0u; i < NT_AUDIO_SFX_VOICES; ++i) {
        const NtVoice *v = &mixer->voices[i];
        if (!v->active) return (int)i;
        if (!v->loop && (oldest < 0 || v->age < mixer->voices[oldest].age)) oldest = (int)i;
    }
    if (oldest >= 0) ++mixer->stolen; /* Adapted: GML has 128 channels, the 3DS DSP has 24. */
    return oldest;
}

int nt_mixer_apply(NtMixer *mixer, const NtAudioSettings *settings, const NtSfxEvent *event)
{
    NtVoice *voice;
    int slot;
    float gain, pitch = 1.0f, emitter = 0.0f;
    if (!mixer || !settings || !event || event->id == NT_SND_NONE || event->id >= NT_SND_COUNT)
        return -1;
    slot = find_voice(mixer, event->id);
    if (event->mode == NT_SFX_STOP) {
        if (slot >= 0) mixer->voices[slot].active = 0u;
        return slot;
    }
    switch ((NtSfxMode)event->mode) {
    case NT_SFX_GUN: emitter = 0.3f; break;
    case NT_SFX_GUN_BIG: emitter = 0.33f; break;
    case NT_SFX_GUN_SMALL: emitter = 0.6f; break;
    default: break;
    }
    if (emitter > 0.0f) {
        mixer->mainvol = emitter;
        /* snd_play(_, pitch, opt_sndvol) then gain = opt_sndvol * _gain: SFX volume applies twice. */
        gain = settings->sfx * settings->sfx * event->gain;
        pitch = 1.0f + mixer_random(mixer, event->random_pitch) - event->random_pitch * 0.5f;
    } else if (event->mode == NT_SFX_HIT || event->mode == NT_SFX_HIT_BIG) {
        gain = settings->sfx * event->gain;
        pitch = 1.0f + (mixer_random(mixer, event->random_pitch * 2.0f) - event->random_pitch) * 0.5f;
        if (event->mode == NT_SFX_HIT) {
            const float near = 1.0f - event->distance / 320.0f; /* snd_play_hit.gml:32 */
            gain *= near > 0.0f ? near : 0.0f;
        }
    } else if (event->mode == NT_SFX_PITCH) {
        gain = settings->sfx * event->gain;
        pitch = 1.0f + mixer_random(mixer, event->random_pitch) - event->random_pitch * 0.5f;
    } else if (event->mode == NT_SFX_LOOP) {
        gain = (event->id == NT_SND_sndPortalLoop || event->id == NT_SND_sndCarLoop) ?
            settings->ambient : event->gain; /* scrVolume.gml */
    } else {
        gain = settings->sfx * event->gain;
    }
    if (slot < 0) slot = pick_voice(mixer);
    if (slot < 0) return -1;
    voice = &mixer->voices[slot];
    voice->id = event->id;
    voice->active = 1u;
    voice->loop = event->mode == NT_SFX_LOOP ? 1u : 0u;
    voice->on_emitter = (event->mode == NT_SFX_HIT || event->mode == NT_SFX_HIT_BIG ||
        event->mode == NT_SFX_LOOP) ? 0u : 1u;
    voice->gain = gain * nt_sound_info[event->id].volume;
    voice->pitch = pitch;
    voice->age = ++mixer->clock;
    return slot;
}

void nt_mixer_tick(NtMixer *mixer)
{
    if (!mixer || mixer->mainvol >= 1.0f) return;
    mixer->mainvol += (1.0f - mixer->mainvol) * 0.4f;
    if (mixer->mainvol > 0.999f) mixer->mainvol = 1.0f;
}

float nt_mixer_voice_gain(const NtMixer *mixer, const NtAudioSettings *settings, size_t index)
{
    const NtVoice *voice;
    float gain;
    if (!mixer || !settings || index >= NT_AUDIO_SFX_VOICES) return 0.0f;
    voice = &mixer->voices[index];
    if (!voice->active) return 0.0f;
    gain = voice->gain * settings->master;
    if (voice->on_emitter) gain *= settings->sfx * mixer->mainvol; /* UberCont/Step_0.gml:101 */
    return gain;
}

void nt_mixer_voice_done(NtMixer *mixer, size_t voice)
{
    if (mixer && voice < NT_AUDIO_SFX_VOICES) mixer->voices[voice].active = 0u;
}

size_t nt_mixer_active_voices(const NtMixer *mixer)
{
    size_t i, count = 0u;
    if (!mixer) return 0u;
    for (i = 0u; i < NT_AUDIO_SFX_VOICES; ++i) count += mixer->voices[i].active ? 1u : 0u;
    return count;
}

void nt_music_init(NtMusicState *state)
{
    if (!state) return;
    memset(state, 0, sizeof(*state));
    state->ambfilter = 1.0f;
    state->area = -1;
    state->scene = 0xFFu;
}

static void play_song(NtMusicState *state, uint16_t id, bool loop)
{
    state->song = id;
    state->song_loop = loop ? 1u : 0u;
    ++state->song_serial;
}

static void play_amb(NtMusicState *state, uint16_t id)
{
    state->amb = id;
    ++state->amb_serial;
}

/* MusCont/Alarm_11.gml: mus<area> / amb<area>. */
static void area_tracks(int area, bool rogue, uint16_t *song, uint16_t *amb)
{
    *song = NT_SND_musBoss4Silence;
    *amb = NT_SND_amb0b;
    switch (area) {
    case 1: *song = NT_SND_mus1; *amb = NT_SND_amb1; break;
    case 2: *song = NT_SND_mus2; *amb = NT_SND_amb2; break;
    case 3: *song = NT_SND_mus3; *amb = NT_SND_amb3; break;
    case 4: *song = NT_SND_mus4; *amb = NT_SND_amb4; break;
    case 5: *song = NT_SND_mus5; *amb = NT_SND_amb5; break;
    case 6: *song = NT_SND_mus6; *amb = NT_SND_amb6; break;
    case 7: *song = NT_SND_mus7; *amb = NT_SND_amb7; break;
    case 100: *song = NT_SND_mus100; *amb = NT_SND_amb100; break;
    case 101: *song = NT_SND_mus101; *amb = NT_SND_amb101; break;
    case 102: *song = NT_SND_mus102; *amb = NT_SND_amb102; break;
    case 103: *song = NT_SND_mus103; *amb = NT_SND_amb103; break;
    case 104: *song = NT_SND_mus104; *amb = NT_SND_amb104; break;
    case 105: *song = NT_SND_mus105; *amb = NT_SND_amb105; break;
    case 106: *song = rogue ? NT_SND_mus106b : NT_SND_mus106; *amb = NT_SND_amb106; break;
    case 107: *song = NT_SND_mus107; break;
    default: break; /* campfire: silence + amb0b */
    }
}

/* MusCont/Alarm_2.gml:5-17. */
static uint16_t boss_song(int area)
{
    switch (area) {
    case 0: return NT_SND_musBoss4B;
    case 1: return NT_SND_musBoss1;
    case 2: return NT_SND_musBoss5;
    case 3: return NT_SND_musBoss2;
    case 4: return NT_SND_musBoss6;
    case 5: return NT_SND_musBoss3;
    case 6: return NT_SND_musBoss7;
    case 7: return NT_SND_musBoss4A;
    case 104: return NT_SND_musBoss6B;
    case 106: return NT_SND_musBoss8;
    /* 107: musBoss9 has only its .yy in V99 and V100 (no audio file). TODO(source). */
    default: return NT_SND_NONE;
    }
}

void nt_music_step(NtMusicState *state, const NtMusicInput *input, NtSfxQueue *sfx)
{
    uint16_t song, amb;
    if (!state || !input) return;
    /* MusCont/Step_0.gml:4-10 */
    if (input->ducked) {
        if (state->ambfilter > 0.2f) state->ambfilter -= 0.1f;
    } else if (state->ambfilter < 1.0f) state->ambfilter += 0.1f;
    if (state->ambfilter > 1.0f) state->ambfilter = 1.0f;

    if (input->scene == NT_MUSIC_SCENE_MENU) {
        if (state->scene != NT_MUSIC_SCENE_MENU) {
            /* MusCont/Create_0.gml: theme A, then theme B 175 ticks before A ends. */
            const float ticks = nt_sound_info[NT_SND_musThemeA].seconds * 30.0f - 175.0f;
            play_song(state, NT_SND_musThemeA, false);
            state->amb = NT_SND_NONE;
            ++state->amb_serial;
            state->theme_ticks = (uint16_t)(ticks >= 1.0f ? ticks : 30.0f);
            state->bossdead_ticks = 0u;
            state->boss_alive = 0u;
            state->area = -1;
            nt_sfx_push(sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        } else if (state->theme_ticks && --state->theme_ticks == 0u) {
            play_song(state, NT_SND_musThemeB, true); /* Alarm_0.gml plays it once; the game loops it (user) */
            play_amb(state, NT_SND_amb0);
        }
        state->scene = input->scene;
        return;
    }
    if (input->scene == NT_MUSIC_SCENE_GAMEOVER) {
        if (state->scene != NT_MUSIC_SCENE_GAMEOVER) {
            state->song = NT_SND_NONE; /* TopCont/Step_2.gml: stop song, ambience stays */
            ++state->song_serial;
            state->bossdead_ticks = 0u;
        }
        state->scene = input->scene;
        return;
    }

    if (input->scene == NT_MUSIC_SCENE_CREDITS) {
        if (state->scene != NT_MUSIC_SCENE_CREDITS) { /* Credits/Create_0: musCredits + amb0 */
            play_song(state, NT_SND_musCredits, false);
            play_amb(state, NT_SND_amb0);
            state->bossdead_ticks = 0u;
        }
        state->scene = input->scene;
        return;
    }

    area_tracks(input->area, input->rogue != 0u, &song, &amb);
    if (state->scene != NT_MUSIC_SCENE_GAME || state->area != input->area) {
        const bool same = state->scene == NT_MUSIC_SCENE_GAME && state->song == song;
        state->theme_ticks = 0u;
        state->bossdead_ticks = 0u;
        state->boss_alive = 0u;
        if (!same) {
            play_song(state, song, true);
            play_amb(state, amb);
        }
        state->area = input->area;
    }
    state->scene = input->scene;

    if (input->boss_alive && !state->boss_alive) {
        const uint16_t boss = boss_song(input->area);
        if (boss != NT_SND_NONE) play_song(state, boss, true);
        state->bossdead_ticks = 0u;
    } else if (!input->boss_alive && state->boss_alive) {
        /* MusCont/Alarm_1.gml: jingle, then boss-dead theme 180 ticks later. */
        play_song(state, input->area == 100 ? NT_SND_sndVaultBossWin : NT_SND_sndBossWin, false);
        play_amb(state, state->amb);
        state->bossdead_ticks = 180u;
    }
    state->boss_alive = input->boss_alive;

    if (state->bossdead_ticks && --state->bossdead_ticks == 0u &&
        input->area != 7 && input->area != 106) /* Alarm_3.gml */
        play_song(state, NT_SND_musBossDead, true);
}

const uint16_t nt_audio_pinned[] = {
    NT_SND_sndPortalLoop, NT_SND_sndPortalOpen, NT_SND_sndPortalClose,
    NT_SND_sndExplosion, NT_SND_sndExplosionS, NT_SND_sndExplosionL,
    NT_SND_sndLevelUp, NT_SND_sndLevelUltra, NT_SND_sndClick, NT_SND_sndEmpty,
    NT_SND_sndEnemyFire, NT_SND_sndPistol, NT_SND_sndMachinegun, NT_SND_sndShotgun
};
const size_t nt_audio_pinned_count = sizeof(nt_audio_pinned) / sizeof(nt_audio_pinned[0]);

uint32_t nt_audio_ring_place(uint32_t head, uint32_t floor, uint32_t capacity, uint32_t bytes)
{
    return head + bytes > capacity ? floor : head;
}
