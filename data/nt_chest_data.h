#ifndef NT_CHEST_DATA_H
#define NT_CHEST_DATA_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtChestData { const char *name, *sprite, *open_sprite; uint16_t closed_frames, open_frames, open_ticks; float max_hp, melee_damage; uint16_t reveal_min, reveal_max, rearm_min, rearm_max, mimic_denominator; int16_t contents_amount; uint16_t tell_ticks; const char *source_ref; } NtChestData;
extern const NtChestData nt_chest_data[];
extern const size_t nt_chest_data_count;
extern const uint16_t nt_chest_default_count;
extern const uint16_t nt_chest_fx_open_frames, nt_chest_fx_open_ticks;
extern const uint16_t nt_chest_area_sewers, nt_chest_area_campfire, nt_chest_area_palace, nt_chest_area_vault, nt_chest_area_oasis, nt_chest_area_pizza_sewers, nt_chest_area_mansion, nt_chest_area_cursed_caves, nt_chest_area_crib, nt_chest_area_hq;
#endif
