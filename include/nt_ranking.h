#ifndef NT_RANKING_H
#define NT_RANKING_H

/* Daily / weekly ranking client logic. Portable: no file or network I/O (see source/platform/nt3ds_net.c).
   Server: server/worker.js. The nickname is the console user name, cleaned with the same rules as the server. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_RANK_NAME_MAX 15u
#define NT_RANK_PERIOD_MAX 12u /* "2026-12-22" or "2026-W52" plus NUL */
#define NT_RANK_UID_LEN 16u
#define NT_RANK_PAGE_ROWS 10u
#define NT_RANK_SAVE_BYTES 96u

typedef enum NtRankKind { NT_RANK_DAILY = 0, NT_RANK_WEEKLY = 1 } NtRankKind;

typedef struct NtRankResult { /* one finished run waiting to be sent */
    uint8_t pending, kind, race, skin, area, subarea;
    uint16_t loops;
    uint32_t kills;
    char period[NT_RANK_PERIOD_MAX];
} NtRankResult;

typedef struct NtRankSave {
    char uid[NT_RANK_UID_LEN + 1u];              /* random, generated once; no console identifier */
    char daily_period[NT_RANK_PERIOD_MAX];       /* last daily played (one attempt per day) */
    char weekly_period[NT_RANK_PERIOD_MAX];
    uint32_t weekly_best;
    NtRankResult pending;
} NtRankSave;

typedef struct NtRankInfo { /* GET /v1/daily or /v1/weekly */
    char period[NT_RANK_PERIOD_MAX];
    uint32_t seed;
    int32_t seconds_left;
    int32_t week;
    int32_t race, skin, crown, weapon; /* weekly loadout; weapon is a GML weapon id, -1 = none given */
} NtRankInfo;

typedef struct NtRankRow {
    char name[NT_RANK_NAME_MAX + 1u];
    uint8_t race, skin, area, subarea;
    uint16_t loops;
    uint32_t kills;
} NtRankRow;

typedef struct NtRankBoard { /* GET /v1/board */
    char period[NT_RANK_PERIOD_MAX];
    uint32_t total, offset, count;
    NtRankRow rows[NT_RANK_PAGE_ROWS];
    bool has_mine;
    uint32_t my_rank, my_kills;
} NtRankBoard;

/* Console user name (UTF-16, as CFG block 0xA0000) -> letters, digits, space, '_' '-', upper case, <= 15.
   Empty result -> "SEEKER" + three digits taken from the uid. */
void nt_rank_clean_name(const uint16_t *utf16, unsigned count, const char *uid, char out[NT_RANK_NAME_MAX + 1u]);
void nt_rank_make_uid(char out[NT_RANK_UID_LEN + 1u], uint32_t a, uint32_t b);

void nt_rank_save_default(NtRankSave *save);
size_t nt_rank_save_encode(const NtRankSave *save, uint8_t *out, size_t size);
bool nt_rank_save_decode(NtRankSave *save, const uint8_t *data, size_t size);
/* Daily: one attempt per period. Weekly: always. */
bool nt_rank_can_play(const NtRankSave *save, NtRankKind kind, const char *period);
void nt_rank_mark_played(NtRankSave *save, NtRankKind kind, const char *period);

bool nt_rank_json_int(const char *json, const char *key, int32_t *out);
bool nt_rank_json_str(const char *json, const char *key, char *out, size_t size);
bool nt_rank_parse_info(const char *json, NtRankInfo *info);
bool nt_rank_parse_board(const char *json, NtRankBoard *board);
size_t nt_rank_build_submit(char *out, size_t size, const NtRankSave *save, const char *name,
    const NtRankResult *run);

#endif
