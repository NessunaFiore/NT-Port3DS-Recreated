#ifndef NT_SETTINGS_H
#define NT_SETTINGS_H

/* Player options kept in sdmc:/3ds/NuclearThrone3DS/nt3ds_settings.cfg. Portable: no file I/O here. */
#include "nt_audio.h"

typedef enum NtSettingId {
    NT_SETTING_AUTOAIM = 0,
    NT_SETTING_MASTER,  /* opt_volume */
    NT_SETTING_MUSIC,   /* opt_musvol */
    NT_SETTING_SFX,     /* opt_sndvol */
    NT_SETTING_AMBIENT, /* opt_ambvol */
    NT_SETTING_SHAKE,   /* opt_shake */
    NT_SETTING_CLOCK,   /* run time on the top screen; 0 or 100 */
    NT_SETTING_AREA,    /* zone on the top screen; 0 or 100 */
    NT_SETTING_BOSS_INTRO, /* 0 or 100 */
    NT_SETTING_AUTOPAUSE,  /* pause after closing the lid; 0 or 100 */
    NT_SETTING_LANGUAGE,   /* 0 EN, 1 ES, 2 FR, 3 IT, 4 PT, 5 RU */
    NT_SETTING_KEY_FIRE,   /* NtButton */
    NT_SETTING_KEY_ACTIVE,
    NT_SETTING_KEY_SWAP,
    NT_SETTING_KEY_PICKUP,
    NT_SETTING_KEY_HORN,   /* Y.V horn (Player/Step_0.gml:755); only does anything for Y.V */
    NT_SETTING_CROSSHAIR,  /* opt_crosshair: sprCrosshair frame 0..7 */
    NT_SETTING_SIDEART,    /* opt_sideart: 0 none, 1..9 sprSideArt frame */
    NT_SETTING_FREEZE,     /* opt_freeze: hit pause; 0 or 100 */
    NT_SETTING_AIM_RETICLE, /* added: crosshair on the auto-aim target; 0 or 100 (off by default) */
    NT_SETTING_TOUCH_CARD, /* added: tap the weapon card to swap or pick up; 0 or 100 (on by default) */
    NT_SETTING_COOP_COLOR, /* this player's co-op colour (global.player_color): 0 auto, 1.. a preset */
    NT_SETTING_TUTORIAL, /* game_tutorial: the next new run is the lesson */
    NT_SETTING_COUNT
} NtSettingId;

#define NT_SETTINGS_LANGUAGES 6
#define NT_SETTINGS_CROSSHAIRS 8
#define NT_SETTINGS_SIDEARTS 10
#define NT_SETTINGS_COOP_COLORS 16

typedef enum NtButton {
    NT_BUTTON_R, NT_BUTTON_L, NT_BUTTON_ZR, NT_BUTTON_ZL,
    NT_BUTTON_A, NT_BUTTON_B, NT_BUTTON_X, NT_BUTTON_Y, NT_BUTTON_COUNT
} NtButton;

typedef struct NtSettings { uint8_t percent[NT_SETTING_COUNT]; } NtSettings;

void nt_settings_default(NtSettings *settings);
/* One 10% step, clamped to 0..100. */
void nt_settings_step(NtSettings *settings, NtSettingId id, int direction);
/* Slider value, rounded to the nearest 10% and clamped. */
void nt_settings_set(NtSettings *settings, NtSettingId id, int percent);
/* "key=value" lines; unknown keys and bad values are ignored. */
void nt_settings_parse(NtSettings *settings, const char *text);
size_t nt_settings_format(const NtSettings *settings, char *out, size_t size);
void nt_settings_audio(const NtSettings *settings, NtAudioSettings *out);
const char *nt_settings_label(NtSettingId id, bool english);
bool nt_settings_is_toggle(NtSettingId id);
/* Highest value of a numbered list setting (language, crosshair, side art), else 0. */
unsigned nt_settings_choice_max(NtSettingId id);
bool nt_settings_is_key(NtSettingId id);
/* Gives a control that NtButton; the control that had it takes the old one. */
void nt_settings_bind(NtSettings *settings, NtSettingId id, unsigned button);
const char *nt_button_name(unsigned button);
/* 0xRRGGBB of a player: their choice, or with 0 (auto) red for seat 0 and blue for seat 1. */
uint32_t nt_coop_color(unsigned choice, unsigned seat);
const char *nt_coop_color_name(unsigned choice, bool english);

#endif
