#include "language.h"

const NtLanguageTextEntry nt_language_text[NT_TEXT_COUNT] = {
    { "Selecciona idioma", "Select language" },
    { "Espanol", "Espanol" },
    { "English", "English" },
    { "A confirmar", "A confirm" },
    { "Arriba/abajo elige; A confirma", "Up/down choose; A confirms" },
    { "START: menu", "START: menu" },
    { "A reinicia nivel", "A restart level" },
    { "Seleccion de modo", "Select mode" },
    { "Iniciar partida", "Start game" },
    { "Mapa debug", "Debug map" },
    { "L/R cambia enemigo", "L/R change enemy" },
    { "X reinicia celda", "X reset cell" },
    { "MAPA DEBUG", "DEBUG MAP" },
    { "A dispara; B menu", "A fire; B menu" },
    { "Galeria de sprites", "Sprite gallery" },
    { "Partida debug", "Debug run" },
    { "PAUSA\nSELECT: Reanudar\nSTART: Menu", "PAUSED\nSELECT: Resume\nSTART: Menu" },
    { "CONTROLES (NORMAL)\nPad/Cruceta: Mover\nTactil/C-Stick: Mira\nR: Disparar  L/ZL: Hab.\nA: Agarrar  B: Arma\nSELECT: Pausa\nSTART: Menu",
      "CONTROLS (NORMAL)\nPad/D-Pad: Move\nTouch/C-Stick: Aim\nR: Fire  L/ZL: Ability\nA: Pickup  B: Swap\nSELECT: Pause\nSTART: Menu" },
    { "CONTROLES (DEBUG)\nPad/Cruceta: Mover\nTactil/C-Stick: Mira\nA: Disparar  L/ZL: Hab.\nB: Agarrar  Y: Cambiar\nR:+Arma  X: Semilla\nSEL+R/L:Area/Sub SEL+A:Nv\nSEL+X:Secreto SEL+IZ:-Mut\nSEL+DE:Ult SEL+AR:Rad\nSEL+AB:Tray SEL+Y:Estres\nSEL: Pausa  START: Menu",
      "CONTROLS (DEBUG)\nPad/D-Pad: Move\nTouch/C-Stick: Aim\nA: Fire  L/ZL: Ability\nB: Pickup  Y: Swap\nR:+Wep  X: Seed\nSEL+R/L:Area/Sub SEL+A:Lv\nSEL+X:Secret SEL+LT:-Mut\nSEL+RT:Ult SEL+UP:Rad\nSEL+DN:Traj SEL+Y:Stress\nSEL: Pause  START: Menu" }
};

static const NtLanguageTextEntry nt_ammo_labels[5] = {
    { "Balas", "Bullets" }, { "Cartuchos", "Shells" },
    { "Pernos", "Bolts" }, { "Explosivos", "Explosives" },
    { "Energia", "Energy" }
};

const char *nt_language_get(NtLanguage language, NtLanguageText key)
{
    if ((unsigned)key >= NT_TEXT_COUNT) return "";
    return language == NT_LANGUAGE_EN ? nt_language_text[key].en :
        nt_language_text[key].es;
}

NtLanguage nt_language_move(NtLanguage current, int direction)
{
    if (direction == 0 || (unsigned)current >= NT_LANGUAGE_COUNT) return current;
    return direction < 0 ? NT_LANGUAGE_ES : NT_LANGUAGE_EN;
}

size_t nt_language_max_line_chars(const char *text)
{
    size_t current = 0, maximum = 0;
    if (!text) return 0;
    for (; *text; ++text) {
        if (*text == '\n') {
            if (current > maximum) maximum = current;
            current = 0;
        } else ++current;
    }
    return current > maximum ? current : maximum;
}

const char *nt_language_ammo_label(NtLanguage language, unsigned type)
{
    if (type < 1u || type > 5u) return "";
    return language == NT_LANGUAGE_EN ? nt_ammo_labels[type - 1u].en :
        nt_ammo_labels[type - 1u].es;
}
