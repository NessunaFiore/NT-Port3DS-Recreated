#include "nt_entity.h"
#include <assert.h>
#include <stdio.h>

static unsigned updates, draws, destroys;
static void on_update(NtEntityWorld *w, NtEntityHandle h, void *ctx)
{
    (void)ctx; updates++;
    assert(nt_entity_destroy(w, h, NULL));
}
static void on_draw(NtEntityWorld *w, NtEntityHandle h, void *ctx)
{
    (void)w; (void)h; (void)ctx; draws++;
}
static void on_destroy(NtEntityWorld *w, NtEntityHandle h, void *ctx)
{
    (void)w; (void)h; (void)ctx; destroys++;
}
int main(void)
{
    NtEntityWorld world;
    NtEntityOps ops = { on_update, on_draw, on_destroy };
    NtEntityHandle first, second;
    nt_entity_world_init(&world);
    assert(nt_entity_register_type(&world, 1u, ops));
    first = nt_entity_create(&world, 1u);
    assert(nt_entity_get(&world, first) != NULL);
    assert(world.active_count == 1u);
    nt_entity_draw_all(&world, NULL);
    assert(draws == 1u && destroys == 0u);
    nt_entity_update_all(&world, NULL);
    assert(updates == 1u && destroys == 1u && world.active_count == 0u);
    assert(nt_entity_get(&world, first) == NULL);
    second = nt_entity_create(&world, 1u);
    assert(second.index == first.index && second.generation != first.generation);
    assert(!nt_entity_destroy(&world, first, NULL));
    assert(nt_entity_destroy(&world, second, NULL));
    assert(destroys == 2u && world.active_count == 0u);
    puts("entity runtime tests passed");
    return 0;
}
