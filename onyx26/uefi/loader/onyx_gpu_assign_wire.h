#ifndef ONYX_GPU_ASSIGN_WIRE_H
#define ONYX_GPU_ASSIGN_WIRE_H
#include <stdint.h>
#define ONYX_SCM_ASSIGN 0x4f415347u
#define ONYX_ASSIGN_MAGIC 0x314e47535341584fULL
/* One 4KiB DMA page, metadata stays HLOS-owned. Wire uses explicit LE fields
 * on this little-endian platform; offsets match qcom_scm_assign_mem. */
struct onyx_gpu_assign_wire {
 uint64_t magic,bytes,nonce,reserved[5];
 uint64_t physical,size;uint64_t region_pad[6];
 uint32_t source;uint32_t source_pad[15];
 uint32_t destination,permissions;uint64_t context;uint32_t context_size,pad;
 uint32_t destination2,permissions2;uint64_t context2;uint32_t context_size2,pad2;uint64_t destination_pad[2];
};
_Static_assert(sizeof(struct onyx_gpu_assign_wire)==256,"assignment metadata ABI");
static inline int onyx_gpu_assign_valid(const struct onyx_gpu_assign_wire *w,uint64_t pa,uint64_t bytes,uint64_t nonce){
 if(!w||w->magic!=ONYX_ASSIGN_MAGIC||w->bytes!=256||!nonce||w->nonce!=nonce||w->physical!=pa||w->size!=bytes||
 !pa||(pa&16383)||pa<0x80000000ULL||pa>=(1ULL<<36)||!bytes||(bytes&16383)||bytes>0x100000||bytes>(1ULL<<36)-pa)return 0;
 unsigned shared=w->source==3&&w->destination==3&&w->permissions==6&&w->destination2==10&&w->permissions2==4;
 if(!shared&&!((w->source==3&&w->destination==10&&w->permissions==6)||(w->source==10&&w->destination==3&&w->permissions==7)))return 0;
 if(w->context||w->context_size||w->pad||w->context2||w->context_size2||w->pad2)return 0;
 if(!shared&&(w->destination2||w->permissions2))return 0;
 for(unsigned n=0;n<5;n++)if(w->reserved[n])return 0;
 for(unsigned n=0;n<2;n++)if(w->destination_pad[n])return 0;
 for(unsigned n=0;n<6;n++)if(w->region_pad[n])return 0;
 for(unsigned n=0;n<15;n++)if(w->source_pad[n])return 0;
 return 1;
}
#endif
