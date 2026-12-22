/* Dedicated bootstrap-only ADSP PAS queue. No GPU register reads, no GPU PAS
 * guard bypass and no kernel direct-SMC fallback. The firmware CPU services
 * this only outside a GPU lease, serially with its other firmware operations. */
#include "onyx_adsp_power_wire.h"
static struct onyx_adsp_power_wire *adsp_power;
static unsigned power_interrupted;
static uint64_t power_started;
static void power_pas_begin(void){
 power_interrupted=0;power_started=onyx_pas_cpu_state(3);
 adsp_power->entries=adsp_power->returns=0;
}
static unsigned power_pas_interrupted(void){
 uint64_t f=onyx_pas_cpu_state(4),elapsed=onyx_pas_cpu_state(3)-power_started;
 return f&&elapsed/f<5&&++power_interrupted<65536;
}
static void power_pas_failure(uint64_t r[4],unsigned reason){r[0]=reason;r[1]=power_interrupted;r[2]=r[3]=0;}
static void power_pas_progress(uint64_t kind,uint64_t queue,uint64_t call){(void)kind;(void)queue;(void)call;}
static void power_pas_trace(const uint64_t r[8]){(void)r;}
static void power_pas_enter(uint64_t fn){adsp_power->last_function=fn;adsp_power->entries++;__asm__ volatile("dmb oshst":::"memory");}
static void power_pas_exit(const uint64_t r[8]){adsp_power->last_return=r[0];adsp_power->last_session=r[6];adsp_power->returns++;__asm__ volatile("dmb oshst":::"memory");}
/* Reuse the already reviewed SMCCC continuation algorithm with independent
 * state. No GPU mailbox field or GPU trace record is borrowed or overwritten. */
#define onyx_pas_smc_regs power_pas_regs
#define onyx_pas_smc power_pas_call
#define onyx_pas_smc_begin power_pas_begin
#define onyx_pas_smc_interrupted power_pas_interrupted
#define onyx_pas_smc_failure power_pas_failure
#define onyx_pas_smc_progress power_pas_progress
#define onyx_pas_trace_before power_pas_trace
#define onyx_pas_trace_after power_pas_trace
#define onyx_pas_smc_enter power_pas_enter
#define onyx_pas_smc_exit power_pas_exit
#include "onyx_pas_smc.h"
#undef onyx_pas_smc_regs
#undef onyx_pas_smc
#undef onyx_pas_smc_begin
#undef onyx_pas_smc_interrupted
#undef onyx_pas_smc_failure
#undef onyx_pas_smc_progress
#undef onyx_pas_trace_before
#undef onyx_pas_trace_after
#undef onyx_pas_smc_enter
#undef onyx_pas_smc_exit
static int onyx_adsp_reserve(uint64_t base,uint64_t bytes)
{
 static uint8_t map[65536];uint64_t size=sizeof(map),key,stride;uint32_t version;
 if(EFI_ERROR(BS->get_memory_map(&size,map,&key,&stride,&version))||stride<sizeof(efi_memory_descriptor)||size%stride)return 0;
 uint64_t end=base+bytes,pos=base;
 while(pos<end){
  efi_memory_descriptor *found=NULL;
  for(uint64_t off=0;off<size;off+=stride){
   efi_memory_descriptor *d=(void *)(map+off);
   if(d->pages>(~0ULL-d->phys_start)/4096)return 0;
   if(d->phys_start<=pos&&pos<d->phys_start+d->pages*4096){found=d;break;}
  }
  if(!found)return 0;
  uint64_t stop=found->phys_start+found->pages*4096;if(stop>end)stop=end;
  if(found->type==EfiConventionalMemory){
   uint64_t address=pos;
   if(EFI_ERROR(BS->allocate_pages(AllocateAddress,EfiLoaderData,(stop-pos)/4096,&address))||address!=pos)return 0;
  }else if(found->type!=0)return 0; /* Never overwrite loader, BS or runtime memory. */
  pos=stop;
 }
 return 1;
}
static void onyx_adsp_power_prepare(void)
{
 const efi_guid guid={0x26baccb1,0x6f42,0x11d4,{0xbc,0xe7,0,0x80,0xc7,0x3c,0x88,0x81}};
 struct onyx_efi_cpu *cpu=NULL;uint64_t allocation=0xffffffffu;
 if(!SCM_PROXY||SCM_PROXY->revision!=0x50002||EFI_ERROR(BS->locate_protocol(&guid,NULL,(void **)&cpu))||!cpu||!cpu->set_attributes)return;
 if(!onyx_adsp_reserve(0x9a300000,0x4080000)||!onyx_adsp_reserve(0x99d80000,0x80000)){
  print("adsp-power: firmware memory ownership unavailable; DSP startup disabled\n");return;
 }
 if(EFI_ERROR(BS->allocate_pages(1,2,64,&allocation))||allocation<0x80000000u||allocation>0x100000000ULL-262144)return;
 uint64_t base=(allocation+65535)&~65535ULL;
 if(base+ONYX_ADSP_POWER_BYTES>allocation+262144||EFI_ERROR(cpu->set_attributes(cpu,base,ONYX_ADSP_POWER_BYTES,1)))return;
 adsp_power=(void *)(uintptr_t)base;
 volatile uint64_t *words=(void *)adsp_power;for(unsigned n=0;n<32;n++)words[n]=0;
 adsp_power->magic=ONYX_ADSP_POWER_MAGIC;adsp_power->version=1;adsp_power->bytes=sizeof(*adsp_power);
 adsp_power->metadata0=base+65536;adsp_power->metadata1=base+131072;adsp_power->metadata_bytes=16384;
 __asm__ volatile("dmb oshst":::"memory");adsp_power->ready=1;
 print("adsp-power: isolated low metadata and bootstrap PAS service at %x\n",base);
}
static int onyx_adsp_power_poisoned(void){return adsp_power&&adsp_power->phase==4;}
static void onyx_adsp_power_service(void)
{
 if(!adsp_power||!adsp_power->ready||gpu_handoff.request)return;
 __asm__ volatile("dmb oshld":::"memory");
 uint64_t nonce=adsp_power->request;if(!nonce||nonce==adsp_power->completed||adsp_power->phase==4)return;
 uint64_t fn=adsp_power->function,info=adsp_power->info,image=adsp_power->image,b=adsp_power->arg1,c=adsp_power->arg2;
 adsp_power->status=0x8000000000000002ULL;adsp_power->phase=2;
 adsp_power->accepted=nonce;__asm__ volatile("dmb oshst":::"memory");
 if(adsp_power->pad0||adsp_power->pad1||!onyx_adsp_power_allowed(fn,info,image,b,c,adsp_power->metadata0,adsp_power->metadata1)||adsp_power->request!=nonce)goto done;
 if(fn==0x42000201u){
  const volatile uint8_t *h=(void *)(uintptr_t)b;
  if(h[0]!=0x7f||h[1]!='E'||h[2]!='L'||h[3]!='F'||h[4]!=1||h[5]!=1)goto done;
 }
 {
  uint64_t args[10]={image,b,c},results[4]={0};unsigned returned=0;
  adsp_power->phase=1;__asm__ volatile("dmb oshst":::"memory");
  uint64_t saved=onyx_pas_irq_save();
  efi_status rc=power_pas_call((uint32_t)fn,(uint32_t)info,args,results,&returned);
  if(returned)onyx_pas_irq_restore(saved);
  adsp_power->status=rc;for(unsigned n=0;n<4;n++)adsp_power->result[n]=results[n];
  adsp_power->phase=returned?3:4;
 }
done:
 __asm__ volatile("dsb sy":::"memory");adsp_power->completed=nonce;
 __asm__ volatile("dmb oshst":::"memory");
}
