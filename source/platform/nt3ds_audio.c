#include "nt3ds_audio.h"
#include <3ds.h>
#include <stdio.h>
#include <string.h>

/* Channels: 0..19 SFX, 20-21 music L/R, 22-23 ambience L/R (24 DSP channels). */
#define SFX_ARENA_BYTES NT_AUDIO_SFX_ARENA_BYTES
#define CACHE_ENTRIES 128u
#define STREAM_BUFFERS 3u
#define STREAM_BYTES 0x2000u /* 1024 ADPCM frames = 14336 samples = 0.65 s at 22050 Hz */

/* File layout written by tools/dsp_adpcm_enc.c (little endian). */
typedef struct NtaHeader {
    char magic[4];
    uint32_t rate, channels, samples;
    int16_t coefs[2][16];
} NtaHeader;

typedef struct CacheEntry {
    uint16_t id;
    uint8_t used;
    uint32_t offset, bytes, rate, samples;
    u16 coefs[16];
} CacheEntry;

typedef struct Stream {
    FILE *file;
    NtaHeader header;
    uint32_t total_frames, next_frame, start_frame, serial;
    uint8_t first_channel, loop, fresh, next_buffer;
    u8 *data; /* channels x buffers x STREAM_BYTES, linear memory */
    ndspWaveBuf wave[2][STREAM_BUFFERS];
    ndspAdpcmData context[2][STREAM_BUFFERS];
} Stream;

static struct {
    bool enabled;
    u8 *arena;
    uint32_t arena_head, arena_floor;
    CacheEntry cache[CACHE_ENTRIES];
    ndspWaveBuf wave[NT_AUDIO_SFX_VOICES];
    ndspAdpcmData context[NT_AUDIO_SFX_VOICES];
    int voice_entry[NT_AUDIO_SFX_VOICES];
    NtMixer mixer;
    NtAudioSettings settings;
    Stream music, ambience;
    Nt3dsAudioStats stats;
} g_audio;

static void channel_volume(int channel, float left, float right)
{
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = left;
    mix[1] = right;
    ndspChnSetMix(channel, mix);
}

static void setup_channel(int channel, uint32_t rate, const u16 *coefs)
{
    ndspChnReset(channel);
    ndspChnSetInterp(channel, NDSP_INTERP_LINEAR);
    ndspChnSetFormat(channel, NDSP_FORMAT_MONO_ADPCM);
    ndspChnSetRate(channel, (float)rate);
    ndspChnSetAdpcmCoefs(channel, (u16 *)coefs);
}

static bool open_nta(const char *name, FILE **file, NtaHeader *header)
{
    char path[96];
    snprintf(path, sizeof(path), "romfs:/audio/%s.nta", name);
    *file = fopen(path, "rb");
    if (!*file) return false;
    if (fread(header, sizeof(*header), 1, *file) != 1 || memcmp(header->magic, "NTA1", 4) != 0 ||
        header->channels < 1u || header->channels > 2u || !header->samples) {
        fclose(*file);
        *file = NULL;
        return false;
    }
    return true;
}

static void evict_range(uint32_t offset, uint32_t bytes)
{
    size_t i, v;
    for (i = 0u; i < CACHE_ENTRIES; ++i) {
        CacheEntry *e = &g_audio.cache[i];
        if (!e->used || e->offset >= offset + bytes || offset >= e->offset + e->bytes) continue;
        for (v = 0u; v < NT_AUDIO_SFX_VOICES; ++v) {
            if (g_audio.voice_entry[v] != (int)i) continue;
            ndspChnWaveBufClear((int)v);
            g_audio.voice_entry[v] = -1;
            nt_mixer_voice_done(&g_audio.mixer, v);
        }
        e->used = 0u;
    }
}

/* Ring arena: no per-frame allocation and no fragmentation. SFX use channel 0 of the file. */
static int cache_sound(uint16_t id)
{
    FILE *file = NULL;
    NtaHeader header;
    CacheEntry *entry = NULL;
    uint32_t bytes, aligned;
    size_t i;
    for (i = 0u; i < CACHE_ENTRIES; ++i)
        if (g_audio.cache[i].used && g_audio.cache[i].id == id) return (int)i;
    if (!open_nta(nt_sound_info[id].name, &file, &header)) {
        ++g_audio.stats.load_failures;
        return -1;
    }
    bytes = ((header.samples + 13u) / 14u) * 8u;
    aligned = (bytes + 0x1Fu) & ~0x1Fu;
    if (aligned > SFX_ARENA_BYTES / 2u) {
        fclose(file);
        ++g_audio.stats.load_failures;
        return -1;
    }
    g_audio.arena_head = nt_audio_ring_place(g_audio.arena_head, g_audio.arena_floor,
        SFX_ARENA_BYTES, aligned);
    evict_range(g_audio.arena_head, aligned);
    for (i = 0u; i < CACHE_ENTRIES && !entry; ++i)
        if (!g_audio.cache[i].used) entry = &g_audio.cache[i];
    if (!entry) { /* table full: drop the entry just ahead of the write head */
        evict_range(g_audio.arena_head, SFX_ARENA_BYTES / 8u);
        for (i = 0u; i < CACHE_ENTRIES && !entry; ++i)
            if (!g_audio.cache[i].used) entry = &g_audio.cache[i];
    }
    if (!entry || fread(g_audio.arena + g_audio.arena_head, 1, bytes, file) != bytes) {
        fclose(file);
        ++g_audio.stats.load_failures;
        return -1;
    }
    fclose(file);
    DSP_FlushDataCache(g_audio.arena + g_audio.arena_head, aligned);
    entry->used = 1u;
    entry->id = id;
    entry->offset = g_audio.arena_head;
    entry->bytes = aligned;
    entry->rate = header.rate;
    entry->samples = header.samples;
    for (i = 0u; i < 16u; ++i) entry->coefs[i] = (u16)header.coefs[0][i];
    g_audio.arena_head += aligned;
    g_audio.stats.cache_bytes = g_audio.arena_head > g_audio.stats.cache_bytes ?
        g_audio.arena_head : g_audio.stats.cache_bytes;
    return (int)(entry - g_audio.cache);
}

static void start_voice(int v)
{
    const NtVoice *voice = &g_audio.mixer.voices[v];
    ndspWaveBuf *wave = &g_audio.wave[v];
    CacheEntry *entry;
    int slot;
    ndspChnWaveBufClear(v);
    g_audio.voice_entry[v] = -1;
    if (!voice->active) return;
    /* A muted one-shot never reaches the DSP (loops stay: the slider can come back up). */
    if (!voice->loop && (g_audio.settings.master <= 0.0f || voice->gain <= 0.0f ||
        (voice->on_emitter && g_audio.settings.sfx <= 0.0f))) {
        nt_mixer_voice_done(&g_audio.mixer, (size_t)v);
        return;
    }
    slot = cache_sound(voice->id);
    if (slot < 0) {
        nt_mixer_voice_done(&g_audio.mixer, (size_t)v);
        return;
    }
    entry = &g_audio.cache[slot];
    setup_channel(v, entry->rate, entry->coefs);
    ndspChnSetRate(v, (float)entry->rate * voice->pitch);
    memset(wave, 0, sizeof(*wave));
    memset(&g_audio.context[v], 0, sizeof(g_audio.context[v]));
    g_audio.context[v].index = g_audio.arena[entry->offset];
    wave->data_vaddr = g_audio.arena + entry->offset;
    wave->nsamples = entry->samples;
    wave->adpcm_data = &g_audio.context[v];
    wave->looping = voice->loop != 0u;
    g_audio.voice_entry[v] = slot;
    /* The volume goes in before the buffer: a reset channel must never be heard at its default mix. */
    {
        const float gain = nt_mixer_voice_gain(&g_audio.mixer, &g_audio.settings, (size_t)v);
        channel_volume(v, gain, gain);
    }
    ndspChnWaveBufAdd(v, wave);
}

static void stream_stop(Stream *stream)
{
    int c;
    for (c = 0; c < 2; ++c) ndspChnWaveBufClear(stream->first_channel + c);
    memset(stream->wave, 0, sizeof(stream->wave));
    if (stream->file) fclose(stream->file);
    stream->file = NULL;
}

static void stream_fill(Stream *stream)
{
    unsigned n;
    if (!stream->file) return;
    for (n = 0u; n < STREAM_BUFFERS; ++n) {
        const unsigned b = stream->next_buffer;
        uint32_t frames, samples, c;
        if (stream->wave[0][b].status == NDSP_WBUF_QUEUED || stream->wave[0][b].status == NDSP_WBUF_PLAYING ||
            (stream->header.channels == 2u && (stream->wave[1][b].status == NDSP_WBUF_QUEUED ||
             stream->wave[1][b].status == NDSP_WBUF_PLAYING)))
            break;
        if (stream->next_frame >= stream->total_frames) {
            if (!stream->loop) break;
            stream->next_frame = 0u;
            stream->fresh = 1u;
        }
        frames = stream->total_frames - stream->next_frame;
        if (frames > STREAM_BYTES / 8u) frames = STREAM_BYTES / 8u;
        samples = frames * 14u;
        if (stream->next_frame + frames == stream->total_frames)
            samples = stream->header.samples - stream->next_frame * 14u;
        for (c = 0u; c < stream->header.channels; ++c) {
            u8 *dst = stream->data + (c * STREAM_BUFFERS + b) * STREAM_BYTES;
            ndspWaveBuf *wave = &stream->wave[c][b];
            const long at = (long)(sizeof(NtaHeader) +
                (size_t)(c * stream->total_frames + stream->next_frame) * 8u);
            if (fseek(stream->file, at, SEEK_SET) != 0 || fread(dst, 8u, frames, stream->file) != frames) {
                ++g_audio.stats.load_failures;
                stream_stop(stream);
                return;
            }
            DSP_FlushDataCache(dst, frames * 8u);
            memset(wave, 0, sizeof(*wave));
            wave->data_vaddr = dst;
            wave->nsamples = samples;
            if (stream->fresh) {
                memset(&stream->context[c][b], 0, sizeof(stream->context[c][b]));
                stream->context[c][b].index = dst[0];
                wave->adpcm_data = &stream->context[c][b];
            }
            ndspChnWaveBufAdd(stream->first_channel + (int)c, wave);
        }
        stream->fresh = 0u;
        stream->next_frame += frames;
        stream->next_buffer = (uint8_t)((b + 1u) % STREAM_BUFFERS);
    }
}

static void stream_volume(const Stream *stream, float gain)
{
    if (!stream->file) return;
    if (stream->header.channels == 2u) {
        channel_volume(stream->first_channel, gain, 0.0f);
        channel_volume(stream->first_channel + 1, 0.0f, gain);
    } else {
        channel_volume(stream->first_channel, gain, gain);
    }
}

static void stream_start(Stream *stream, uint16_t id, bool loop, bool random_offset, float gain)
{
    uint32_t c, i;
    stream_stop(stream);
    if (id == NT_SND_NONE) return;
    if (!open_nta(nt_sound_info[id].name, &stream->file, &stream->header)) {
        ++g_audio.stats.load_failures;
        return;
    }
    stream->total_frames = (stream->header.samples + 13u) / 14u;
    stream->next_frame = 0u;
    if (random_offset) /* snd_play_ambience: random track position */
        stream->next_frame = (uint32_t)(svcGetSystemTick() % stream->total_frames);
    stream->loop = loop ? 1u : 0u;
    stream->fresh = 1u;
    stream->next_buffer = 0u;
    for (c = 0u; c < stream->header.channels; ++c) {
        u16 coefs[16];
        for (i = 0u; i < 16u; ++i) coefs[i] = (u16)stream->header.coefs[c][i];
        setup_channel(stream->first_channel + (int)c, stream->header.rate, coefs);
    }
    stream_volume(stream, gain); /* before the first buffer is queued */
    stream_fill(stream);
}


bool nt3ds_audio_init(void)
{
    const size_t stream_size = 2u * STREAM_BUFFERS * STREAM_BYTES;
    size_t v;
    memset(&g_audio, 0, sizeof(g_audio));
    nt_audio_settings_default(&g_audio.settings);
    nt_mixer_init(&g_audio.mixer, (uint32_t)svcGetSystemTick());
    for (v = 0u; v < NT_AUDIO_SFX_VOICES; ++v) g_audio.voice_entry[v] = -1;
    g_audio.music.first_channel = 20u;
    g_audio.ambience.first_channel = 22u;
    if (R_FAILED(ndspInit())) return false; /* no sdmc:/3ds/dspfirm.cdc */
    g_audio.arena = (u8 *)linearAlloc(SFX_ARENA_BYTES);
    g_audio.music.data = (u8 *)linearAlloc(stream_size);
    g_audio.ambience.data = (u8 *)linearAlloc(stream_size);
    if (!g_audio.arena || !g_audio.music.data || !g_audio.ambience.data) {
        g_audio.enabled = true;
        nt3ds_audio_exit();
        return false;
    }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    g_audio.enabled = true;
    for (v = 0u; v < nt_audio_pinned_count; ++v) (void)cache_sound(nt_audio_pinned[v]);
    g_audio.arena_floor = g_audio.arena_head;
    return true;
}

void nt3ds_audio_exit(void)
{
    if (!g_audio.enabled) return;
    nt3ds_audio_stop_sfx();
    stream_stop(&g_audio.music);
    stream_stop(&g_audio.ambience);
    ndspExit();
    if (g_audio.arena) linearFree(g_audio.arena);
    if (g_audio.music.data) linearFree(g_audio.music.data);
    if (g_audio.ambience.data) linearFree(g_audio.ambience.data);
    g_audio.enabled = false;
}

void nt3ds_audio_stop_sfx(void)
{
    size_t v;
    if (!g_audio.enabled) return;
    for (v = 0u; v < NT_AUDIO_SFX_VOICES; ++v) {
        ndspChnWaveBufClear((int)v);
        g_audio.voice_entry[v] = -1;
        nt_mixer_voice_done(&g_audio.mixer, v);
    }
}

void nt3ds_audio_update(NtSfxQueue *queue, const NtMusicState *music, unsigned logic_ticks)
{
    size_t i;
    u64 begin;
    if (!g_audio.enabled) {
        if (queue) queue->count = 0u;
        return;
    }
    begin = svcGetSystemTick();
    while (logic_ticks--) nt_mixer_tick(&g_audio.mixer);
    for (i = 0u; i < NT_AUDIO_SFX_VOICES; ++i) {
        if (g_audio.mixer.voices[i].active && g_audio.wave[i].status == NDSP_WBUF_DONE) {
            nt_mixer_voice_done(&g_audio.mixer, i);
            g_audio.voice_entry[i] = -1;
        }
    }
    if (queue) {
        for (i = 0u; i < queue->count; ++i) {
            const int v = nt_mixer_apply(&g_audio.mixer, &g_audio.settings, &queue->events[i]);
            if (v >= 0) start_voice(v);
        }
        queue->count = 0u;
    }
    if (music) {
        if (music->song_serial != g_audio.music.serial) {
            g_audio.music.serial = music->song_serial;
            stream_start(&g_audio.music, music->song, music->song_loop != 0u, false,
                g_audio.settings.master * g_audio.settings.music);
        }
        if (music->amb_serial != g_audio.ambience.serial) {
            g_audio.ambience.serial = music->amb_serial;
            stream_start(&g_audio.ambience, music->amb, true, true,
                g_audio.settings.master * g_audio.settings.ambient * music->ambfilter);
        }
        stream_volume(&g_audio.music, g_audio.settings.master * g_audio.settings.music);
        stream_volume(&g_audio.ambience,
            g_audio.settings.master * g_audio.settings.ambient * music->ambfilter);
    }
    stream_fill(&g_audio.music);
    stream_fill(&g_audio.ambience);
    for (i = 0u; i < NT_AUDIO_SFX_VOICES; ++i) {
        float gain;
        if (!g_audio.mixer.voices[i].active) continue;
        gain = nt_mixer_voice_gain(&g_audio.mixer, &g_audio.settings, i);
        channel_volume((int)i, gain, gain);
    }
    g_audio.stats.voices = (uint16_t)nt_mixer_active_voices(&g_audio.mixer);
    g_audio.stats.last_update_us = (uint32_t)((svcGetSystemTick() - begin) / CPU_TICKS_PER_USEC);
    if (g_audio.stats.last_update_us > g_audio.stats.peak_update_us)
        g_audio.stats.peak_update_us = g_audio.stats.last_update_us;
}

void nt3ds_audio_set_settings(const NtAudioSettings *settings)
{
    if (settings) g_audio.settings = *settings;
}

void nt3ds_audio_stats(Nt3dsAudioStats *out)
{
    if (out) *out = g_audio.stats;
}
