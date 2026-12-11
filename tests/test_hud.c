#include "nt_hud.h"

#include <assert.h>
#include <string.h>

int main(void)
{
    char output[1024];
    NtHudData data;
    unsigned state, language;
    memset(&data, 0, sizeof(data));
    data.area = "cursed_caves"; data.weapon = "Machinegun";
    data.ammo = "Bullets"; data.subarea = 1; data.max_subarea = 1;
    data.hp = 8; data.max_hp = 8; data.seed = 0xABCDEF12ul;
    data.floor_count = 109; data.floor_goal = 110; data.fps = 30;
    data.cpu_avg_us = 8000; data.cpu_max_us = 18000;
    data.gpu_avg_us = 2500; data.gpu_max_us = 4000;
    data.enemies_live = 128; data.enemies_queued = 512;
    data.enemies_logical = 640; data.projectiles_live = 128;
    data.projectiles_capacity = 128; data.fps_valid = true;
    data.ammo_count = 9999; data.kills = 999999; data.deaths = 999;
    for (state = NT_HUD_PLAYING; state <= NT_HUD_LOADING; ++state) {
        data.state = (NtHudState)state;
        for (language = 0; language < NT_LANGUAGE_COUNT; ++language) {
            assert(nt_hud_format(output, sizeof(output), (NtLanguage)language, &data));
            assert(strstr(output, "runtime C99") != NULL);
            assert(nt_hud_max_line_chars(output) <= 32u);
            if (state == NT_HUD_DEAD)
                assert(strstr(output, language ? "RUN OVER" : "FIN DE PARTIDA"));
            if (state == NT_HUD_PORTAL)
                assert(strstr(output, language ? "Portal ready" : "Portal listo"));
            if (state == NT_HUD_LOADING)
                assert(strstr(output, language ? "Loading" : "Cargando"));
            if (state == NT_HUD_PLAYING) {
                assert(strstr(output, "Area ") != NULL);
                assert(strstr(output, "Health") == NULL && strstr(output, "Vida") == NULL);
                assert(strstr(output, "Shots") == NULL && strstr(output, "Balas") == NULL);
                assert(strstr(output, "Ammo") == NULL && strstr(output, "Municion") == NULL);
                assert(strstr(output, "Deaths") == NULL && strstr(output, "Muertes") == NULL);
            }
        }
    }
    data.state = NT_HUD_DEAD;
    assert(nt_hud_format(output, sizeof(output), NT_LANGUAGE_ES, &data));
    assert(strstr(output, "RESUMEN DE PARTIDA") && strstr(output, "A reinicia nivel"));
    assert(nt_hud_format(output, sizeof(output), NT_LANGUAGE_EN, &data));
    assert(strstr(output, "RUN SUMMARY") && strstr(output, "A restart level"));
    assert(!nt_hud_format(output, sizeof(output), NT_LANGUAGE_ES, NULL));
    assert(!nt_hud_format(output, 1u, NT_LANGUAGE_ES, &data));
    data.state = NT_HUD_PLAYING;
    data.fps_valid = false;
    assert(nt_hud_format(output, sizeof(output), NT_LANGUAGE_ES, &data));
    assert(strstr(output, "3DS: -- FPS (30/30)") != NULL);
    assert(strstr(output, "3DS: 0 FPS") == NULL);
    return 0;
}
