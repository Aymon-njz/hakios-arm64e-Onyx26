#ifndef ONYX_GPU_PARENT_CLOCK_H
#define ONYX_GPU_PARENT_CLOCK_H
#include <stdint.h>
#define ONYX_PARENT_READY 0u
#define ONYX_PARENT_INVALID 1u
/* Legacy provider-only status. Current XNU rejects it; only firmware-CPU
 * activation plus hardware verification may produce READY. */
#define ONYX_PARENT_PROVIDER_ONLY 2u
/* GCC GPU CPH uses BRANCH_HALT_ENABLE_VOTED: bit31 set means enabled.
 * GPUCC's ordinary branches use the opposite polarity; do not reuse this
 * helper for them. NOC FSM status2 is also an ON acknowledgement. */
static inline int onyx_parent_leaf_running(uint32_t value)
{return value!=0xffffffffu&&(value&1)&&((value&0x80000000u)||((value>>28)&7)==2);}
struct onyx_gpu_parent_clock {uint64_t version,status,id,hz,on,enabled;};
_Static_assert(sizeof(struct onyx_gpu_parent_clock)==48,"parent clock handoff ABI");
#endif
