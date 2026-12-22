#ifndef ONYX_SCM_PROXY_WIRE_H
#define ONYX_SCM_PROXY_WIRE_H
#include <stdint.h>
/* Cross-CPU Device-memory wire: preserve scalar access width and publication
 * order. Volatile is not synchronization; the callers retain DMB/DSB barriers. */
#include "onyx_gpu_assign_wire.h"
#define ONYX_SCM_PROXY_MAGIC 0x31584f525043534fULL
struct onyx_scm_proxy_wire {
 volatile uint64_t magic,version,bytes,ready,revision;volatile uint64_t header_pad[3];
 volatile uint64_t request;volatile uint64_t function,argument,argument1,argument2,arginfo,pause,request_pad;
 volatile uint64_t completed;volatile uint64_t status,result[4],phase,pad;
 volatile uint64_t accepted;volatile uint64_t entries,returns,last_return,last_session,last_function,alive,accepted_pad;
};
#define ONYX_PAS_TRACE_MAGIC 0x315243545341504fULL
struct onyx_pas_trace_record {volatile uint64_t input[8],output[8];};
struct onyx_pas_trace_wire {volatile uint64_t magic,version,bytes;volatile uint64_t entered,returned;volatile uint64_t pad[3];struct onyx_pas_trace_record record[16];};
_Static_assert(sizeof(struct onyx_pas_trace_wire)==2112,"PAS trace ABI");
_Static_assert(sizeof(struct onyx_scm_proxy_wire)==256,"SCM proxy ABI");
_Static_assert(__builtin_offsetof(struct onyx_scm_proxy_wire,request)==64,"kernel request line");
_Static_assert(__builtin_offsetof(struct onyx_scm_proxy_wire,completed)==128,"loader result line");
_Static_assert(__builtin_offsetof(struct onyx_scm_proxy_wire,accepted)==192,"loader acknowledgement line");
static inline int onyx_scm_proxy_allowed(uint64_t function,uint64_t argument){
 return (function==0xc2000601u&&argument==0x02000601u)||
 (function==0x42000601u&&(argument==0x02000c1bu||argument==0x02002801u||argument==0x02000201u||argument==0x02000202u||argument==0x02000205u||argument==0x02000206u))||
 (function==0x42002801u&&argument==11);
}
#define ONYX_SCM_GPU_APERTURE 0x4f415054u
#define ONYX_SCM_PAS_STAGE 0x4f4d4554u
#define ONYX_SCM_CPU_STATE 0x4f435055u
#define ONYX_SCM_ZAP_COPY 0x4f5a4150u
static inline int onyx_scm_proxy_request_allowed(uint64_t function,uint64_t info,uint64_t a,uint64_t b,uint64_t c){
 if(info==1&&!b&&!c&&onyx_scm_proxy_allowed(function,a))return 1;
 if(function==ONYX_SCM_PAS_STAGE)return info==2&&a>=0x100000000ULL&&a<(1ULL<<36)-16384&&!(a&4095)&&b==4044&&!c;
 if(function==ONYX_SCM_CPU_STATE)return !info&&!a&&!b&&!c;
 if(function==ONYX_SCM_GPU_APERTURE)return info==1&&a<22&&!b&&!c;
 if(function==0x42000201u)return info==0x82&&a==13&&!c&&b>=0x80000000ULL&&b<(1ULL<<36)&&!(b&4095);
 if(function==0x42000202u)return info==3&&a==13&&b==0x94e9a000&&c==4096;
 if(function==0x42000205u||function==0x42000206u)return info==1&&a==13&&!b&&!c;
 if(function==ONYX_SCM_ZAP_COPY)return info==3&&a>=0x80000000ULL&&a<(1ULL<<36)-4096&&!(a&4095)&&b==0x3b4&&c==0x3b4;
 if(function==ONYX_SCM_ASSIGN)return info==3&&a>=0x80000000ULL&&a<(1ULL<<36)-4096&&!(a&4095)&&b>=0x80000000ULL&&b<(1ULL<<36)&&!(b&16383)&&c&&!(c&16383)&&c<=0x100000&&c<=(1ULL<<36)-b&&!(a<b+c&&b<a+4096);
 return 0;
}
#endif
