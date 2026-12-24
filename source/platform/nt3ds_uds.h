#ifndef NT3DS_UDS_H
#define NT3DS_UDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Hito 12: local wireless between two consoles (the 3DS's own UDS Wi-Fi, no router and no internet). It only moves
   packets; the lockstep layer (nt_coop.c) decides what they say. */
typedef enum NtUdsState {
    NT_UDS_IDLE = 0,
    NT_UDS_HOSTING,      /* a network is up and no one has joined yet */
    NT_UDS_SCANNING,     /* looking for a host */
    NT_UDS_CONNECTED,    /* two consoles are on the network */
    NT_UDS_ERROR
} NtUdsState;

#define NT_UDS_MAX_ROOMS 6
typedef struct NtUdsRoom { char name[16]; } NtUdsRoom; /* the host's name, as the host published it */

bool nt3ds_uds_host(const char *name);  /* blocks for a moment while the network is created; `name` is shown in room lists */
size_t nt3ds_uds_scan(NtUdsRoom *rooms, size_t max); /* looks for rooms (blocks about a second); returns how many */
bool nt3ds_uds_join_room(size_t index); /* connects to room `index` of the last scan; true if connected */
NtUdsState nt3ds_uds_poll(void);        /* refreshes the state; call every frame */
size_t nt3ds_uds_recv(uint8_t *buf, size_t capacity); /* one packet, or 0 if there is none */
bool nt3ds_uds_send(const uint8_t *buf, size_t size);
void nt3ds_uds_stop(void);
unsigned nt3ds_uds_last_result(void);   /* the last failing libctru result, for the log */

#endif
