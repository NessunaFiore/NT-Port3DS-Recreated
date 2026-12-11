#ifndef NT_AREA_PARAMS_H
#define NT_AREA_PARAMS_H
#include <stddef.h>
#include <stdint.h>
typedef struct NtAreaParams {
    int16_t area_id;
    uint8_t subarea;
    uint8_t max_subarea;
    uint16_t generation_goal;
    const char *name;
} NtAreaParams;
extern const NtAreaParams nt_area_params[];
extern const size_t nt_area_params_count;
const NtAreaParams *nt_area_params_find(int area_id, unsigned subarea);
#endif
