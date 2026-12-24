#include "nt_entity.h"

#include <string.h>

static NtEntityHandle invalid_handle(void)
{
    NtEntityHandle result = { UINT16_MAX, 0u };
    return result;
}

static void finalize_one(NtEntityWorld *world, uint16_t index, void *context)
{
    NtEntity *entity = &world->entities[index];
    const NtEntityHandle handle = { index, entity->generation };
    const NtEntityType type = entity->type;
    if (type < NT_ENTITY_TYPE_COUNT && world->ops[type].destroy)
        world->ops[type].destroy(world, handle, context);
    entity->state = NT_ENTITY_INACTIVE;
    entity->flags = 0u;
    entity->hp = 0;
    entity->generation++;
    if (entity->generation == 0u)
        entity->generation = 1u;
    if (world->active_count > 0u)
        world->active_count--;
}

void nt_entity_world_init(NtEntityWorld *world)
{
    size_t i;
    if (!world) return;
    memset(world, 0, sizeof(*world));
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i)
        world->entities[i].generation = 1u;
}

bool nt_entity_register_type(NtEntityWorld *world, NtEntityType type,
    NtEntityOps ops)
{
    if (!world || type >= NT_ENTITY_TYPE_COUNT) return false;
    world->ops[type] = ops;
    return true;
}

NtEntityHandle nt_entity_create(NtEntityWorld *world, NtEntityType type)
{
    size_t i;
    if (!world || type >= NT_ENTITY_TYPE_COUNT) return invalid_handle();
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        NtEntity *entity = &world->entities[i];
        if (entity->state != NT_ENTITY_INACTIVE) continue;
        entity->type = type;
        entity->state = NT_ENTITY_ALIVE;
        entity->flags = 0u;
        entity->x = entity->y = entity->vx = entity->vy = 0.0f;
        entity->hp = 0;
        memset(&entity->user, 0, sizeof(entity->user));
        world->active_count++;
        {
            NtEntityHandle handle = { (uint16_t)i, entity->generation };
            return handle;
        }
    }
    return invalid_handle();
}

NtEntity *nt_entity_get(NtEntityWorld *world, NtEntityHandle handle)
{
    NtEntity *entity;
    if (!world || handle.index >= NT_ENTITY_CAPACITY || handle.generation == 0u)
        return NULL;
    entity = &world->entities[handle.index];
    return entity->state != NT_ENTITY_INACTIVE &&
        entity->generation == handle.generation ? entity : NULL;
}

const NtEntity *nt_entity_get_const(const NtEntityWorld *world,
    NtEntityHandle handle)
{
    const NtEntity *entity;
    if (!world || handle.index >= NT_ENTITY_CAPACITY || handle.generation == 0u)
        return NULL;
    entity = &world->entities[handle.index];
    return entity->state != NT_ENTITY_INACTIVE &&
        entity->generation == handle.generation ? entity : NULL;
}

bool nt_entity_destroy(NtEntityWorld *world, NtEntityHandle handle, void *context)
{
    NtEntity *entity = nt_entity_get(world, handle);
    if (!entity || entity->state == NT_ENTITY_PENDING_DESTROY) return false;
    entity->state = NT_ENTITY_PENDING_DESTROY;
    if (!world->dispatching)
        finalize_one(world, handle.index, context);
    return true;
}

void nt_entity_flush_destroyed(NtEntityWorld *world, void *context)
{
    size_t i;
    if (!world || world->dispatching) return;
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i)
        if (world->entities[i].state == NT_ENTITY_PENDING_DESTROY)
            finalize_one(world, (uint16_t)i, context);
}

void nt_entity_update_all(NtEntityWorld *world, void *context)
{
    size_t i;
    if (!world) return;
    world->dispatching = true;
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        NtEntity *entity = &world->entities[i];
        NtEntityHandle handle;
        NtEntityCallback callback;
        if (entity->state != NT_ENTITY_ALIVE || entity->type >= NT_ENTITY_TYPE_COUNT)
            continue;
        callback = world->ops[entity->type].update;
        if (!callback) continue;
        handle.index = (uint16_t)i;
        handle.generation = entity->generation;
        if (world->pre_update) world->pre_update(world, entity, context);
        callback(world, handle, context);
    }
    world->dispatching = false;
    nt_entity_flush_destroyed(world, context);
}

void nt_entity_draw_all(NtEntityWorld *world, void *context)
{
    size_t i;
    if (!world) return;
    world->dispatching = true;
    for (i = 0; i < NT_ENTITY_CAPACITY; ++i) {
        NtEntity *entity = &world->entities[i];
        NtEntityHandle handle;
        NtEntityCallback callback;
        if (entity->state != NT_ENTITY_ALIVE || entity->type >= NT_ENTITY_TYPE_COUNT)
            continue;
        callback = world->ops[entity->type].draw;
        if (!callback) continue;
        handle.index = (uint16_t)i;
        handle.generation = entity->generation;
        callback(world, handle, context);
    }
    world->dispatching = false;
    nt_entity_flush_destroyed(world, context);
}
