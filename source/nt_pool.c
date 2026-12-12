#include "nt_pool.h"
#include <string.h>

bool nt_pool_init(NtPool *pool, void *storage, uint16_t *generations,
    uint8_t *used, size_t capacity, size_t item_size)
{
    size_t i;
    if (!pool || !storage || !generations || !used || !capacity ||
        capacity > UINT16_MAX || !item_size || capacity > SIZE_MAX / item_size)
        return false;
    pool->storage = (unsigned char *)storage;
    pool->generations = generations;
    pool->used = used;
    pool->capacity = capacity;
    pool->item_size = item_size;
    pool->live = 0;
    memset(used, 0, capacity);
    for (i = 0; i < capacity; ++i) generations[i] = 1;
    return true;
}

NtHandle nt_pool_alloc(NtPool *pool, void **item_out)
{
    size_t i;
    NtHandle invalid = { UINT16_MAX, 0 };
    if (item_out) *item_out = NULL;
    if (!pool) return invalid;
    for (i = 0; i < pool->capacity; ++i) {
        if (!pool->used[i]) {
            NtHandle handle;
            pool->used[i] = 1;
            pool->live++;
            memset(pool->storage + i * pool->item_size, 0, pool->item_size);
            if (item_out) *item_out = pool->storage + i * pool->item_size;
            handle.index = (uint16_t)i;
            handle.generation = pool->generations[i];
            return handle;
        }
    }
    return invalid;
}

void *nt_pool_get(const NtPool *pool, NtHandle handle)
{
    if (!pool || handle.index >= pool->capacity || !handle.generation ||
        !pool->used[handle.index] ||
        pool->generations[handle.index] != handle.generation)
        return NULL;
    return pool->storage + (size_t)handle.index * pool->item_size;
}

bool nt_pool_release(NtPool *pool, NtHandle handle)
{
    if (!nt_pool_get(pool, handle)) return false;
    pool->used[handle.index] = 0;
    pool->generations[handle.index]++;
    if (!pool->generations[handle.index]) pool->generations[handle.index] = 1;
    pool->live--;
    return true;
}

bool nt_ring_init(NtRing *ring, void *storage, size_t capacity, size_t item_size)
{
    if (!ring || !storage || !capacity || !item_size ||
        capacity > SIZE_MAX / item_size) return false;
    ring->storage = (unsigned char *)storage;
    ring->capacity = capacity;
    ring->item_size = item_size;
    ring->next = 0;
    ring->count = 0;
    return true;
}

void *nt_ring_push(NtRing *ring)
{
    void *slot;
    if (!ring || !ring->capacity || !ring->item_size) return NULL;
    slot = ring->storage + ring->next * ring->item_size;
    memset(slot, 0, ring->item_size);
    ring->next = (ring->next + 1) % ring->capacity;
    if (ring->count < ring->capacity) ring->count++;
    return slot;
}

bool nt_spawn_queue_init(NtSpawnQueue *queue, NtSpawnRequest *storage,
    size_t capacity)
{
    if (!queue || !storage || !capacity) return false;
    queue->entries = storage;
    queue->capacity = capacity;
    queue->head = 0;
    queue->count = 0;
    queue->logical_enemies = 0;
    return true;
}

bool nt_spawn_queue_push(NtSpawnQueue *queue, NtSpawnRequest request)
{
    size_t tail;
    if (!queue || queue->count == queue->capacity ||
        queue->logical_enemies == UINT32_MAX) return false;
    tail = (queue->head + queue->count) % queue->capacity;
    queue->entries[tail] = request;
    queue->count++;
    queue->logical_enemies++;
    return true;
}

bool nt_spawn_queue_pop(NtSpawnQueue *queue, NtSpawnRequest *request)
{
    if (!queue || !request || !queue->count) return false;
    *request = queue->entries[queue->head];
    queue->head = (queue->head + 1) % queue->capacity;
    queue->count--;
    return true;
}

void nt_spawn_queue_enemy_added(NtSpawnQueue *queue)
{
    if (queue && queue->logical_enemies < UINT32_MAX) queue->logical_enemies++;
}

void nt_spawn_queue_enemy_removed(NtSpawnQueue *queue)
{
    if (queue && queue->logical_enemies) queue->logical_enemies--;
}
