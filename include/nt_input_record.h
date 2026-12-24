#ifndef NT_INPUT_RECORD_H
#define NT_INPUT_RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nt_gameplay.h"

/* Hito 12, stage B. One tick of one player's input in a fixed 8-byte packet, shared by the recorder,
   the replayer and, later, the co-op transport. The sticks and the aim are quantised, so the value a
   console simulates is the same one it sent. Fixed capacity, no allocation. */
#define NT_INPUT_PACKET_BYTES 8u
#define NT_INPUT_RECORD_CAPACITY 4096u

typedef struct NtInputRecord {
    uint8_t data[NT_INPUT_RECORD_CAPACITY][NT_INPUT_PACKET_BYTES];
    uint32_t count;
} NtInputRecord;

/* Quantises an input the way a packet carries it: this is what both consoles must simulate. */
NtGameInput nt_input_quantize(NtGameInput input);
void nt_input_encode(NtGameInput input, uint8_t out[NT_INPUT_PACKET_BYTES]);
/* False if the packet is malformed (reserved bits set or an aim out of range); never reads beyond 8 bytes. */
bool nt_input_decode(const uint8_t in[NT_INPUT_PACKET_BYTES], NtGameInput *out);

void nt_input_record_reset(NtInputRecord *record);
bool nt_input_record_push(NtInputRecord *record, NtGameInput input);
bool nt_input_record_get(const NtInputRecord *record, uint32_t tick, NtGameInput *out);

#endif
