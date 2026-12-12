#ifndef NT_CULL_H
#define NT_CULL_H
#include <stdint.h>
#include <stdbool.h>
typedef enum NtCullState { NT_CULL_ACTIVE=0, NT_CULL_NEAR_UPDATE=1, NT_CULL_FROZEN=2 } NtCullState;
static inline NtCullState nt_cull_classify(int32_t dx,int32_t dy,uint32_t active_sq,uint32_t near_sq)
{
    uint64_t d=(uint64_t)((int64_t)dx*dx)+(uint64_t)((int64_t)dy*dy);
    if(d<=active_sq)return NT_CULL_ACTIVE;
    if(d<=near_sq)return NT_CULL_NEAR_UPDATE;
    return NT_CULL_FROZEN;
}
#endif
