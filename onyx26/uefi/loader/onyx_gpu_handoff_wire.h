#ifndef ONYX_GPU_HANDOFF_WIRE_H
#define ONYX_GPU_HANDOFF_WIRE_H
#include <stdint.h>
/* Cross-CPU Device-memory wire: preserve scalar access width and publication
 * order. Volatile is not synchronization; the callers retain DMB/DSB barriers. */
#define ONYX_GPU_SNAPSHOT_CAP 0x3150414e53475055ULL
#define ONYX_GPU_HANDOFF_MAGIC 0x31464f484750584eULL
/* Separate cache lines: kernel writes request, loader writes acknowledgement.
 * An ACK proves loader quiescence except an explicitly requested SCM proxy
 * operation or a synchronized journal snapshot; it does not establish SMMU bank or regulator ownership. */
/* request_pad0=snapshot permit; request_pad1=post-snapshot resume challenge.
 * acknowledgement_pad1=loader dispatch resumed for that challenge. */
struct onyx_gpu_handoff_wire {
 volatile uint64_t magic,version,bytes,enabled;volatile uint64_t reserved[4];
 volatile uint64_t request;volatile uint64_t request_pad[7];
 volatile uint64_t acknowledgement;volatile uint64_t acknowledgement_pad[7];
};
_Static_assert(sizeof(struct onyx_gpu_handoff_wire)==192,"handoff wire ABI");
#endif
