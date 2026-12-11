#include "nt_pool.h"
#include "nt_rng.h"
#include "nt_cull.h"
#include <assert.h>
int main(void){
 int values[2];uint16_t gen[2];uint8_t used[2];NtPool p;void *ptr;NtHandle a,b;
 int ringData[2];NtRing ring;NtSpawnRequest requests[2],r;NtSpawnQueue q;NtRng x,y;
 assert(nt_pool_init(&p,values,gen,used,2,sizeof(int)));a=nt_pool_alloc(&p,&ptr);assert(ptr&&p.live==1);*(int*)ptr=42;assert(*(int*)nt_pool_get(&p,a)==42);assert(nt_pool_release(&p,a));assert(!nt_pool_get(&p,a));b=nt_pool_alloc(&p,&ptr);assert(b.index==a.index&&b.generation!=a.generation);assert(nt_pool_alloc(&p,&ptr).index==1);assert(nt_pool_alloc(&p,&ptr).index==UINT16_MAX);
 assert(nt_ring_init(&ring,ringData,2,sizeof(int)));*(int*)nt_ring_push(&ring)=1;*(int*)nt_ring_push(&ring)=2;*(int*)nt_ring_push(&ring)=3;assert(ring.count==2&&ringData[0]==3);
 assert(nt_spawn_queue_init(&q,requests,2));assert(nt_spawn_queue_push(&q,(NtSpawnRequest){1,0,2,3,4}));nt_spawn_queue_enemy_added(&q);assert(q.logical_enemies==2);assert(nt_spawn_queue_pop(&q,&r)&&r.kind==1);assert(q.logical_enemies==2);nt_spawn_queue_enemy_removed(&q);assert(q.logical_enemies==1);
 nt_rng_seed(&x,123);nt_rng_seed(&y,123);for(int i=0;i<100;i++)assert(nt_rng_next(&x)==nt_rng_next(&y));assert(nt_cull_classify(0,0,100,400)==NT_CULL_ACTIVE);assert(nt_cull_classify(15,0,100,400)==NT_CULL_NEAR_UPDATE);assert(nt_cull_classify(30,0,100,400)==NT_CULL_FROZEN);return 0;
}
