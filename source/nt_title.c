#include "nt_title.h"

unsigned nt_title_logo_frame(uint32_t ticks)
{
    /* alarm 30, then a frame every 2 ticks; frame 6 is held for 20. */
    if (ticks < 30u) return 0u;
    if (ticks >= NT_TITLE_LOGO_DONE) return 7u;
    if (ticks >= 40u) return 6u;
    return 1u + (ticks - 30u) / 2u;
}

NtTitleItem nt_title_menu_move(NtTitleItem item, int direction)
{
    /* The MAP and GALLERY entries were taken out of the menu; only DEBUG stays. */
    /* No QUIT: a 3DS game is closed from the HOME Menu. */
    static const NtTitleItem order[5] = {
        NT_TITLE_PLAY, NT_TITLE_COOP, NT_TITLE_SETTINGS, NT_TITLE_STATS, NT_TITLE_DEBUG_RUN
    };
    const int count = 5;
    int i;
    for (i = 0; i < count; ++i)
        if (order[i] == item) break;
    if (i >= count) return NT_TITLE_PLAY;
    i += direction;
    if (i < 0) i = 0;
    if (i >= count) i = count - 1;
    return order[i];
}
