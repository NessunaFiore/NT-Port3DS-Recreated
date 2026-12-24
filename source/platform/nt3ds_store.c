#include "nt3ds_store.h"

#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define STORE_SAVE_BLOCKS 256u /* 128 KB: SaveDataSize in meta/nt3ds.rsf */
#define STORE_RD_NOT_FORMATTED 120u /* 0xC8804478: FS archive without a formatted save */

static bool g_in_save;

bool nt3ds_store_in_save_data(void) { return g_in_save; }

static bool copy_file(const char *from, const char *to)
{
    char buffer[1024];
    size_t n;
    FILE *in = fopen(from, "rb");
    FILE *out;
    bool ok = true;
    if (!in) return false;
    out = fopen(to, "wb");
    if (!out) { fclose(in); return false; }
    while ((n = fread(buffer, 1, sizeof(buffer), in)) > 0u)
        if (fwrite(buffer, 1, n, out) != n) { ok = false; break; }
    fclose(in);
    ok = fclose(out) == 0 && ok;
    return ok;
}

static void migrate(const char *name)
{
    char from[96], to[96];
    FILE *probe;
    snprintf(from, sizeof(from), "%s/%s", NT3DS_DIR, name);
    snprintf(to, sizeof(to), "save:/%s", name);
    probe = fopen(to, "rb");
    if (probe) { fclose(probe); return; } /* already there */
    if (copy_file(from, to)) nt3ds_store_commit();
}

/* Older versions saved straight into sdmc:/3ds/. Move, never overwrite: what is already in the folder wins. */
static void gather_loose_files(void)
{
    static const char *const names[] = {
        "nt3ds_settings.cfg", "nt3ds_profile.sav", "nt3ds_profile.sav.bak", "nt3ds_profile.sav.tmp",
        "nt3ds_rank.sav", "nt3ds_rank.sav.bak", "nt3ds_rank.sav.tmp", "nt3ds_coop_debug.txt"
    };
    size_t i;
    (void)mkdir("sdmc:/3ds", 0777);
    (void)mkdir(NT3DS_DIR, 0777);
    for (i = 0u; i < sizeof(names) / sizeof(names[0]); ++i) {
        char from[64], to[96];
        FILE *probe;
        snprintf(from, sizeof(from), "sdmc:/3ds/%s", names[i]);
        snprintf(to, sizeof(to), "%s/%s", NT3DS_DIR, names[i]);
        probe = fopen(to, "rb");
        if (probe) { fclose(probe); continue; }
        (void)rename(from, to); /* fails harmlessly when there is nothing to move */
    }
}

bool nt3ds_store_init(void)
{
    Result rc;
    g_in_save = false;
    gather_loose_files();
    /* hbmenu runs homebrew under another title: its save data is not ours to touch. */
    if (envIsHomebrew()) return false;
    rc = archiveMount(ARCHIVE_USER_SAVEDATA, fsMakePath(PATH_EMPTY, ""), "save");
    if (R_FAILED(rc) && R_MODULE(rc) == RM_FS && R_DESCRIPTION(rc) == STORE_RD_NOT_FORMATTED) {
        /* First launch after install: the save data exists but was never formatted. */
        if (R_SUCCEEDED(FSUSER_FormatSaveData(ARCHIVE_USER_SAVEDATA, fsMakePath(PATH_EMPTY, ""),
                STORE_SAVE_BLOCKS, 5u, 24u, 11u, 11u, true)))
            rc = archiveMount(ARCHIVE_USER_SAVEDATA, fsMakePath(PATH_EMPTY, ""), "save");
    }
    if (R_FAILED(rc)) return false;
    g_in_save = true;
    migrate("nt3ds_settings.cfg");
    migrate("nt3ds_profile.sav");
    migrate("nt3ds_rank.sav");
    return true;
}

void nt3ds_store_exit(void)
{
    if (!g_in_save) return;
    (void)archiveCommitSaveData("save:");
    (void)archiveUnmount("save");
    g_in_save = false;
}

const char *nt3ds_store_path(const char *name)
{
    static char paths[4][96];
    static unsigned next;
    char *out = paths[next++ & 3u];
    snprintf(out, 96u, "%s%s", g_in_save ? "save:/" : NT3DS_DIR "/", name);
    return out;
}

void nt3ds_store_commit(void)
{
    if (g_in_save) (void)archiveCommitSaveData("save:");
}
