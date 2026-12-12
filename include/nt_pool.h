#ifndef NT_POOL_H
#define NT_POOL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct NtHandle { uint16_t index, generation; } NtHandle;
typedef struct NtPool {
    unsigned char *storage;
    uint16_t *generations;
    uint8_t *used;
    size_t capacity, item_size, live;
} NtPool;
bool nt_pool_init(NtPool *pool, void *storage, uint16_t *generations,
    uint8_t *used, size_t capacity, size_t item_size);
NtHandle nt_pool_alloc(NtPool *pool, void **item_out);
void *nt_pool_get(const NtPool *pool, NtHandle handle);
bool nt_pool_release(NtPool *pool, NtHandle handle);

typedef struct NtRing {
    unsigned char *storage;
    size_t capacity, item_size, next, count;
} NtRing;
bool nt_ring_init(NtRing *ring, void *storage, size_t capacity, size_t item_size);
void *nt_ring_push(NtRing *ring); /* Always returns a slot; overwrites the oldest when full. */

#define NT_SPAWN_QUEUE_CAPACITY 512u
typedef struct NtSpawnRequest {
    uint16_t kind, flags;
    int16_t x, y;
    uint32_t seed;
} NtSpawnRequest;
typedef struct NtSpawnQueue {
    NtSpawnRequest *entries;
    size_t capacity, head, count;
    uint32_t logical_enemies; /* Active + queued. Decrement only on enemy death. */
} NtSpawnQueue;
bool nt_spawn_queue_init(NtSpawnQueue *queue, NtSpawnRequest *storage, size_t capacity);
bool nt_spawn_queue_push(NtSpawnQueue *queue, NtSpawnRequest request);
bool nt_spawn_queue_pop(NtSpawnQueue *queue, NtSpawnRequest *request);
void nt_spawn_queue_enemy_added(NtSpawnQueue *queue);
void nt_spawn_queue_enemy_removed(NtSpawnQueue *queue);
#endif
