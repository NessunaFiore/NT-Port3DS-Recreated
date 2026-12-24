#include "nt3ds_net.h"

#include <3ds.h>
#include <stdio.h>
#include <string.h>

#define NET_HOST "http://lnt3ds-ranking.merimerixan.workers.dev"
#define NET_STACK 0x4000u /* one allocation when the service starts */

static Thread s_thread;
static LightEvent s_wake;
static volatile int s_quit;
static volatile int s_state; /* NtNetState, written with release semantics */
static volatile unsigned s_status;
static httpcContext s_ctx;
static volatile int s_ctx_open;
static bool s_post;
static char s_url[160];
static char s_post_body[512];
static char s_body[NT_NET_BODY_MAX];
static bool s_running;

static void set_state(NtNetState st) { __atomic_store_n(&s_state, (int)st, __ATOMIC_RELEASE); }

static bool run_request(void)
{
    u32 status = 0u, got = 0u, total = 0u;
    Result r;
    s_body[0] = 0;
    s_status = 0u;
    r = httpcOpenContext(&s_ctx, s_post ? HTTPC_METHOD_POST : HTTPC_METHOD_GET, s_url, 1);
    if (R_FAILED(r)) return false;
    s_ctx_open = 1;
    (void)httpcAddRequestHeaderField(&s_ctx, "User-Agent", "nt3ds/1");
    if (s_post) {
        (void)httpcAddRequestHeaderField(&s_ctx, "Content-Type", "application/json");
        r = httpcAddPostDataRaw(&s_ctx, (const u32 *)s_post_body, (u32)strlen(s_post_body));
        if (R_FAILED(r)) goto fail;
    }
    r = httpcBeginRequest(&s_ctx);
    if (R_FAILED(r)) goto fail;
    r = httpcGetResponseStatusCode(&s_ctx, &status);
    if (R_FAILED(r)) goto fail;
    s_status = status;
    do {
        r = httpcDownloadData(&s_ctx, (u8 *)s_body + total, NT_NET_BODY_MAX - 1u - total, &got);
        total += got;
    } while (r == (Result)HTTPC_RESULTCODE_DOWNLOADPENDING && total < NT_NET_BODY_MAX - 1u);
    s_body[total] = 0;
    s_ctx_open = 0;
    httpcCloseContext(&s_ctx);
    return status >= 200u && status < 300u;
fail:
    s_ctx_open = 0;
    httpcCloseContext(&s_ctx);
    return false;
}

static void worker(void *unused)
{
    (void)unused;
    while (!s_quit) {
        LightEvent_Wait(&s_wake);
        if (s_quit) break;
        set_state(run_request() ? NT_NET_DONE : NT_NET_FAILED);
    }
}

bool nt3ds_net_init(void)
{
    s32 prio = 0x30;
    if (s_running) return true;
    if (R_FAILED(httpcInit(0x1000))) return false;
    LightEvent_Init(&s_wake, RESET_ONESHOT);
    s_quit = 0;
    set_state(NT_NET_IDLE);
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    s_thread = threadCreate(worker, NULL, NET_STACK, prio + 1, -2, false);
    if (!s_thread) { httpcExit(); return false; }
    s_running = true;
    return true;
}

void nt3ds_net_exit(void)
{
    if (!s_running) return;
    nt3ds_net_cancel();
    s_quit = 1;
    LightEvent_Signal(&s_wake);
    threadJoin(s_thread, 2000000000ULL);
    threadFree(s_thread);
    httpcExit();
    s_running = false;
}

static bool begin(const char *path, const char *body)
{
    if (!s_running || (NtNetState)__atomic_load_n(&s_state, __ATOMIC_ACQUIRE) == NT_NET_BUSY) return false;
    if (!path || strncmp(path, "/v1/", 4) != 0) return false;
    if (snprintf(s_url, sizeof(s_url), "%s%s", NET_HOST, path) >= (int)sizeof(s_url)) return false;
    s_post = body != NULL;
    if (body && snprintf(s_post_body, sizeof(s_post_body), "%s", body) >= (int)sizeof(s_post_body)) return false;
    s_status = 0u;
    s_body[0] = 0;
    set_state(NT_NET_BUSY);
    LightEvent_Signal(&s_wake);
    return true;
}

bool nt3ds_net_get(const char *path) { return begin(path, NULL); }
bool nt3ds_net_post(const char *path, const char *json_body) { return json_body && begin(path, json_body); }
NtNetState nt3ds_net_state(void) { return (NtNetState)__atomic_load_n(&s_state, __ATOMIC_ACQUIRE); }
const char *nt3ds_net_body(void) { return s_body; }
unsigned nt3ds_net_status(void) { return s_status; }

void nt3ds_net_cancel(void)
{
    if (s_ctx_open) (void)httpcCancelConnection(&s_ctx);
}

void nt3ds_net_release(void)
{
    const NtNetState st = nt3ds_net_state();
    if (st == NT_NET_DONE || st == NT_NET_FAILED) set_state(NT_NET_IDLE);
}
