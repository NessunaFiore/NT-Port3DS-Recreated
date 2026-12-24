#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ws_frame.h"
int main(void)
{
    static const uint8_t mask[4] = {1, 2, 3, 4};
    uint8_t out[300], data[256], in[300], op;
    const uint8_t *p;
    size_t n, i, size;
    for (i = 0; i < 256; ++i) data[i] = (uint8_t)i;
    size = ws_encode(out, WS_OP_BINARY, data, 64, mask);
    assert(size == 70 && out[0] == 0x82 && out[1] == (0x80 | 64));
    for (i = 0; i < 64; ++i) assert((out[6 + i] ^ mask[i & 3]) == data[i]);
    size = ws_encode(out, WS_OP_BINARY, data, 200, mask);
    assert(size == 208 && out[1] == (0x80 | 126) && out[3] == 200);
    assert(ws_encode(out, WS_OP_BINARY, data, 257, mask) == 0);
    in[0] = 0x82; in[1] = 126; in[2] = 0; in[3] = 200; memcpy(in + 4, data, 200);
    for (i = 0; i < 204; ++i) assert(ws_decode(in, i, &op, &p, &n) == 0);
    assert(ws_decode(in, 204, &op, &p, &n) == 204 && n == 200 && op == WS_OP_BINARY && !memcmp(p, data, 200));
    in[1] = 0x80 | 5; assert(ws_decode(in, 20, &op, &p, &n) == -1); /* masked */
    in[1] = 127; assert(ws_decode(in, 20, &op, &p, &n) == -1);
    in[0] = 0x02; in[1] = 5; assert(ws_decode(in, 20, &op, &p, &n) == -1); /* fragment */
    puts("ws_frame OK");
    return 0;
}
