#ifndef ONYX_ADSP_POWER_WIRE_H
#define ONYX_ADSP_POWER_WIRE_H
#include <stdint.h>
#define ONYX_ADSP_POWER_MAGIC 0x3152575050534441ULL
#define ONYX_ADSP_POWER_BYTES 196608u
#define ONYX_ADSP_METADATA_BYTES 16384u
struct onyx_adsp_power_wire {
 volatile uint64_t magic,version,bytes,ready,metadata0,metadata1,metadata_bytes,reserved;
 volatile uint64_t request,function,info,image,arg1,arg2,pad0,pad1;
 volatile uint64_t completed,accepted,status,phase,result[4];
 volatile uint64_t entries,returns,last_function,last_return,last_session,alive,pad2,pad3;
};
_Static_assert(sizeof(struct onyx_adsp_power_wire)==256,"ADSP power mailbox");
static inline int onyx_adsp_power_allowed(uint64_t fn,uint64_t info,uint64_t image,uint64_t b,uint64_t c,uint64_t meta0,uint64_t meta1)
{
 if(image!=1&&image!=36)return 0;
 if(fn==0x42000201u)return info==0x82&&!c&&b==(image==1?meta0:meta1);
 if(fn==0x42000202u){
  uint64_t base=image==1?0x9a300000u:0x99d80000u;
  uint64_t bytes=image==1?0x4080000u:0x80000u;
  return info==3&&b==base&&c&&!(c&4095)&&c<=bytes;
 }
 return (fn==0x42000205u||fn==0x42000206u)&&info==1&&!b&&!c;
}
#endif
