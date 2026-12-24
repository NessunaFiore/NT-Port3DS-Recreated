#ifndef NT_ONLINE_H
#define NT_ONLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Hito 14: the online link. A WebSocket client for the relay in server/relay/, with the room list, the room
   codes and the reconnection. It owns no socket: the platform (or a test) gives it an NtOnlineIo, so all of
   the protocol runs and is tested on the PC. Fixed memory. It only moves packets, like the local link. */
#define NT_ONLINE_CODE_LEN 6u
#define NT_ONLINE_PACKET_MAX 256u
#define NT_ONLINE_ROOMS_MAX 6u
#define NT_ONLINE_NAME_MAX 16u
#define NT_ONLINE_GRACE_MS 20000u   /* how long a dropped player is waited for */
#define NT_ONLINE_RETRY_MS 2000u
#define NT_ONLINE_PING_MS 3000u
#define NT_ONLINE_HELLO_MS 8000u

typedef struct NtOnlineIo {
    void *ctx;
    bool (*open)(void *ctx);                                  /* connects to the relay, with its own timeout */
    int (*read)(void *ctx, uint8_t *buf, size_t capacity);    /* bytes; 0 none yet; -1 closed */
    int (*write)(void *ctx, const uint8_t *buf, size_t size); /* bytes taken; 0 busy; -1 error */
    void (*close)(void *ctx);
    uint32_t (*ms)(void *ctx);
    void (*wait)(void *ctx);                                  /* a short sleep, only while connecting */
} NtOnlineIo;

typedef enum NtOnlineState {
    NT_ONLINE_IDLE = 0,
    NT_ONLINE_WAITING,   /* in a room, no one else yet */
    NT_ONLINE_PAIRED,    /* two players (also while a dropped one is being waited for) */
    NT_ONLINE_FAILED
} NtOnlineState;

typedef enum NtOnlineError {
    NT_ONLINE_OK = 0,
    NT_ONLINE_NO_NETWORK,
    NT_ONLINE_NO_ROOM,
    NT_ONLINE_ROOM_FULL,
    NT_ONLINE_BUSY,      /* rate limit or daily quota */
    NT_ONLINE_PEER_LEFT,
    NT_ONLINE_LOST
} NtOnlineError;

typedef struct NtOnlineRoom {
    char code[NT_ONLINE_CODE_LEN + 1u];
    char name[NT_ONLINE_NAME_MAX];
} NtOnlineRoom;

typedef struct NtOnline {
    NtOnlineIo io;
    NtOnlineState state;
    NtOnlineError error;
    char code[NT_ONLINE_CODE_LEN + 1u];
    char name[NT_ONLINE_NAME_MAX];
    uint32_t key;                /* says "it is me again" to the relay after a drop */
    uint32_t rng;
    uint8_t host, open, away;    /* away: the other player dropped and may come back */
    uint32_t away_ms, retry_ms, ping_ms;
    uint32_t rtt_ms;             /* to the relay; 0 until the first answer */
    uint8_t in[1024];
    size_t in_len;
    uint8_t out[2048];
    size_t out_len;
    uint8_t queue[16][NT_ONLINE_PACKET_MAX];
    uint16_t queue_size[16];
    unsigned queue_head, queue_count;
    NtOnlineRoom rooms[NT_ONLINE_ROOMS_MAX];
    size_t room_count;
} NtOnline;

void nt_online_init(NtOnline *o, const NtOnlineIo *io, uint32_t seed);
bool nt_online_host(NtOnline *o, const char *name);
size_t nt_online_list(NtOnline *o);                 /* fills o->rooms */
bool nt_online_join(NtOnline *o, const char *code); /* case, spaces and dashes do not matter */
NtOnlineState nt_online_poll(NtOnline *o);          /* call every frame */
size_t nt_online_recv(NtOnline *o, uint8_t *buf, size_t capacity);
bool nt_online_send(NtOnline *o, const uint8_t *buf, size_t size);
void nt_online_stop(NtOnline *o);                   /* says goodbye and closes */
/* Cleans a typed code into `out` (NT_ONLINE_CODE_LEN + 1). False if it cannot be a room code. */
bool nt_online_clean_code(const char *typed, char *out);

#endif
