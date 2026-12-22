/* PAS uses explicit Dada register/session handling, on this firmware CPU.
 * This is a selected transport, never a retry fallback after another SMC. */
#ifndef ONYX_SCM_EFI_TEST
static __attribute__((noinline)) void onyx_pas_smc_once(uint64_t r[8])
{
 register uint64_t x0 __asm__("x0")=r[0],x1 __asm__("x1")=r[1],x2 __asm__("x2")=r[2],x3 __asm__("x3")=r[3];
 register uint64_t x4 __asm__("x4")=r[4],x5 __asm__("x5")=r[5],x6 __asm__("x6")=r[6],x7 __asm__("x7")=r[7];
 __asm__ volatile("smc #0" : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3),"+r"(x4),"+r"(x5),"+r"(x6),"+r"(x7)
 : : "x8","x9","x10","x11","x12","x13","x14","x15","x16","x17","cc","memory");
 r[0]=x0;r[1]=x1;r[2]=x2;r[3]=x3;r[4]=x4;r[5]=x5;r[6]=x6;r[7]=x7;
}
#else
static void onyx_pas_smc_once(uint64_t r[8]);
#endif
/* PAS has no EFI/storage/timer dependency while its secure context is live.
 * Serialize its continuation window against local firmware IRQ handlers. */
static uint64_t onyx_pas_irq_save(void)
{
#ifdef ONYX_SCM_EFI_TEST
 extern uint64_t onyx_test_irq_save(void);return onyx_test_irq_save();
#else
 uint64_t saved;__asm__ volatile("mrs %0, daif\nmsr daifset, #2\nisb" : "=r"(saved) :: "memory");return saved;
#endif
}
static void onyx_pas_irq_restore(uint64_t saved)
{
#ifdef ONYX_SCM_EFI_TEST
 extern void onyx_test_irq_restore(uint64_t);onyx_test_irq_restore(saved);
#else
 /* Restore only the IRQ mask changed here, preserving other DAIF bits. */
 if(!(saved&128))__asm__ volatile("msr daifclr, #2\nisb" ::: "memory");
#endif
}
static uint64_t onyx_pas_cpu_state(unsigned reg)
{
#ifdef ONYX_SCM_EFI_TEST
 extern uint64_t onyx_test_cpu_state(unsigned);return onyx_test_cpu_state(reg);
#else
 if(reg==0)return READ_SYSREG(DAIF);
 if(reg==1)return READ_SYSREG(ISR_EL1);
 if(reg==2)return READ_SYSREG(MPIDR_EL1);
 if(reg==3)return READ_SYSREG(CNTVCT_EL0);
 return READ_SYSREG(CNTFRQ_EL0);
#endif
}
static void onyx_pas_trace_reset(uint64_t request,uint64_t function)
{
 /* Stale records are invalid when returned=0; no bulk writes to UC RAM. */
 volatile uint64_t *h=(volatile uint64_t *)(void *)&pas_trace;
 const uint64_t value[8]={ONYX_PAS_TRACE_MAGIC,2,sizeof(pas_trace),0,0,request,function,0};
 for(unsigned n=0;n<8;n++)h[n]=value[n];
 __asm__ volatile("dmb oshst" ::: "memory");
}
static unsigned pas_interrupt_count,pas_entry_count,pas_return_count;
static uint64_t pas_start_ticks;
static void onyx_pas_smc_begin(void){
 onyx_pas_trace_reset(scm_proxy.request,scm_proxy.function);
 __asm__ volatile("dmb oshst" ::: "memory");
 pas_interrupt_count=pas_entry_count=pas_return_count=0;scm_proxy.entries=scm_proxy.returns=scm_proxy.last_return=scm_proxy.last_session=scm_proxy.last_function=0;pas_start_ticks=onyx_pas_cpu_state(3);}
static unsigned onyx_pas_smc_interrupted(void){
 /* INTERRUPTED is a continuation, not a failed new call. A fixed 100-call
  * quota stopped the observed transaction at R=1/N=100. Bound elapsed
  * time instead, with a secondary finite guard if the counter stops. */
 uint64_t freq=onyx_pas_cpu_state(4),elapsed=onyx_pas_cpu_state(3)-pas_start_ticks;
 ++pas_interrupt_count;
 return freq && elapsed/freq<5 && pas_interrupt_count<65536;
}
static void onyx_pas_smc_failure(uint64_t result[4],unsigned reason)
{
 uint64_t ticks=onyx_pas_cpu_state(3)-pas_start_ticks,freq=onyx_pas_cpu_state(4);
 result[0]=reason;result[1]=pas_interrupt_count;result[2]=onyx_pas_cpu_state(0);result[3]=onyx_pas_cpu_state(1);
 scm_proxy.pad=freq?(ticks/freq)*1000000+(ticks%freq)*1000000/freq:0;
}
static void onyx_pas_smc_progress(uint64_t kind,uint64_t queue,uint64_t call)
{
 scm_proxy.phase=8;scm_proxy.pad=(kind<<56)|((queue&0xffffffu)<<32)|(uint32_t)call;
 __asm__ volatile("dmb oshst" ::: "memory");
}
static void onyx_pas_smc_delay(void)
{
#ifndef ONYX_SCM_EFI_TEST
 uint64_t freq=READ_SYSREG(CNTFRQ_EL0),start=READ_SYSREG(CNTVCT_EL0);
 for(unsigned n=0;n<1000000;n++)if(READ_SYSREG(CNTVCT_EL0)-start>=freq/1000)break;
#endif
}
static void onyx_pas_trace_before(const uint64_t r[8])
{
 uint64_t n=pas_trace.entered;
 if(n<16){for(unsigned j=0;j<8;j++)pas_trace.record[n].input[j]=r[j];
  __asm__ volatile("dmb oshst" ::: "memory");}
 pas_trace.entered=n+1;__asm__ volatile("dmb oshst" ::: "memory");
}
static void onyx_pas_trace_after(const uint64_t r[8])
{
 uint64_t n=pas_trace.returned;
 if(n<16){for(unsigned j=0;j<8;j++)pas_trace.record[n].output[j]=r[j];
  __asm__ volatile("dmb oshst" ::: "memory");}
 pas_trace.returned=n+1;__asm__ volatile("dmb oshst" ::: "memory");
}
static void onyx_pas_smc_enter(uint64_t fn)
{
 scm_proxy.phase=6;scm_proxy.pad=fn;scm_proxy.entries=++pas_entry_count;scm_proxy.returns=pas_return_count;scm_proxy.last_function=fn;
 __asm__ volatile("dmb oshst" ::: "memory");
 __asm__ volatile("dmb oshst" ::: "memory");
}
static void onyx_pas_smc_exit(const uint64_t r[8])
{
 scm_proxy.phase=7;scm_proxy.pad=r[0];scm_proxy.entries=pas_entry_count;scm_proxy.returns=++pas_return_count;scm_proxy.last_return=r[0];scm_proxy.last_session=r[6];
 __asm__ volatile("dmb oshst" ::: "memory");
 __asm__ volatile("dmb oshst" ::: "memory");
}
#include "onyx_pas_smc.h"
/* Audited Onyx ScmDxeCompat 0x50002 prefix; SipSysCall is slot 7. */
struct onyx_efi_scm {
 uint64_t revision;void *slots[6];
 efi_status (EFIAPI *sip)(void *,uint32_t,uint32_t,uint64_t [10],uint64_t [4]);
};
static struct onyx_efi_scm *SCM_PROXY;
/* Own ABI from Mu_Basecore/MdePkg/Include/Protocol/Cpu.h, slot7. */
struct onyx_efi_cpu {void *slot[7];efi_status (EFIAPI *set_attributes)(void *,uint64_t,uint64_t,uint64_t);};
static int onyx_mailbox_uncached_prepare(void)
{
 const efi_guid guid={0x26baccb1,0x6f42,0x11d4,{0xbc,0xe7,0,0x80,0xc7,0x3c,0x88,0x81}};
 struct onyx_efi_cpu *cpu=0;
 efi_status rc=BS->locate_protocol(&guid,0,(void **)&cpu);
 if(EFI_ERROR(rc)||!cpu||!cpu->set_attributes)return -1;
 /* Each object owns a separate aligned4KiB page. Flush/invalidate all
  * cached contents BEFORE changing loader attributes. No live kernel or
  * pending call exists at this preparation boundary. CPU protocol owns
  * page-table splitting and TLB/cache synchronization. */
 const uint64_t pages[]={(uint64_t)(uintptr_t)&scm_proxy,(uint64_t)(uintptr_t)&pas_trace,(uint64_t)(uintptr_t)&gpu_handoff};
 for(unsigned n=0;n<3;n++){
  if(pages[n]&4095)return -1;
  flush_dcache(pages[n],pages[n]+4096);
  /* Keep Device memory on both CPUs: XNU low physical addresses
   * outside its DRAM window use the Device WCOMB fallback. */
  rc=cpu->set_attributes(cpu,pages[n],4096,1);
  print("GPU mailbox %x PA=%x uncached setup=%x\n",(uint64_t)n,pages[n],rc);
  if(EFI_ERROR(rc))return -1;
 }
 return 0;
}
static uint64_t pas_source_staged;
static uint64_t pas_bounce;static unsigned pas_bounce_staged;
static void onyx_pas_bounce_prepare(void)
{
 const efi_guid guid={0x26baccb1,0x6f42,0x11d4,{0xbc,0xe7,0,0x80,0xc7,0x3c,0x88,0x81}};
 struct onyx_efi_cpu *cpu=0;uint64_t allocation=0xffffffffu;pas_bounce=0;pas_bounce_staged=0;pas_source_staged=0;
 efi_status rc=BS->locate_protocol(&guid,0,(void **)&cpu);
 if(EFI_ERROR(rc)||!cpu||!cpu->set_attributes){print("PAS metadata: CPU memory-attribute protocol unavailable\n");return;}
 /* Keep full128KiB claim; use one aligned64KiB interior region. */
 rc=BS->allocate_pages(1,2,32,&allocation);
 if(EFI_ERROR(rc)||allocation<0x80000000ULL||allocation>0x100000000ULL-131072)return;
 uint64_t aligned=(allocation+65535)&~65535ULL;
 if(aligned<allocation||aligned+65536>allocation+131072)return;
 rc=cpu->set_attributes(cpu,aligned,65536,1); /* EFI_MEMORY_UC */
 print("PAS metadata: isolated low64KiB PA=%x UC status=%x\n",aligned,rc);
 if(!EFI_ERROR(rc))pas_bounce=aligned;
}
static int onyx_pas_bounce_copy(uint64_t source)
{
 if(!pas_bounce||pas_bounce_staged)return -1;
#ifdef ONYX_SCM_EFI_TEST
 extern const uint8_t *onyx_test_pas_source(uint64_t);extern volatile uint8_t *onyx_test_pas_destination(uint64_t);
 const uint8_t *src=onyx_test_pas_source(source);volatile uint8_t *dst=onyx_test_pas_destination(pas_bounce);
#else
 flush_dcache(source,source+4044);
 const uint8_t *src=(const void *)(uintptr_t)source;volatile uint8_t *dst=(void *)(uintptr_t)pas_bounce;
#endif
 if(!src||!dst||src[0]!=0x7f||src[1]!='E'||src[2]!='L'||src[3]!='F'||src[4]!=1)return -1;
 for(unsigned n=0;n<65536;n++)dst[n]=n<4044?src[n]:0;
 __asm__ volatile("dsb sy" ::: "memory");
 for(unsigned n=0;n<4044;n++)if(dst[n]!=src[n])return -1;
 pas_source_staged=source;pas_bounce_staged=1;return 0;
}
static void onyx_scm_proxy_prepare(void){
 const efi_guid guid={0x77ed108d,0x8524,0x4b8b,{0x9d,0x2e,0x34,0x98,0x7a,0xec,0xb9,0xc1}};
 efi_status rc=BS->locate_protocol(&guid,NULL,(void **)&SCM_PROXY);
 scm_proxy=(struct onyx_scm_proxy_wire){.magic=ONYX_SCM_PROXY_MAGIC,.version=3,.bytes=sizeof(scm_proxy)};
 print("GPU SCM proxy: locate=%x revision=%x\n",rc,SCM_PROXY?SCM_PROXY->revision:0);
 if(!EFI_ERROR(rc)&&SCM_PROXY&&SCM_PROXY->revision==0x50002&&SCM_PROXY->sip&&!onyx_mailbox_uncached_prepare()){scm_proxy.ready=1;scm_proxy.revision=SCM_PROXY->revision;}
 else print("GPU SCM proxy disabled: ABI or uncached-mailbox setup failed\n");
 onyx_pas_bounce_prepare();
 __asm__ volatile("dmb oshst" ::: "memory");
}
static uint32_t onyx_scm_proxy_reset(void){
#ifdef ONYX_SCM_EFI_TEST
 extern uint32_t onyx_test_scm_reset(void);return onyx_test_scm_reset();
#else
 return *(volatile uint32_t *)(uintptr_t)0x03d7e000;
#endif
}
static void onyx_pas_guard_phase(uint64_t phase,uint64_t detail)
{
 scm_proxy.phase=phase;scm_proxy.pad=detail;
 __asm__ volatile("dmb oshst" ::: "memory");
}
static void onyx_dispatch_stage(uint64_t stage)
{
 gpu_handoff.acknowledgement_pad[6]=stage;
 __asm__ volatile("dmb oshst" ::: "memory");
}
static __attribute__((noinline)) void onyx_scm_proxy_service(uint64_t pause){
 onyx_dispatch_stage(1);
 __asm__ volatile("dmb oshld" ::: "memory");
 uint64_t request=scm_proxy.request;onyx_dispatch_stage(2);
 if(!request||request==scm_proxy.completed)return;
 onyx_dispatch_stage(3);
 uint64_t function=scm_proxy.function,argument=scm_proxy.argument,b=scm_proxy.argument1,c=scm_proxy.argument2,info=scm_proxy.arginfo;
 onyx_dispatch_stage(4);
 /* A phase14 deferred request is the SAME accepted transaction, not
  * a new request. Preserve nonce/counters while waiting for log ACK. */
 if(scm_proxy.accepted!=request){
 /* Publish a fresh request-tagged trace BEFORE acceptance, guards or
  * MMIO. A previous capability query must never look like init returned. */
 onyx_dispatch_stage(21);
 scm_proxy.status=0x8000000000000002ULL;scm_proxy.phase=0;scm_proxy.pad=0;
 onyx_dispatch_stage(22);
 scm_proxy.accepted=0;scm_proxy.entries=scm_proxy.returns=scm_proxy.last_return=scm_proxy.last_session=scm_proxy.last_function=0;
 onyx_dispatch_stage(23);
 for(unsigned n=0;n<4;n++)scm_proxy.result[n]=0;
 onyx_dispatch_stage(24);
 /* Trace reset occurs after acceptance publication below. */
 __asm__ volatile("dmb oshst" ::: "memory");
 __asm__ volatile("dmb oshst" ::: "memory");
 scm_proxy.phase=5;
 __asm__ volatile("dmb oshst" ::: "memory");
 /* Dedicated response line contains the loader-owned ACCEPTED nonce, never a function or
  * a caller-written request. Publish only after all old state is reset. */
 onyx_dispatch_stage(5);
 scm_proxy.accepted=request;
 __asm__ volatile("dmb oshst" ::: "memory");
 onyx_dispatch_stage(6);
 onyx_pas_trace_reset(request,function);onyx_dispatch_stage(7);
 }else {
  /* Explicit same-request state recovery; never silently spin on an
   * accepted request and never resend a possibly entered SMC. */
  uint64_t phase=scm_proxy.phase;onyx_dispatch_stage(40+phase);
  if(phase==2||phase==3||phase==4){
   __asm__ volatile("dmb oshst" ::: "memory");scm_proxy.completed=request;return;
  }
  if(scm_proxy.entries||scm_proxy.returns||!(phase==0||phase==5||phase==14)){
   scm_proxy.status=0x8000000000000012ULL;scm_proxy.phase=4;
   __asm__ volatile("dmb oshst" ::: "memory");scm_proxy.completed=request;return;
  }
  /* Only pre-entry states with zero raw entries/returns can proceed. */
 }
 if(scm_proxy.magic==ONYX_SCM_PROXY_MAGIC&&scm_proxy.version==3&&scm_proxy.bytes==sizeof(scm_proxy)&&scm_proxy.ready&&SCM_PROXY&&scm_proxy.pause==pause&&gpu_handoff.request==pause&&gpu_handoff.acknowledgement==pause&&
    SCM_PROXY->revision==0x50002&&onyx_scm_proxy_request_allowed(function,info,argument,b,c)&&
    1){
  if(function==0x42000201u){
   /* Explicit pre-call log permit, never valid after entering SMC. */
   if(gpu_handoff.request_pad[2]!=request){scm_proxy.phase=3;goto completed;}
   /* Logging is observational. No log-ready peer ACK or UFS operation
    * may block this accepted, idle-before-PAS transaction. */
  }
  onyx_pas_guard_phase(10,0x03d7e000);
  uint32_t reset=onyx_scm_proxy_reset();
  onyx_pas_guard_phase(11,reset);
  if(reset!=0&&reset!=1){scm_proxy.phase=3;goto completed;}
  int pas=function==0x42000201u||function==0x42000202u||function==0x42000205u||function==0x42000206u||function==ONYX_SCM_ZAP_COPY||function==ONYX_SCM_PAS_STAGE;
  if((function==0x42002801u||function==ONYX_SCM_GPU_APERTURE)&&reset!=1){scm_proxy.phase=3;goto completed;}
  if(pas){
   onyx_pas_guard_phase(12,0x03d7dfa0);
#ifdef ONYX_SCM_EFI_TEST
   extern uint32_t onyx_test_scm_gx(void);uint32_t gx=onyx_test_scm_gx();
#else
   uint32_t gx=*(volatile uint32_t *)(uintptr_t)(0x03d00000+0x1f7e8*4);
#endif
   onyx_pas_guard_phase(13,gx);
   if(reset!=0||gx==~0u||(gx&3)){scm_proxy.phase=3;scm_proxy.pad=((uint64_t)reset<<32)|gx;goto completed;}
  }
  if(function==0x42000201u&&(!pas_bounce_staged||(b!=pas_bounce&&b!=pas_source_staged))){scm_proxy.phase=3;goto completed;}
  uint64_t parameters[10]={argument,b,c},results[4]={0};
  scm_proxy.phase=1;__asm__ volatile("dmb oshst" ::: "memory");
  /* Protocol owns secure convention, continuation and its firmware context.
   * No other loader storage/USB/clock request runs while servicing this box. */
  if(function==ONYX_SCM_PAS_STAGE){
   scm_proxy.status=onyx_pas_bounce_copy(argument)?0x8000000000000007ULL:0;
   if(!scm_proxy.status){results[0]=1;results[1]=pas_bounce;results[2]=1;results[3]=4044;}
  }else if(function==ONYX_SCM_CPU_STATE){
   results[0]=1;results[1]=onyx_pas_cpu_state(0);results[2]=onyx_pas_cpu_state(1);results[3]=onyx_pas_cpu_state(2);scm_proxy.status=0;
  }else if(function==ONYX_SCM_GPU_APERTURE){
   /* qcom_scm_kgsl_set_smmu_aperture: MP service0xc, command0x1b,
    * CP aperture0, selected CB; remaining three fields are unchanged.
    * SipSysCall owns the four-argument extension/convention handling. */
   parameters[0]=0xffff0000u|(uint32_t)argument;
   parameters[1]=parameters[2]=parameters[3]=0xffffffffu;
   scm_proxy.status=SCM_PROXY->sip(SCM_PROXY,0x42000c1b,4,parameters,results);
  }else if(function==ONYX_SCM_ASSIGN){
#ifdef ONYX_SCM_EFI_TEST
   extern const struct onyx_gpu_assign_wire *onyx_test_assign_metadata(uint64_t);const struct onyx_gpu_assign_wire *w=onyx_test_assign_metadata(argument);
#else
   const struct onyx_gpu_assign_wire *w=(void *)(uintptr_t)argument;
   flush_dcache(argument,argument+4096);
#endif
   if(!onyx_gpu_assign_valid(w,b,c,w?w->nonce:0))goto completed;
   /* Validated copy prevents descriptor changes during firmware invocation. */
   struct onyx_gpu_assign_wire snapshot=*w;
   if(!onyx_gpu_assign_valid(&snapshot,b,c,snapshot.nonce))goto completed;
   uint64_t stable=(uint64_t)(uintptr_t)&snapshot;
   clean_dcache(stable,stable+sizeof(snapshot));
   parameters[0]=stable+64;parameters[1]=16;parameters[2]=stable+128;parameters[3]=4;
   parameters[4]=stable+192;parameters[5]=snapshot.destination2?48:24;parameters[6]=0;
   scm_proxy.status=SCM_PROXY->sip(SCM_PROXY,0x42000c16,0x1117,parameters,results);
  }else if(function==ONYX_SCM_ZAP_COPY){
#ifdef ONYX_SCM_EFI_TEST
   extern void onyx_test_scm_copy(uint64_t,size_t,size_t);onyx_test_scm_copy(argument,(size_t)b,(size_t)c);
#else
   volatile uint32_t *destination=(void *)(uintptr_t)0x94e9a000;const uint32_t *source=(const void *)(uintptr_t)argument;
   for(unsigned n=0;n<4096/4;n++)destination[n]=n<b/4?source[n]:0;
   clean_dcache(0x94e9a000,0x94e9a000+4096);
#endif
   scm_proxy.status=0;results[0]=1;
  }else if(pas||(function==0x42000601u&&argument==0x02000201u)){
   unsigned returned=0;
   uint64_t saved_irq=onyx_pas_irq_save();
   scm_proxy.status=onyx_pas_smc((uint32_t)function,(uint32_t)info,parameters,results,&returned);
   onyx_pas_irq_restore(saved_irq);
   if(!returned){for(unsigned n=0;n<4;n++)scm_proxy.result[n]=results[n];scm_proxy.phase=4;goto completed;}
  }else scm_proxy.status=SCM_PROXY->sip(SCM_PROXY,(uint32_t)function,(uint32_t)info,parameters,results);
  for(unsigned n=0;n<4;n++)scm_proxy.result[n]=results[n];
  scm_proxy.phase=2;
 }
completed:
 if(scm_proxy.phase==5)scm_proxy.phase=3; /* precondition rejection, no call */
 __asm__ volatile("dsb sy" ::: "memory");scm_proxy.completed=request;
 __asm__ volatile("dmb oshst" ::: "memory");
}
