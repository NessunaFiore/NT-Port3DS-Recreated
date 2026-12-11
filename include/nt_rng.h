#ifndef NT_RNG_H
#define NT_RNG_H
#include <stdint.h>
typedef struct NtRng { uint32_t state; } NtRng;
static inline void nt_rng_seed(NtRng *rng, uint32_t seed) { rng->state = seed ? seed : 0x6D2B79F5u; }
static inline uint32_t nt_rng_next(NtRng *rng) { uint32_t x=rng->state; x^=x<<13; x^=x>>17; x^=x<<5; rng->state=x; return x; }
static inline uint32_t nt_rng_bounded(NtRng *rng, uint32_t bound) { uint32_t x, threshold; if (!bound) return 0; threshold=(uint32_t)(-bound)%bound; do { x=nt_rng_next(rng); } while(x<threshold); return x%bound; }
/* Deterministic build seed derivation; intentionally not GameMaker RNG. */
static inline uint32_t nt_level_seed(uint32_t run_seed, int16_t area_id,
    uint8_t subarea, uint16_t loops)
{
    uint32_t x = run_seed ^ 0x9E3779B9u;
    x ^= (uint32_t)(uint16_t)area_id * 0x85EBCA6Bu;
    x ^= (uint32_t)subarea * 0xC2B2AE35u;
    x ^= (uint32_t)loops * 0x27D4EB2Fu;
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15;
    x *= 0x846CA68Bu; x ^= x >> 16;
    return x ? x : 0x6D2B79F5u;
}
#endif
