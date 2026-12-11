#include "language.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    unsigned key;
    assert(nt_language_move(NT_LANGUAGE_ES, 1) == NT_LANGUAGE_EN);
    assert(nt_language_move(NT_LANGUAGE_EN, -1) == NT_LANGUAGE_ES);
    assert(nt_language_move(NT_LANGUAGE_ES, 0) == NT_LANGUAGE_ES);
    for (key = 0; key < NT_TEXT_COUNT; ++key) {
        const char *es = nt_language_get(NT_LANGUAGE_ES, (NtLanguageText)key);
        const char *en = nt_language_get(NT_LANGUAGE_EN, (NtLanguageText)key);
        assert(es && *es && en && *en);
        assert(strcmp(es, "TODO(source)") != 0);
        assert(nt_language_max_line_chars(es) <= 48u);
        assert(nt_language_max_line_chars(en) <= 48u);
    }
    assert(strcmp(nt_language_get(NT_LANGUAGE_ES, NT_TEXT_PICK_LANGUAGE),
        nt_language_get(NT_LANGUAGE_EN, NT_TEXT_PICK_LANGUAGE)) != 0);
    assert(strstr(nt_language_get(NT_LANGUAGE_ES, NT_TEXT_SELECTOR_HINT), "confirma"));
    assert(strstr(nt_language_get(NT_LANGUAGE_EN, NT_TEXT_SELECTOR_HINT), "confirms"));
    for (key = 1; key <= 5; ++key) {
        assert(*nt_language_ammo_label(NT_LANGUAGE_ES, key));
        assert(*nt_language_ammo_label(NT_LANGUAGE_EN, key));
        assert(nt_language_max_line_chars(nt_language_ammo_label(NT_LANGUAGE_ES, key)) <= 48u);
        assert(nt_language_max_line_chars(nt_language_ammo_label(NT_LANGUAGE_EN, key)) <= 48u);
    }
    return 0;
}
