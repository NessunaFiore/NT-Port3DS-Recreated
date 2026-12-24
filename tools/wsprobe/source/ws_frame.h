#ifndef WS_FRAME_H
#define WS_FRAME_H

#include <stddef.h>
#include <stdint.h>

/* The minimum of RFC 6455 the relay probe needs: short binary frames. No allocation. */
#define WS_PAYLOAD_MAX 256u
#define WS_OP_BINARY 0x2u
#define WS_OP_CLOSE 0x8u
#define WS_OP_PING 0x9u
#define WS_OP_PONG 0xAu

/* Client frame (masked). Returns the bytes written to `out` (needs n + 8), or 0 if n is too big. */
size_t ws_encode(uint8_t *out, uint8_t opcode, const uint8_t *data, size_t n, const uint8_t mask[4]);
/* Takes one server frame from `buf`. Returns the bytes it used, 0 if more are needed, or -1 if the frame
   is one this client does not accept (masked, fragmented or too long). */
int ws_decode(const uint8_t *buf, size_t len, uint8_t *opcode, const uint8_t **payload, size_t *n);

#endif
