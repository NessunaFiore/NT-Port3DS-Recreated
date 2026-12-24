#ifndef NT3DS_AUDIO_H
#define NT3DS_AUDIO_H

/* Thin ndsp layer: DSP-ADPCM SFX cache + music/ambience streaming from romfs:/audio/. */
#include "nt_audio.h"

typedef struct Nt3dsAudioStats {
    uint32_t cache_bytes, load_failures, last_update_us, peak_update_us;
    uint16_t voices;
} Nt3dsAudioStats;

/* Returns false (silent mode) when the DSP firmware is missing; every other call stays safe. */
bool nt3ds_audio_init(void);
void nt3ds_audio_exit(void);
/* Drains the queue and applies the music state. Call once per rendered frame. */
void nt3ds_audio_update(NtSfxQueue *queue, const NtMusicState *music, unsigned logic_ticks);
void nt3ds_audio_stop_sfx(void);
void nt3ds_audio_set_settings(const NtAudioSettings *settings);
void nt3ds_audio_stats(Nt3dsAudioStats *out);

#endif
