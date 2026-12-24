#include "nt_coop.h"

#include "nt_fingerprint.h"

#include <string.h>

#define MAGIC0 0x4Eu
#define MAGIC1 0x54u
#define VERSION 1u
#define PKT_INPUT 1u
#define PKT_HELLO 2u
#define HEADER_BYTES 24u

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void neutral(uint8_t out[NT_INPUT_PACKET_BYTES])
{
    NtGameInput zero;
    memset(&zero, 0, sizeof(zero));
    nt_input_encode(zero, out);
}

void nt_coop_init(NtCoop *coop, uint8_t role)
{
    uint32_t t;
    if (!coop) return;
    memset(coop, 0, sizeof(*coop));
    coop->role = role;
    for (t = 0u; t < NT_COOP_DELAY_TICKS; ++t) { /* the first ticks run on neutral inputs on both sides */
        neutral(coop->local[t]);
        neutral(coop->remote[t]);
        coop->remote_tick[t] = t;
        coop->remote_valid[t] = 1u;
    }
    coop->next_local = NT_COOP_DELAY_TICKS;
    coop->remote_next = NT_COOP_DELAY_TICKS;
    coop->peer_next = NT_COOP_DELAY_TICKS;
}

static void check_fp(NtCoop *coop, unsigned slot)
{
    if (coop->has_lfp[slot] && coop->has_pfp[slot] && coop->lfp_tick[slot] == coop->pfp_tick[slot] &&
        coop->lfp[slot] != coop->pfp[slot])
        coop->desynced = 1u;
}

bool nt_coop_takes_input(const NtCoop *coop)
{
    return coop && coop->next_local < coop->tick + NT_COOP_DELAY_TICKS;
}

bool nt_coop_try_step(NtCoop *coop, NtGame *game, NtGameInput local)
{
    NtGameInput mine, theirs;
    const unsigned r = (unsigned)(coop ? coop->tick % NT_COOP_RING : 0u);
    if (!coop || !game) return false;
    if (coop->next_local < coop->tick + NT_COOP_DELAY_TICKS) { /* record this console's input for a later tick */
        nt_input_encode(local, coop->local[coop->next_local % NT_COOP_RING]);
        ++coop->next_local;
    }
    if (!coop->remote_valid[r] || coop->remote_tick[r] != coop->tick) { /* the peer's input has not arrived */
        ++coop->stall_ticks;
        return false;
    }
    (void)nt_input_decode(coop->local[r], &mine);
    (void)nt_input_decode(coop->remote[r], &theirs);
    if (coop->role == NT_COOP_ROLE_HOST) nt_game_step2(game, mine, theirs);
    else nt_game_step2(game, theirs, mine);
    coop->step_pickup[0] = (coop->role == NT_COOP_ROLE_HOST ? mine : theirs).pickup_pressed ? 1u : 0u;
    coop->step_pickup[1] = (coop->role == NT_COOP_ROLE_HOST ? theirs : mine).pickup_pressed ? 1u : 0u;
    coop->remote_valid[r] = 0u;
    if (coop->tick % NT_COOP_FP_PERIOD == NT_COOP_FP_PERIOD - 1u) {
        const unsigned slot = (unsigned)((coop->tick / NT_COOP_FP_PERIOD) % 4u);
        coop->lfp_tick[slot] = coop->tick;
        coop->lfp[slot] = nt_game_fingerprint(game);
        coop->has_lfp[slot] = 1u;
        coop->last_fp_tick = coop->tick; coop->last_fp = coop->lfp[slot]; coop->has_last_fp = 1u;
        check_fp(coop, slot);
    }
    ++coop->tick;
    return true;
}

void nt_coop_restart(NtCoop *coop, uint8_t epoch)
{
    uint8_t role;
    if (!coop) return;
    role = coop->role;
    nt_coop_init(coop, role);
    coop->epoch = epoch;
}

size_t nt_coop_make_packet(NtCoop *coop, uint8_t out[NT_COOP_PACKET_MAX])
{
    uint32_t first, count, i;
    if (!coop || !out) return 0u;
    first = coop->peer_next;
    if (first + NT_COOP_INPUTS_PER_PACKET < coop->next_local) first = coop->next_local - NT_COOP_INPUTS_PER_PACKET;
    count = coop->next_local > first ? coop->next_local - first : 0u;
    memset(out, 0, HEADER_BYTES);
    out[0] = MAGIC0; out[1] = MAGIC1; out[2] = VERSION; out[3] = PKT_INPUT;
    out[4] = (uint8_t)count;
    out[5] = coop->has_last_fp ? 1u : 0u;
    out[6] = coop->local_paused ? 1u : 0u;
    out[7] = coop->epoch;
    put_u32(out + 8, first);
    put_u32(out + 12, coop->remote_next); /* ack: what we have of the peer's inputs, in order */
    put_u32(out + 16, coop->last_fp_tick);
    put_u32(out + 20, coop->last_fp);
    for (i = 0u; i < count; ++i) memcpy(out + HEADER_BYTES + i * NT_INPUT_PACKET_BYTES,
        coop->local[(first + i) % NT_COOP_RING], NT_INPUT_PACKET_BYTES);
    return HEADER_BYTES + (size_t)count * NT_INPUT_PACKET_BYTES;
}

bool nt_coop_receive(NtCoop *coop, const uint8_t *packet, size_t size)
{
    uint32_t first, count, i, ack;
    if (!coop || !packet || size < HEADER_BYTES) return false;
    if (packet[0] != MAGIC0 || packet[1] != MAGIC1 || packet[2] != VERSION || packet[3] != PKT_INPUT) return false;
    if (packet[7] != coop->epoch) return false; /* sent before the last resync */
    count = packet[4];
    if (count > NT_COOP_INPUTS_PER_PACKET || size != HEADER_BYTES + (size_t)count * NT_INPUT_PACKET_BYTES) return false;
    first = get_u32(packet + 8);
    ack = get_u32(packet + 12);
    for (i = 0u; i < count; ++i) { /* check every input before keeping any */
        NtGameInput probe;
        if (!nt_input_decode(packet + HEADER_BYTES + i * NT_INPUT_PACKET_BYTES, &probe)) return false;
    }
    for (i = 0u; i < count; ++i) {
        const uint32_t t = first + i;
        const unsigned r = (unsigned)(t % NT_COOP_RING);
        if (t < coop->tick || t >= coop->tick + NT_COOP_RING) continue; /* already simulated, or too far ahead */
        memcpy(coop->remote[r], packet + HEADER_BYTES + i * NT_INPUT_PACKET_BYTES, NT_INPUT_PACKET_BYTES);
        coop->remote_tick[r] = t;
        coop->remote_valid[r] = 1u;
    }
    while (coop->remote_valid[coop->remote_next % NT_COOP_RING] &&
           coop->remote_tick[coop->remote_next % NT_COOP_RING] == coop->remote_next) ++coop->remote_next;
    if (ack > coop->peer_next && ack <= coop->next_local) coop->peer_next = ack;
    coop->peer_paused = packet[6] ? 1u : 0u;
    if (packet[5]) {
        const uint32_t t = get_u32(packet + 16);
        const unsigned slot = (unsigned)((t / NT_COOP_FP_PERIOD) % 4u);
        if (t % NT_COOP_FP_PERIOD == NT_COOP_FP_PERIOD - 1u) {
            coop->pfp_tick[slot] = t; coop->pfp[slot] = get_u32(packet + 20); coop->has_pfp[slot] = 1u;
            check_fp(coop, slot);
        }
    }
    return true;
}

size_t nt_coop_hello_encode(const NtCoopHello *hello, uint8_t out[NT_COOP_PACKET_MAX])
{
    if (!hello || !out) return 0u;
    memset(out, 0, HEADER_BYTES);
    out[0] = MAGIC0; out[1] = MAGIC1; out[2] = VERSION; out[3] = PKT_HELLO;
    put_u32(out + 4, hello->seed);
    out[8] = hello->host_race; out[9] = hello->guest_race;
    out[10] = hello->host_skin; out[11] = hello->guest_skin;
    out[12] = hello->hard_mode; out[13] = hello->ultra_mode; out[14] = hello->loadout_crown;
    out[16] = (uint8_t)hello->loadout_weapon; out[17] = (uint8_t)(hello->loadout_weapon >> 8);
    return HEADER_BYTES;
}

bool nt_coop_hello_decode(const uint8_t *packet, size_t size, NtCoopHello *out)
{
    if (!packet || !out || size != HEADER_BYTES) return false;
    if (packet[0] != MAGIC0 || packet[1] != MAGIC1 || packet[2] != VERSION || packet[3] != PKT_HELLO) return false;
    if (packet[8] < 1u || packet[8] > 12u || packet[9] < 1u || packet[9] > 12u || packet[8] == packet[9]) return false;
    out->seed = get_u32(packet + 4);
    out->host_race = packet[8]; out->guest_race = packet[9];
    out->host_skin = packet[10]; out->guest_skin = packet[11];
    out->hard_mode = packet[12]; out->ultra_mode = packet[13]; out->loadout_crown = packet[14];
    out->loadout_weapon = (uint16_t)(packet[16] | (packet[17] << 8));
    return true;
}
