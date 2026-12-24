#include "ws_frame.h"

size_t ws_encode(uint8_t *out, uint8_t opcode, const uint8_t *data, size_t n, const uint8_t mask[4])
{
    size_t i, head = 2u;
    if (n > WS_PAYLOAD_MAX) return 0u;
    out[0] = (uint8_t)(0x80u | (opcode & 0x0Fu));
    if (n < 126u) {
        out[1] = (uint8_t)(0x80u | n);
    } else {
        out[1] = 0x80u | 126u;
        out[2] = (uint8_t)(n >> 8);
        out[3] = (uint8_t)n;
        head = 4u;
    }
    for (i = 0u; i < 4u; ++i) out[head + i] = mask[i];
    for (i = 0u; i < n; ++i) out[head + 4u + i] = (uint8_t)(data[i] ^ mask[i & 3u]);
    return head + 4u + n;
}

int ws_decode(const uint8_t *buf, size_t len, uint8_t *opcode, const uint8_t **payload, size_t *n)
{
    size_t size, head = 2u;
    if (len < 2u) return 0;
    if (!(buf[0] & 0x80u) || (buf[0] & 0x70u) || (buf[1] & 0x80u)) return -1;
    size = buf[1] & 0x7Fu;
    if (size == 127u) return -1;
    if (size == 126u) {
        if (len < 4u) return 0;
        size = ((size_t)buf[2] << 8) | buf[3];
        head = 4u;
    }
    if (size > WS_PAYLOAD_MAX) return -1;
    if (len < head + size) return 0;
    *opcode = (uint8_t)(buf[0] & 0x0Fu);
    *payload = buf + head;
    *n = size;
    return (int)(head + size);
}
