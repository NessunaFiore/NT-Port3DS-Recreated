#ifndef NT_AUDIO_H
#define NT_AUDIO_H

/* Portable audio rules (no libctru). Source: scripts/snd_play*, objects/MusCont, UberCont/Step_0.gml. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nt_sound_data.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum NtSfxMode {
    NT_SFX_PLAY = 0,     /* snd_play */
    NT_SFX_GUN,          /* snd_play_gun: ducks mainvol to 0.3 */
    NT_SFX_GUN_BIG,      /* snd_play_gun_big: 0.33 */
    NT_SFX_GUN_SMALL,    /* snd_play_gun_small: 0.6 */
    NT_SFX_HIT,          /* snd_play_hit: distance attenuation over 320 px */
    NT_SFX_HIT_BIG,      /* snd_play_hit_big: falloff 320..64000, effectively none */
    NT_SFX_PITCH,        /* snd_play_pitch */
    NT_SFX_LOOP,         /* snd_play_loop */
    NT_SFX_STOP          /* snd_stop */
} NtSfxMode;

typedef struct NtSfxEvent {
    uint16_t id;
    uint8_t mode;
    float random_pitch;  /* script argument; 0.2 by default */
    float gain;          /* script _gain argument */
    float distance;      /* emitter to player, for NT_SFX_HIT */
} NtSfxEvent;

#define NT_SFX_QUEUE_CAPACITY 48u

typedef struct NtSfxQueue {
    NtSfxEvent events[NT_SFX_QUEUE_CAPACITY];
    uint16_t count;
    uint32_t dropped;
} NtSfxQueue;

/* GML plays one instance per asset (audio_stop_sound before play): the queue keeps the last one. */
void nt_sfx_push(NtSfxQueue *queue, uint16_t id, NtSfxMode mode, float random_pitch,
    float gain, float distance);

typedef struct NtAudioSettings {
    float master, music, ambient, sfx; /* opt_volume, opt_musvol, opt_ambvol, opt_sndvol: default 1 */
} NtAudioSettings;

void nt_audio_settings_default(NtAudioSettings *settings);

#define NT_AUDIO_SFX_VOICES 20u
#define NT_AUDIO_SFX_ARENA_BYTES (2u * 1024u * 1024u)

/* Loaded once at boot and never evicted: big or very frequent effects (no SD read mid-game). */
extern const uint16_t nt_audio_pinned[];
extern const size_t nt_audio_pinned_count;
/* Ring arena: where the next sound goes; it wraps back to the pinned floor, not to 0. */
uint32_t nt_audio_ring_place(uint32_t head, uint32_t floor, uint32_t capacity, uint32_t bytes);

typedef struct NtVoice {
    uint16_t id;
    uint8_t active, loop, on_emitter;
    float gain;   /* voice gain before emitter and master */
    float pitch;
    uint32_t age;
} NtVoice;

typedef struct NtMixer {
    NtVoice voices[NT_AUDIO_SFX_VOICES];
    float mainvol;  /* UberCont.mainvol */
    uint32_t clock, rng, stolen;
} NtMixer;

void nt_mixer_init(NtMixer *mixer, uint32_t seed);
/* Returns the voice that must (re)start, or -1. STOP events return the voice that must stop. */
int nt_mixer_apply(NtMixer *mixer, const NtAudioSettings *settings, const NtSfxEvent *event);
/* One 30 Hz tick: UberCont/Step_0.gml:97-99. */
void nt_mixer_tick(NtMixer *mixer);
float nt_mixer_voice_gain(const NtMixer *mixer, const NtAudioSettings *settings, size_t voice);
void nt_mixer_voice_done(NtMixer *mixer, size_t voice);
size_t nt_mixer_active_voices(const NtMixer *mixer);

typedef enum NtMusicScene {
    NT_MUSIC_SCENE_MENU = 0,
    NT_MUSIC_SCENE_GAME,
    NT_MUSIC_SCENE_GAMEOVER,
    NT_MUSIC_SCENE_CREDITS
} NtMusicScene;

typedef struct NtMusicInput {
    uint8_t scene;      /* NtMusicScene */
    int16_t area;       /* GameCont.area */
    uint8_t rogue;      /* Rogue in HQ uses mus106b */
    uint8_t boss_alive; /* an awake boss is on screen */
    uint8_t ducked;     /* paused, loading or spiral */
} NtMusicInput;

typedef struct NtMusicState {
    uint16_t song, amb;
    uint8_t song_loop;
    uint32_t song_serial, amb_serial; /* bumped on every (re)start */
    float ambfilter;
    int16_t area;
    uint8_t scene, boss_alive;
    uint16_t theme_ticks, bossdead_ticks;
} NtMusicState;

void nt_music_init(NtMusicState *state);
void nt_music_step(NtMusicState *state, const NtMusicInput *input, NtSfxQueue *sfx);

#ifdef __cplusplus
}
#endif
#endif
