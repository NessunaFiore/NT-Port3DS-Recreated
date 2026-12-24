#include "nt_input_record.h"

#include <math.h>
#include <string.h>

#define STICK_SCALE 127.0f
#define AIM_STEPS 65536.0f

#define BIT_AIM_VALID 0x01u
#define BIT_FIRE_PRESSED 0x02u
#define BIT_FIRE_HELD 0x04u
#define BIT_CHANGE_WEAPON 0x08u
#define BIT_ABILITY_PRESSED 0x10u
#define BIT_ABILITY_HELD 0x20u
#define BIT_PICKUP_PRESSED 0x40u
#define BITS_ALL 0x7Fu

static int8_t stick_to_byte(float value)
{
    if (!(value == value)) return 0; /* NaN */
    if (value > 1.0f) value = 1.0f;
    if (value < -1.0f) value = -1.0f;
    return (int8_t)lroundf(value * STICK_SCALE);
}

static uint16_t aim_to_word(float degrees)
{
    float wrapped;
    if (!(degrees == degrees) || degrees > 1.0e6f || degrees < -1.0e6f) return 0u;
    wrapped = fmodf(degrees, 360.0f);
    if (wrapped < 0.0f) wrapped += 360.0f;
    return (uint16_t)((uint32_t)lroundf(wrapped * AIM_STEPS / 360.0f) & 0xFFFFu);
}

void nt_input_encode(NtGameInput input, uint8_t out[NT_INPUT_PACKET_BYTES])
{
    const uint16_t aim = aim_to_word(input.aim_degrees);
    out[0] = (uint8_t)stick_to_byte(input.move_x);
    out[1] = (uint8_t)stick_to_byte(input.move_y);
    out[2] = (uint8_t)(aim & 0xFFu);
    out[3] = (uint8_t)(aim >> 8);
    out[4] = (uint8_t)((input.aim_valid ? BIT_AIM_VALID : 0u) | (input.fire_pressed ? BIT_FIRE_PRESSED : 0u) |
        (input.fire_held ? BIT_FIRE_HELD : 0u) | (input.change_weapon ? BIT_CHANGE_WEAPON : 0u) |
        (input.ability_pressed ? BIT_ABILITY_PRESSED : 0u) | (input.ability_held ? BIT_ABILITY_HELD : 0u) |
        (input.pickup_pressed ? BIT_PICKUP_PRESSED : 0u));
    out[5] = out[6] = out[7] = 0u; /* reserved */
}

bool nt_input_decode(const uint8_t in[NT_INPUT_PACKET_BYTES], NtGameInput *out)
{
    NtGameInput result;
    if ((in[4] & ~BITS_ALL) || in[5] || in[6] || in[7]) return false;
    if ((int8_t)in[0] == -128 || (int8_t)in[1] == -128) return false; /* -128 is never produced */
    memset(&result, 0, sizeof(result));
    result.move_x = (float)(int8_t)in[0] / STICK_SCALE;
    result.move_y = (float)(int8_t)in[1] / STICK_SCALE;
    result.aim_degrees = (float)((uint16_t)in[2] | ((uint16_t)in[3] << 8)) * 360.0f / AIM_STEPS;
    result.aim_valid = (in[4] & BIT_AIM_VALID) != 0u;
    result.fire_pressed = (in[4] & BIT_FIRE_PRESSED) != 0u;
    result.fire_held = (in[4] & BIT_FIRE_HELD) != 0u;
    result.change_weapon = (in[4] & BIT_CHANGE_WEAPON) != 0u;
    result.ability_pressed = (in[4] & BIT_ABILITY_PRESSED) != 0u;
    result.ability_held = (in[4] & BIT_ABILITY_HELD) != 0u;
    result.pickup_pressed = (in[4] & BIT_PICKUP_PRESSED) != 0u;
    *out = result;
    return true;
}

NtGameInput nt_input_quantize(NtGameInput input)
{
    uint8_t packet[NT_INPUT_PACKET_BYTES];
    NtGameInput out;
    nt_input_encode(input, packet);
    (void)nt_input_decode(packet, &out);
    return out;
}

void nt_input_record_reset(NtInputRecord *record) { record->count = 0u; }

bool nt_input_record_push(NtInputRecord *record, NtGameInput input)
{
    if (record->count >= NT_INPUT_RECORD_CAPACITY) return false;
    nt_input_encode(input, record->data[record->count++]);
    return true;
}

bool nt_input_record_get(const NtInputRecord *record, uint32_t tick, NtGameInput *out)
{
    if (tick >= record->count) return false;
    return nt_input_decode(record->data[tick], out);
}
