#include "nt_profile.h"
#include <stdio.h>
#include <string.h>

static uint32_t crc32_of(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    unsigned b;
    for (i = 0u; i < size; ++i) {
        crc ^= data[i];
        for (b = 0u; b < 8u; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static void put32(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0u; i < 4u; ++i) p[i] = (uint8_t)(v >> (8u * i));
}
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static unsigned get16(const uint8_t *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }

void nt_profile_default(NtProfile *profile)
{
    memset(profile, 0, sizeof(*profile));
    profile->proto_weapon = NT_PROFILE_RUSTY_REVOLVER;
    profile->races = (1u << 1) | (1u << 2); /* scrInit.gml:174-176: Fish and Crystal */
}

/* The unlock block after the records, both directions. */
static void unlock_io(uint8_t *p, NtProfile *f, bool write)
{
    unsigned i;
    uint32_t low = (uint32_t)f->achievements, high = (uint32_t)(f->achievements >> 32);
    uint32_t *const words[5] = {&f->races, &f->skins_b, &low, &high, &f->bandit_kills};
    for (i = 0u; i < 5u; ++i, p += 4) {
        if (write) put32(p, *words[i]);
        else *words[i] = get32(p);
    }
    for (i = 0u; i < NT_PROFILE_RACES; ++i, p += 2) {
        if (write) put16(p, f->crowns[i]);
        else f->crowns[i] = (uint16_t)get16(p);
    }
    for (i = 0u; i < NT_PROFILE_RACES; ++i, p += 2) {
        if (write) put16(p, f->gold[i]);
        else f->gold[i] = (uint16_t)get16(p);
    }
    for (i = 0u; i < 8u; ++i) { /* two skin picks a byte */
        if (write) p[i] = (uint8_t)((f->skin_pick[i * 2u] & 1u) | ((f->skin_pick[i * 2u + 1u] & 1u) << 1));
        else {
            f->skin_pick[i * 2u] = p[i] & 1u;
            f->skin_pick[i * 2u + 1u] = (p[i] >> 1) & 1u;
        }
    }
    f->achievements = (uint64_t)low | ((uint64_t)high << 32);
}

/* One record, both directions, so the two can never disagree. */
static void race_io(uint8_t *p, NtRaceStats *s, bool write, bool with_uniq)
{
    uint32_t *const words[10] = {&s->kills, &s->loops, &s->runs, &s->deaths, &s->wins,
        &s->time_ticks, &s->hard_runs, &s->streak, &s->best_streak, &s->fast_ticks};
    NtBestRun *const bests[2] = {&s->best, &s->hard_best};
    unsigned i;
    for (i = 0u; i < 10u; ++i, p += 4) {
        if (write) put32(p, *words[i]);
        else *words[i] = get32(p);
    }
    for (i = 0u; i < 2u; ++i, p += 8) {
        if (write) {
            put32(p, bests[i]->kills);
            p[4] = bests[i]->area; p[5] = bests[i]->sub;
            put16(p + 6, bests[i]->loop);
        } else {
            bests[i]->kills = get32(p);
            bests[i]->area = p[4]; bests[i]->sub = p[5];
            bests[i]->loop = (uint16_t)get16(p + 6);
        }
    }
    if (!with_uniq) return;
    if (write) put32(p, s->uniq);
    else s->uniq = get32(p);
}

static void best_io(uint8_t *p, NtBestRun *best, bool write)
{
    if (write) {
        put32(p, best->kills);
        p[4] = best->area; p[5] = best->sub;
        put16(p + 6, best->loop);
    } else {
        best->kills = get32(p);
        best->area = p[4]; best->sub = p[5];
        best->loop = (uint16_t)get16(p + 6);
    }
}

static void special_io(uint8_t *p, NtRaceStats *s, bool write)
{
    if (write) { put32(p, s->days); put32(p + 4, s->weeks); }
    else { s->days = get32(p); s->weeks = get32(p + 4); }
    best_io(p + 8, &s->day_best, write);
    best_io(p + 16, &s->week_best, write);
}

size_t nt_profile_encode(const NtProfile *profile, uint8_t *out, size_t size)
{
    unsigned i;
    if (!profile || !out || size < NT_PROFILE_BYTES) return 0u;
    memcpy(out, "NT3P", 4u);
    put16(out + 4, NT_PROFILE_VERSION);
    put16(out + 6, NT_PROFILE_BYTES - 12u);
    out[12] = profile->hard_unlocked ? 1u : 0u;
    put16(out + 13, profile->proto_weapon);
    out[15] = profile->proto_cursed ? 1u : 0u;
    for (i = 0u; i < NT_PROFILE_RACES; ++i) {
        NtRaceStats copy = profile->race[i];
        race_io(out + 16u + i * NT_PROFILE_RECORD, &copy, true, true);
        special_io(out + NT_PROFILE_V3_BYTES + i * NT_PROFILE_SPECIAL_RECORD, &copy, true);
    }
    {
        NtProfile copy = *profile;
        unlock_io(out + 16u + NT_PROFILE_RACES * NT_PROFILE_RECORD, &copy, true);
    }
    put32(out + 8, crc32_of(out + 12, NT_PROFILE_BYTES - 12u));
    return NT_PROFILE_BYTES;
}

bool nt_profile_decode(NtProfile *profile, const uint8_t *data, size_t size)
{
    size_t need;
    unsigned version, i;
    if (!profile) return false;
    nt_profile_default(profile);
    if (!data || size < NT_PROFILE_V1_BYTES || memcmp(data, "NT3P", 4u) != 0) return false;
    version = get16(data + 4);
    /* v1 had no statistics, v2 no unlocks. */
    need = version == 1u ? NT_PROFILE_V1_BYTES : version == 2u ? NT_PROFILE_V2_BYTES :
        version == 3u ? NT_PROFILE_V3_BYTES : NT_PROFILE_BYTES;
    if (version < 1u || version > NT_PROFILE_VERSION || size < need ||
        get16(data + 6) != need - 12u || crc32_of(data + 12, need - 12u) != get32(data + 8))
        return false;
    profile->hard_unlocked = data[12] ? 1u : 0u;
    profile->proto_weapon = (uint16_t)get16(data + 13);
    profile->proto_cursed = data[15] ? 1u : 0u;
    for (i = 0u; version == 2u && i < NT_PROFILE_V2_RACES; ++i)
        race_io((uint8_t *)data + 16u + i * NT_PROFILE_V2_RECORD, &profile->race[i], false, false);
    if (version >= 3u) {
        for (i = 0u; i < NT_PROFILE_RACES; ++i)
            race_io((uint8_t *)data + 16u + i * NT_PROFILE_RECORD, &profile->race[i], false, true);
        unlock_io((uint8_t *)data + 16u + NT_PROFILE_RACES * NT_PROFILE_RECORD, profile, false);
    }
    for (i = 0u; version >= 4u && i < NT_PROFILE_RACES; ++i)
        special_io((uint8_t *)data + NT_PROFILE_V3_BYTES + i * NT_PROFILE_SPECIAL_RECORD,
            &profile->race[i], false);
    return true;
}

static NtRaceStats *stats_of(NtProfile *profile, unsigned race_id)
{
    return profile && race_id >= 1u && race_id <= NT_PROFILE_RACES ?
        &profile->race[race_id - 1u] : NULL;
}

void nt_profile_run_start(NtProfile *profile, unsigned race_id, bool hard)
{
    NtRaceStats *s = stats_of(profile, race_id);
    if (!s) return;
    ++s->runs;
    if (hard) ++s->hard_runs;
}

void nt_profile_run_special(NtProfile *profile, unsigned race_id, unsigned special)
{
    NtRaceStats *s = stats_of(profile, race_id);
    if (!s) return;
    if (special == 1u) ++s->days;
    else if (special == 2u) ++s->weeks;
}

void nt_profile_add_loops(NtProfile *profile, unsigned race_id, unsigned loops)
{
    NtRaceStats *s = stats_of(profile, race_id);
    if (s) s->loops += loops;
}

void nt_profile_run_end(NtProfile *profile, unsigned race_id, const NtRunEnd *run)
{
    NtRaceStats *s = stats_of(profile, race_id);
    NtBestRun *best;
    if (!s || !run) return;
    s->time_ticks += run->ticks;
    best = run->hard ? &s->hard_best : &s->best;
    if (run->kills > best->kills) {
        best->kills = run->kills;
        best->area = run->area;
        best->sub = run->sub;
        best->loop = run->loop;
    }
    if (run->special) { /* scrPlayerUpdateBestRunStats.gml:14-23 */
        NtBestRun *special = run->special == 1u ? &s->day_best : &s->week_best;
        if (run->kills > special->kills) {
            special->kills = run->kills;
            special->area = run->area;
            special->sub = run->sub;
            special->loop = run->loop;
        }
    }
    s->kills += run->kills;
    if (run->won) {
        ++s->wins;
        if (++s->streak > s->best_streak) s->best_streak = s->streak;
        if (!s->fast_ticks || run->ticks < s->fast_ticks) s->fast_ticks = run->ticks;
    } else {
        if (run->died) ++s->deaths;
        s->streak = 0u;
    }
}

void nt_profile_map_name(char *out, size_t size, const NtBestRun *run, bool hard)
{
    int n;
    if (run->area == 106u) n = snprintf(out, size, "HQ%u", run->sub);
    else if (run->area == 107u) n = snprintf(out, size, "$$$");
    else if (run->area == 100u) n = snprintf(out, size, "???");
    else if (run->area > 100u) n = snprintf(out, size, "%u-?", run->area - 100u);
    else n = snprintf(out, size, "%u-%u", run->area, run->sub);
    if (run->loop && n > 0 && (size_t)n < size)
        (void)snprintf(out + n, size - (size_t)n, " %c%u", hard ? 'H' : 'L', run->loop);
}

bool nt_profile_reach_loop(NtProfile *profile, unsigned loops)
{
    if (!profile || profile->hard_unlocked || loops < 2u) return false;
    profile->hard_unlocked = 1u;
    return true;
}
