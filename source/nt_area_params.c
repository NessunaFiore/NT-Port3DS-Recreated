#include "nt_area_params.h"

const NtAreaParams nt_area_params[] = {
    {0, 1, 1, 60, "campfire"},
    {1, 1, 3, 110, "desert"},
    {1, 2, 3, 110, "desert"},
    {1, 3, 3, 110, "desert"},
    {2, 1, 1, 110, "sewers"},
    {3, 1, 3, 110, "scrapyards"},
    {3, 2, 3, 110, "scrapyards"},
    {3, 3, 3, 110, "scrapyards"},
    {4, 1, 1, 110, "caves"},
    {5, 1, 3, 110, "city"},
    {5, 2, 3, 110, "city"},
    {5, 3, 3, 110, "city"},
    {6, 1, 1, 110, "labs"},
    {7, 1, 3, 130, "palace"},
    {7, 2, 3, 130, "palace"},
    {7, 3, 3, 420, "palace"},
    {100, 1, 1, 40, "vault"},
    {101, 1, 1, 130, "oasis"},
    {102, 1, 1, 70, "pizza_sewers"},
    {103, 1, 1, 130, "mansion"},
    {104, 1, 1, 110, "cursed_caves"},
    {105, 1, 1, 110, "jungle"},
    {106, 1, 3, 110, "hq"},
    {106, 2, 3, 110, "hq"},
    {106, 3, 3, 48, "hq"},
    {107, 1, 1, 20, "crib"},
};
const size_t nt_area_params_count = sizeof(nt_area_params) / sizeof(nt_area_params[0]);

const NtAreaParams *nt_area_params_find(int area_id, unsigned subarea)
{
    size_t i;
    for (i = 0; i < nt_area_params_count; ++i)
        if (nt_area_params[i].area_id == area_id && nt_area_params[i].subarea == subarea)
            return &nt_area_params[i];
    return 0;
}
