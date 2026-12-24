#ifndef NT3DS_NET_H
#define NT3DS_NET_H

/* One-request-at-a-time HTTP client on its own thread (the frame loop never blocks).
   Plain HTTP on purpose: the console's TLS stack failed on every HTTPS site we tried
   (device test, 2026-12-21), so only a nickname and run numbers travel, never secrets. */
#include <stdbool.h>
#include <stddef.h>

#define NT_NET_BODY_MAX 4096u

typedef enum NtNetState { NT_NET_IDLE = 0, NT_NET_BUSY, NT_NET_DONE, NT_NET_FAILED } NtNetState;

bool nt3ds_net_init(void);
void nt3ds_net_exit(void);
/* False when a request is still in flight or the service is not running. Path starts with "/v1/". */
bool nt3ds_net_get(const char *path);
bool nt3ds_net_post(const char *path, const char *json_body);
NtNetState nt3ds_net_state(void);
const char *nt3ds_net_body(void);  /* NUL-terminated, valid while DONE (or FAILED with a server error body) */
unsigned nt3ds_net_status(void);   /* HTTP status of the last request, 0 if none */
void nt3ds_net_cancel(void);       /* aborts a request in flight */
void nt3ds_net_release(void);      /* DONE/FAILED -> IDLE */

#endif
