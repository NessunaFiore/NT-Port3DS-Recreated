#ifndef NT_CREDITS_DATA_H
#define NT_CREDITS_DATA_H
#include <stddef.h>
/* objects/Credits/Other_11.gml; first char of each line = colour (w, s, y). */
#define NT_CREDITS_PAGES 20u
/* lines per page, for the long-page scroll (Credits/Step_0.gml). */
static const unsigned short nt_credits_lines[NT_CREDITS_PAGES] = {1, 1, 2, 2, 2, 2, 2, 2, 25, 5, 23, 17, 13, 9, 41, 301, 8, 5, 1, 1};
extern const char *const nt_credits_pages[NT_CREDITS_PAGES];
#endif
