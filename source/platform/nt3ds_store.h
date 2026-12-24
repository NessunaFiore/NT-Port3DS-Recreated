#ifndef NT3DS_STORE_H
#define NT3DS_STORE_H

#include <stdbool.h>

/* Everything the game writes on the SD card lives in its own folder. */
#define NT3DS_DIR "sdmc:/3ds/NuclearThrone3DS"
#define NT3DS_LOG NT3DS_DIR "/nt3ds_log.txt"

/* Where the profile, settings and ranking files live.
   Installed as a CIA the game uses its own system save data ("save:/"), like the store games; run as a
   3DSX (or when the save data cannot be opened) it writes to NT3DS_DIR. Files that older versions left
   loose in sdmc:/3ds/ are moved into that folder, and copied into the save data the first time. */

/* Mounts the system save data when running as a CIA and migrates the SD files. True if mounted. */
bool nt3ds_store_init(void);
void nt3ds_store_exit(void);
bool nt3ds_store_in_save_data(void);
/* Full path of a file; four rotating buffers, so several can be used in one call. */
const char *nt3ds_store_path(const char *name);
/* Writes pending changes to the save data. Call after closing a written file. No-op on the SD card. */
void nt3ds_store_commit(void);

#endif
