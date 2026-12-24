#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "nt_ranking.h"

static void test_names(void)
{
    char out[NT_RANK_NAME_MAX + 1u];
    const uint16_t xanny[] = {'X', 'a', 'n', 'n', 'y', 0};
    const uint16_t mixed[] = {' ', 'J', 0xE9, 'o', '!', ' ', 'N', 0x3042, '_', '1', 0};
    const uint16_t japanese[] = {0x3042, 0x3044, 0x3046, 0};
    const uint16_t spaces[] = {' ', ' ', 0};
    const uint16_t ten[] = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 0};
    nt_rank_clean_name(xanny, 10u, "00000000deadbeef", out);
    assert(strcmp(out, "XANNY") == 0);
    nt_rank_clean_name(mixed, 10u, "00000000deadbeef", out); /* accents, '!' and kana dropped, edges trimmed */
    assert(strcmp(out, "JO N_1") == 0);
    nt_rank_clean_name(japanese, 10u, "000003e8deadbeef", out); /* 0x3e8 = 1000 -> 000 */
    assert(strcmp(out, "SEEKER000") == 0);
    nt_rank_clean_name(spaces, 10u, "00000007deadbeef", out);
    assert(strcmp(out, "SEEKER007") == 0);
    nt_rank_clean_name(ten, 10u, "00000000deadbeef", out);
    assert(strcmp(out, "ABCDEFGHIJ") == 0 && strlen(out) <= NT_RANK_NAME_MAX);
    nt_rank_clean_name(NULL, 0u, "00000001deadbeef", out);
    assert(strcmp(out, "SEEKER001") == 0);
}

static void test_save(void)
{
    NtRankSave s, r;
    uint8_t buf[NT_RANK_SAVE_BYTES];
    nt_rank_save_default(&s);
    nt_rank_make_uid(s.uid, 0x12ab34cdu, 0x0f00d00du);
    assert(strcmp(s.uid, "12ab34cd0f00d00d") == 0);
    assert(nt_rank_can_play(&s, NT_RANK_DAILY, "2026-12-22"));
    nt_rank_mark_played(&s, NT_RANK_DAILY, "2026-12-22");
    assert(!nt_rank_can_play(&s, NT_RANK_DAILY, "2026-12-22"));
    assert(nt_rank_can_play(&s, NT_RANK_DAILY, "2026-12-23"));
    nt_rank_mark_played(&s, NT_RANK_WEEKLY, "2026-W52");
    assert(nt_rank_can_play(&s, NT_RANK_WEEKLY, "2026-W52")); /* the weekly can be replayed */
    s.weekly_best = 321u;
    s.pending.pending = 1u; s.pending.kind = 1u; s.pending.race = 11u; s.pending.skin = 1u;
    s.pending.area = 4u; s.pending.subarea = 2u; s.pending.loops = 3u; s.pending.kills = 999u;
    strcpy(s.pending.period, "2026-W52");
    assert(nt_rank_save_encode(&s, buf, sizeof(buf)) == NT_RANK_SAVE_BYTES);
    assert(nt_rank_save_decode(&r, buf, sizeof(buf)));
    assert(memcmp(&s, &r, sizeof(s)) == 0);
    buf[20] ^= 1u; /* corrupt */
    assert(!nt_rank_save_decode(&r, buf, sizeof(buf)));
    assert(!nt_rank_save_decode(&r, buf, 10u));
    assert(nt_rank_save_encode(&s, buf, 10u) == 0u);
}

static void test_json(void)
{
    NtRankInfo info;
    NtRankBoard b;
    char body[300];
    NtRankSave s;
    NtRankResult run;
    const char *daily = "{\"ok\":true,\"period\":\"2026-12-22\",\"seed\":1902017059,\"next_in\":82761}";
    const char *weekly = "{\"ok\":true,\"period\":\"2026-W52\",\"week\":52,\"seed\":2044824565,\"time_left\":513955,"
        "\"char\":11,\"bskin\":0,\"crown\":10,\"wep\":109}";
    const char *board = "{\"ok\":true,\"period\":\"2026-12-22\",\"total\":2,\"offset\":0,\"rows\":["
        "{\"name\":\"PRUEBA\",\"race\":1,\"skin\":0,\"area\":3,\"subarea\":1,\"loops\":0,\"kills\":145},"
        "{\"name\":\"A B\",\"race\":12,\"skin\":1,\"area\":7,\"subarea\":3,\"loops\":2,\"kills\":90}],"
        "\"mine\":{\"rank\":2,\"kills\":90}}";
    assert(nt_rank_parse_info(daily, &info));
    assert(strcmp(info.period, "2026-12-22") == 0 && info.seed == 1902017059u && info.seconds_left == 82761);
    assert(info.race == -1 && info.weapon == -1);
    assert(nt_rank_parse_info(weekly, &info));
    assert(info.week == 52 && info.seed == 2044824565u);
    assert(info.race == 11 && info.skin == 0 && info.crown == 10 && info.weapon == 109 && info.seconds_left == 513955);
    assert(!nt_rank_parse_info("{\"ok\":false,\"error\":\"x\"}", &info));
    assert(!nt_rank_parse_info("garbage", &info));
    assert(!nt_rank_parse_info(NULL, &info));
    assert(nt_rank_parse_board(board, &b));
    assert(b.count == 2u && b.total == 2u && strcmp(b.rows[0].name, "PRUEBA") == 0 && b.rows[0].kills == 145u);
    assert(b.rows[1].race == 12u && b.rows[1].area == 7u && b.rows[1].loops == 2u);
    assert(b.has_mine && b.my_rank == 2u && b.my_kills == 90u);
    assert(nt_rank_parse_board("{\"ok\":true,\"period\":\"p\",\"total\":0,\"offset\":0,\"rows\":[],\"mine\":null}", &b));
    assert(b.count == 0u && !b.has_mine);
    assert(!nt_rank_parse_board("{\"ok\":true,\"period\":\"p\",\"rows\":[{\"name\":\"X\"", &b));
    nt_rank_save_default(&s);
    nt_rank_make_uid(s.uid, 1u, 2u);
    memset(&run, 0, sizeof(run));
    run.kind = NT_RANK_WEEKLY; run.race = 8u; run.skin = 1u; run.area = 5u; run.subarea = 3u; run.loops = 1u; run.kills = 77u;
    strcpy(run.period, "2026-W52");
    assert(nt_rank_build_submit(body, sizeof(body), &s, "XANNY", &run) > 0u);
    assert(strcmp(body, "{\"kind\":\"weekly\",\"period\":\"2026-W52\",\"uid\":\"0000000100000002\",\"name\":\"XANNY\","
        "\"race\":8,\"skin\":1,\"area\":5,\"subarea\":3,\"loops\":1,\"kills\":77}") == 0);
    assert(nt_rank_build_submit(body, 20u, &s, "XANNY", &run) == 0u); /* too small: nothing written as valid */
}

int main(void)
{
    test_names();
    test_save();
    test_json();
    printf("test_ranking: all checks passed\n");
    return 0;
}
