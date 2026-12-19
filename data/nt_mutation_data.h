#ifndef NT_MUTATION_DATA_H
#define NT_MUTATION_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_MUTATION_COUNT 29u
#define NT_MUT_RHINO_SKIN 1u
#define NT_MUT_EXTRA_FEET 2u
#define NT_MUT_PLUTONIUM_HUNGER 3u
#define NT_MUT_RABBIT_PAW 4u
#define NT_MUT_THRONE_BUTT 5u
#define NT_MUT_LUCKY_SHOT 6u
#define NT_MUT_BLOODLUST 7u
#define NT_MUT_GAMMA_GUTS 8u
#define NT_MUT_SECOND_STOMACH 9u
#define NT_MUT_BACK_MUSCLE 10u
#define NT_MUT_SCARIER_FACE 11u
#define NT_MUT_EUPHORIA 12u
#define NT_MUT_LONG_ARMS 13u
#define NT_MUT_BOILING_VEINS 14u
#define NT_MUT_SHOTGUN_SHOULDERS 15u
#define NT_MUT_RECYCLE_GLAND 16u
#define NT_MUT_LASER_BRAIN 17u
#define NT_MUT_LAST_WISH 18u
#define NT_MUT_EAGLE_EYES 19u
#define NT_MUT_IMPACT_WRISTS 20u
#define NT_MUT_BOLT_MARROW 21u
#define NT_MUT_STRESS 22u
#define NT_MUT_TRIGGER_FINGERS 23u
#define NT_MUT_SHARP_TEETH 24u
#define NT_MUT_PATIENCE 25u
#define NT_MUT_HAMMERHEAD 26u
#define NT_MUT_STRONG_SPIRIT 27u
#define NT_MUT_OPEN_MIND 28u
#define NT_MUT_HEAVY_HEART 29u

typedef struct NtMutationData {
    uint8_t id;
    const char *symbol;
    const char *name_en;
    const char *desc_en;
    const char *name_es;
    const char *desc_es;
    bool is_weapon_mutation;
    bool in_hito7_scope;
    const char *source_ref;
} NtMutationData;

extern const NtMutationData nt_mutation_data[NT_MUTATION_COUNT];
const NtMutationData *nt_mutation_by_id(uint8_t id);
#endif
