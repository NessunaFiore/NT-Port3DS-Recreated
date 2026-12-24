#include "nt_hud.h"

#include <stdio.h>
#include <string.h>

#define LINE(fmt, ...) do { \
    int wrote = snprintf(output + used, output_capacity - used, fmt, __VA_ARGS__); \
    if (wrote < 0 || (size_t)wrote >= output_capacity - used) return false; \
    used += (size_t)wrote; \
} while (0)
#define TEXT_LINE(value) do { \
    int wrote = snprintf(output + used, output_capacity - used, "%s\n", value); \
    if (wrote < 0 || (size_t)wrote >= output_capacity - used) return false; \
    used += (size_t)wrote; \
} while (0)

bool nt_hud_format(char *output, size_t output_capacity,
    NtLanguage language, const NtHudData *data)
{
    size_t used = 0;
    const bool en = language != NT_LANGUAGE_ES;
    if (!output || !output_capacity || !data) return false;
    output[0] = '\0';
    TEXT_LINE("runtime C99");
    if (data->state == NT_HUD_LOADING) {
        LINE("%s %s\n", en ? "Loading" : "Cargando",
            data->area ? data->area : "TODO(source)");
        return true;
    }
    LINE("%s %s %u/%u L%u\n", en ? "Area" : "Area",
        data->area ? data->area : "TODO(source)", data->subarea,
        data->max_subarea, data->loops);
    LINE("%s %08lX\n", en ? "Seed" : "Semilla", data->seed);
    LINE("%s %u/%u\n", en ? "Floor" : "Suelo",
        data->floor_count, data->floor_goal);
    if (data->state == NT_HUD_DEAD) {
        TEXT_LINE(en ? "RUN OVER" : "FIN DE PARTIDA");
        TEXT_LINE(en ? "RUN SUMMARY" : "RESUMEN DE PARTIDA");
    }
    else if (data->state == NT_HUD_PORTAL) TEXT_LINE(en ? "Portal ready" : "Portal listo");
    if (data->fps_valid)
        LINE("3DS: %u FPS (%s)\n", data->fps,
            data->mode_60fps ? "60/30" : "30/30");
    else
        LINE("3DS: -- FPS (%s)\n",
            data->mode_60fps ? "60/30" : "30/30");
    LINE("CPU %u/%u us\n", data->cpu_avg_us, data->cpu_max_us);
    LINE("GPU %u/%u us\n", data->gpu_avg_us, data->gpu_max_us);
    LINE("%s %u/%u/%u\n", en ? "Enemy L/Q/T" : "Enemigos V/C/T",
        data->enemies_live, data->enemies_queued, data->enemies_logical);
    LINE("%s %lu/%lu/%lu/%lu\n", en ? "Gone W/O/L/R" : "Fin M/F/V/N",
        data->destroyed_wall, data->destroyed_outside,
        data->destroyed_life, data->destroyed_level);
    LINE("%s %s\n", en ? "Weapon" : "Arma",
        data->weapon ? data->weapon : "TODO(source)");
    if (data->secondary_weapon)
        LINE("%s %s\n", en ? "2nd" : "Arma2", data->secondary_weapon);
    if (data->state == NT_HUD_DEAD)
        TEXT_LINE(nt_language_get(language, NT_TEXT_DEATH_RESTART));
    TEXT_LINE(nt_language_get(language, NT_TEXT_GALLERY_HINT));
    return true;
}

size_t nt_hud_max_line_chars(const char *output)
{
    size_t line = 0, maximum = 0;
    if (!output) return 0;
    for (; *output; ++output) {
        if (*output == '\n') {
            if (line > maximum) maximum = line;
            line = 0;
        } else ++line;
    }
    return line > maximum ? line : maximum;
}

#undef LINE
#undef TEXT_LINE
