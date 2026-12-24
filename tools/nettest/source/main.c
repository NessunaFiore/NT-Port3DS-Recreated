/* NT 3DS - network test v2 (separate from the game).
   Tries several URLs, first with certificate check ON and, if that fails, OFF, to tell
   "no network" from "TLS/certificate problem with this server". Only GET requests; nothing is saved or sent. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <3ds.h>

typedef struct { const char *label; const char *url; } Target;
static const Target targets[] = {
    { "HTTP  example.com   ", "http://example.com/" },
    { "HTTP  workers.dev   ", "http://lnt3ds-ranking.merimerixan.workers.dev/v1/ping" },
    { "HTTPS devkitpro.org ", "https://devkitpro.org/" },
    { "HTTPS github.com    ", "https://github.com/" },
    { "HTTPS example.com   ", "https://example.com/" },
    { "HTTPS workers.dev   ", "https://lnt3ds-ranking.merimerixan.workers.dev/v1/ping" },
};

/* returns 0 on a completed request (status in *status), otherwise the failing Result code */
static u32 fetch(const char *url, int verify, u32 *status)
{
    httpcContext ctx;
    u8 buf[64];
    u32 rd = 0;
    Result r = httpcOpenContext(&ctx, HTTPC_METHOD_GET, url, 1);
    *status = 0;
    if (R_FAILED(r)) return (u32)r;
    if (!verify) httpcSetSSLOpt(&ctx, SSLCOPT_DisableVerify);
    httpcAddRequestHeaderField(&ctx, "User-Agent", "nt3ds-nettest/2");
    r = httpcBeginRequest(&ctx);
    if (R_FAILED(r)) { httpcCloseContext(&ctx); return (u32)r; }
    r = httpcGetResponseStatusCode(&ctx, status);
    if (R_SUCCEEDED(r)) (void)httpcDownloadData(&ctx, buf, sizeof(buf), &rd);
    httpcCloseContext(&ctx);
    return R_FAILED(r) ? (u32)r : 0u;
}

static void run_tests(void)
{
    unsigned i;
    printf("\x1b[2J\x1b[1;1HNT 3DS network test v2\n\n");
    for (i = 0; i < sizeof(targets) / sizeof(targets[0]); ++i) {
        u32 st, code = fetch(targets[i].url, 1, &st);
        printf("%s", targets[i].label);
        if (!code) { printf("OK %" PRIu32 "\n", st); }
        else {
            u32 code2 = fetch(targets[i].url, 0, &st);
            if (!code2) printf("cert-only (%08" PRIX32 ")\n", code);
            else printf("FAIL %08" PRIX32 "\n", code);
        }
        gfxFlushBuffers(); gfxSwapBuffers();
    }
    printf("\nOK = works with check ON\ncert-only = fails only with check ON\nFAIL = fails both ways\n\nA = repeat   START = exit\n");
}

int main(void)
{
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    httpcInit(0);
    run_tests();
    while (aptMainLoop()) {
        u32 k;
        hidScanInput();
        k = hidKeysDown();
        if (k & KEY_START) break;
        if (k & KEY_A) run_tests();
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    httpcExit();
    gfxExit();
    return 0;
}
