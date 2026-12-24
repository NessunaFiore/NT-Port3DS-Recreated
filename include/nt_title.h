#ifndef NT_TITLE_H
#define NT_TITLE_H

/* Opening screens and main menu (objects/Vlambeer, objects/Logo, objects/MainMenu). */
#include <stdbool.h>
#include <stdint.h>

#define NT_TITLE_CREDITS_TICKS 120u /* two Vlambeer alarms of 60 */

/* Cursor values; 0..3 keep their old meaning. */
typedef enum NtTitleItem {
    NT_TITLE_PLAY, NT_TITLE_DEBUG_RUN, NT_TITLE_DEBUG_MAP, NT_TITLE_GALLERY,
    NT_TITLE_SETTINGS, NT_TITLE_QUIT, NT_TITLE_STATS, NT_TITLE_COOP,
    NT_TITLE_ITEM_COUNT
} NtTitleItem;

/* sprLogo frame (0..7) after `ticks` ticks (Logo/Alarm_0). */
unsigned nt_title_logo_frame(uint32_t ticks);
#define NT_TITLE_LOGO_DONE 60u /* first tick showing the finished logo */

/* Menu order on screen (PLAY, SETTINGS, QUIT, then the debug entries); clamped. */
NtTitleItem nt_title_menu_move(NtTitleItem item, int direction);

#endif
