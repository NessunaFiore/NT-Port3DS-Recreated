#ifndef NT_ENTITY_H
#define NT_ENTITY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed-capacity entity runtime: no heap allocation in update/draw. */
#define NT_ENTITY_CAPACITY 256u
#define NT_ENTITY_TYPE_COUNT 64u
#define NT_ENTITY_USER_BYTES 64u

typedef uint16_t NtEntityType;
typedef enum NtEntityState {
    NT_ENTITY_INACTIVE = 0,
    NT_ENTITY_ALIVE = 1,
    NT_ENTITY_PENDING_DESTROY = 2
} NtEntityState;

typedef struct NtEntityHandle {
    uint16_t index;
    uint16_t generation;
} NtEntityHandle;

typedef union NtEntityUserData {
    long double align_ld;
    long long align_ll;
    void *align_ptr;
    unsigned char bytes[NT_ENTITY_USER_BYTES];
} NtEntityUserData;

typedef struct NtEntity {
    NtEntityType type;
    NtEntityState state;
    uint16_t generation;
    uint16_t flags;
    float x, y, vx, vy;
    int16_t hp;
    uint16_t reserved;
    NtEntityUserData user;
} NtEntity;

struct NtEntityWorld;
typedef void (*NtEntityCallback)(struct NtEntityWorld *, NtEntityHandle, void *);
typedef struct NtEntityOps {
    NtEntityCallback update;
    NtEntityCallback draw;
    NtEntityCallback destroy;
} NtEntityOps;

typedef struct NtEntityWorld {
    NtEntity entities[NT_ENTITY_CAPACITY];
    NtEntityOps ops[NT_ENTITY_TYPE_COUNT];
    uint16_t active_count;
    bool dispatching;
    /* Optional: called just before each entity's update (Hito 12: enemies pick the nearest player). */
    void (*pre_update)(struct NtEntityWorld *world, const NtEntity *entity, void *context);
} NtEntityWorld;

void nt_entity_world_init(NtEntityWorld *world);
bool nt_entity_register_type(NtEntityWorld *world, NtEntityType type,
    NtEntityOps ops);
NtEntityHandle nt_entity_create(NtEntityWorld *world, NtEntityType type);
NtEntity *nt_entity_get(NtEntityWorld *world, NtEntityHandle handle);
const NtEntity *nt_entity_get_const(const NtEntityWorld *world,
    NtEntityHandle handle);
bool nt_entity_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context);
void nt_entity_update_all(NtEntityWorld *world, void *context);
void nt_entity_draw_all(NtEntityWorld *world, void *context);
void nt_entity_flush_destroyed(NtEntityWorld *world, void *context);

#ifdef __cplusplus
}
#endif
#endif
