#include "nt_settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const keys[NT_SETTING_COUNT] = {
    "autoaim", "volume", "music", "sfx", "ambient", "screenshake", "clock", "area",
    "bossintro", "autopause", "language", "keyfire", "keyactive", "keyswap", "keypickup",
    "keyhorn", "crosshair", "sideart", "freeze", "aimreticle", "touchcard",
    "coopcolor", "tutorial"
};

void nt_settings_default(NtSettings *settings)
{
    size_t i;
    if (!settings) return;
    for (i = 0u; i < NT_SETTING_COUNT; ++i) settings->percent[i] = 100u;
    settings->percent[NT_SETTING_AUTOAIM] = 0u;
    settings->percent[NT_SETTING_LANGUAGE] = 0u;
    settings->percent[NT_SETTING_CROSSHAIR] = 0u;
    settings->percent[NT_SETTING_SIDEART] = 1u;
    settings->percent[NT_SETTING_KEY_FIRE] = NT_BUTTON_R;
    settings->percent[NT_SETTING_KEY_ACTIVE] = NT_BUTTON_L;
    settings->percent[NT_SETTING_KEY_SWAP] = NT_BUTTON_B;
    settings->percent[NT_SETTING_KEY_PICKUP] = NT_BUTTON_A;
    settings->percent[NT_SETTING_KEY_HORN] = NT_BUTTON_X;
    settings->percent[NT_SETTING_AIM_RETICLE] = 0u;
    settings->percent[NT_SETTING_COOP_COLOR] = 0u;
}

bool nt_settings_is_toggle(NtSettingId id)
{
    return id == NT_SETTING_CLOCK || id == NT_SETTING_AREA || id == NT_SETTING_BOSS_INTRO ||
        id == NT_SETTING_AUTOPAUSE || id == NT_SETTING_FREEZE ||
        id == NT_SETTING_AIM_RETICLE || id == NT_SETTING_TOUCH_CARD ||
        id == NT_SETTING_TUTORIAL;
}

unsigned nt_settings_choice_max(NtSettingId id)
{
    if (id == NT_SETTING_LANGUAGE) return NT_SETTINGS_LANGUAGES - 1;
    if (id == NT_SETTING_CROSSHAIR) return NT_SETTINGS_CROSSHAIRS - 1;
    if (id == NT_SETTING_SIDEART) return NT_SETTINGS_SIDEARTS - 1;
    if (id == NT_SETTING_COOP_COLOR) return NT_SETTINGS_COOP_COLORS - 1;
    return 0u;
}

bool nt_settings_is_key(NtSettingId id)
{
    return id >= NT_SETTING_KEY_FIRE && id <= NT_SETTING_KEY_HORN;
}

uint32_t nt_coop_color(unsigned choice, unsigned seat)
{
    /* red, blue, green, yellow, mulberry, orange, pink, cyan, lime, navy, magenta, teal, wine, brown, grey */
    static const uint32_t colors[NT_SETTINGS_COOP_COLORS - 1] = {0xFC3800u, 0x4696FFu, 0x46C846u,
        0xF0C830u, 0x9C4074u, 0xF07814u, 0xF064AAu, 0x28C8C8u,
        0x8CE61Eu, 0x3246C8u, 0xE632D2u, 0x148C6Eu, 0xA01937u, 0x965F2Du, 0x828C96u};
    if (choice == 0u || choice >= NT_SETTINGS_COOP_COLORS) return colors[seat ? 1u : 0u];
    return colors[choice - 1u];
}

const char *nt_coop_color_name(unsigned choice, bool english)
{
    static const char *const es[NT_SETTINGS_COOP_COLORS] =
        {"AUTO", "ROJO", "AZUL", "VERDE", "AMARILLO", "MORA", "NARANJA", "ROSA", "CIAN",
         "LIMA", "MARINO", "MAGENTA", "TURQUESA", "VINO", "MARRON", "GRIS"};
    static const char *const en[NT_SETTINGS_COOP_COLORS] =
        {"AUTO", "RED", "BLUE", "GREEN", "YELLOW", "MULBERRY", "ORANGE", "PINK", "CYAN",
         "LIME", "NAVY", "MAGENTA", "TEAL", "WINE", "BROWN", "GREY"};
    if (choice >= NT_SETTINGS_COOP_COLORS) choice = 0u;
    return english ? en[choice] : es[choice];
}

const char *nt_button_name(unsigned button)
{
    static const char *const names[NT_BUTTON_COUNT] = {"R", "L", "ZR", "ZL", "A", "B", "X", "Y"};
    return button < NT_BUTTON_COUNT ? names[button] : "-";
}

void nt_settings_bind(NtSettings *settings, NtSettingId id, unsigned button)
{
    unsigned before, other;
    if (!settings || !nt_settings_is_key(id) || button >= NT_BUTTON_COUNT) return;
    before = settings->percent[id];
    for (other = NT_SETTING_KEY_FIRE; other <= NT_SETTING_KEY_HORN; ++other)
        if (other != (unsigned)id && settings->percent[other] == button)
            settings->percent[other] = (uint8_t)before;
    settings->percent[id] = (uint8_t)button;
}

void nt_settings_step(NtSettings *settings, NtSettingId id, int direction)
{
    int value;
    if (!settings || (unsigned)id >= NT_SETTING_COUNT) return;
    if (nt_settings_is_toggle(id)) {
        settings->percent[id] = direction > 0 ? 100u : 0u;
        return;
    }
    if (nt_settings_choice_max(id)) {
        nt_settings_set(settings, id, (int)settings->percent[id] + (direction > 0 ? 1 : -1));
        return;
    }
    if (nt_settings_is_key(id)) {
        nt_settings_bind(settings, id, (settings->percent[id] + NT_BUTTON_COUNT +
            (direction > 0 ? 1u : NT_BUTTON_COUNT - 1u)) % NT_BUTTON_COUNT);
        return;
    }
    value = (int)settings->percent[id] + (direction > 0 ? 10 : -10);
    settings->percent[id] = (uint8_t)(value < 0 ? 0 : (value > 100 ? 100 : value));
}

void nt_settings_parse(NtSettings *settings, const char *text)
{
    while (settings && text && *text) {
        const char *next = strchr(text, '\n');
        size_t i;
        for (i = 0u; i < NT_SETTING_COUNT; ++i) {
            const size_t n = strlen(keys[i]);
            char *end = NULL;
            long value;
            if (strncmp(text, keys[i], n) != 0 || text[n] != '=') continue;
            value = strtol(text + n + 1u, &end, 10);
            if (end != text + n + 1u && value >= 0 && value <= 100)
                settings->percent[i] = (uint8_t)value;
        }
        text = next ? next + 1 : NULL;
    }
}

size_t nt_settings_format(const NtSettings *settings, char *out, size_t size)
{
    size_t used = 0u, i;
    if (!settings || !out || !size) return 0u;
    out[0] = '\0';
    for (i = 0u; i < NT_SETTING_COUNT; ++i) {
        const int w = snprintf(out + used, size - used, "%s=%u\n",
            keys[i], (unsigned)settings->percent[i]);
        if (w < 0 || (size_t)w >= size - used) return 0u;
        used += (size_t)w;
    }
    return used;
}

void nt_settings_audio(const NtSettings *settings, NtAudioSettings *out)
{
    if (!settings || !out) return;
    out->master = (float)settings->percent[NT_SETTING_MASTER] / 100.0f;
    out->music = (float)settings->percent[NT_SETTING_MUSIC] / 100.0f;
    out->sfx = (float)settings->percent[NT_SETTING_SFX] / 100.0f;
    out->ambient = (float)settings->percent[NT_SETTING_AMBIENT] / 100.0f;
}

const char *nt_settings_label(NtSettingId id, bool english)
{
    static const char *const es[NT_SETTING_COUNT] = {
        "AUTO-APUNTADO", "VOLUMEN GENERAL", "VOLUMEN DE LA MÚSICA", "VOLUMEN DE SONIDOS",
        "VOLUMEN AMBIENTAL", "VIBR. DE PANTALLA", "MOSTRAR CRONÓMETRO", "MOSTRAR ÁREA",
        "INTRO. DE JEFES", "PAUSA AUTO.", "IDIOMA", "DISPARAR", "ACTIVA", "CAMBIAR", "RECOGER/USAR",
        "BOCINA DE Y.V", "MIRILLA", "DECORACIÓN", "PAUSA AL IMPACTO", "MIRILLA AUTO-APUNTADO", "TÁCTIL: ARMAS/OBJETOS",
        "COLOR CO-OP", "JUGAR TUTORIAL"
    };
    static const char *const en[NT_SETTING_COUNT] = {
        "AUTO-AIM", "MASTER VOLUME", "MUSIC VOLUME", "SOUND VOLUME", "AMBIENT VOLUME",
        "SCREENSHAKE", "SHOW TIMER", "SHOW AREA", "BOSS INTROS", "AUTO PAUSE", "LANGUAGE",
        "FIRE", "ACTIVE", "SWAP", "PICK UP/USE",
        "Y.V HORN", "CROSSHAIR", "SIDE ART", "FREEZE FRAMES", "AUTO-AIM RETICLE", "TOUCH: WEAPONS/ITEMS",
        "CO-OP COLOR", "PLAY TUTORIAL"
    };
    if ((unsigned)id >= NT_SETTING_COUNT) return "";
    return english ? en[id] : es[id];
}

void nt_settings_set(NtSettings *settings, NtSettingId id, int percent)
{
    if (!settings || (unsigned)id >= (unsigned)NT_SETTING_COUNT) return;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    if (nt_settings_is_key(id)) return; /* changed with nt_settings_step only */
    if (nt_settings_choice_max(id)) {
        const int max = (int)nt_settings_choice_max(id);
        settings->percent[id] = (uint8_t)(percent > max ? max : percent);
        return;
    }
    if (nt_settings_is_toggle(id)) percent = percent >= 50 ? 100 : 0;
    settings->percent[id] = (uint8_t)((percent + 5) / 10 * 10);
}
