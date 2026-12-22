/* PAS13 SMCCC on the serialized firmware CPU. Dada's INTERRUPTED handling
 * plus Onyx stock qcom_scm-smc WAITQ_SLEEP/WAKE/ACK/RESUME protocol.
 * No retry of an original PAS request after a yielded secure context. */
static unsigned onyx_pas_smc_regs(uint64_t r[8])
{
 uint64_t fn=r[0],info=r[1],a=r[2],b=r[3],c=r[4],session=0;
 for(unsigned n=0;;n++){
  uint64_t v[8]={n?1:fn,info,a,b,c,0,session,0};
  onyx_pas_trace_before(v);onyx_pas_smc_enter(v[0]);onyx_pas_smc_once(v);onyx_pas_trace_after(v);onyx_pas_smc_exit(v);session=v[6];
  for(unsigned j=0;j<8;j++)r[j]=v[j];
  if(r[0]!=1)return 1;
  /* Exact on-device qcom-scm.ko continuation: immediate retry of
   * x0=1 with original args and returned x6; no timer/sleep between.
   * WAITQ_SLEEP still waits for an explicit matching wake separately. */
  if(!onyx_pas_smc_interrupted())return 0;
 }
 return 0;
}
static efi_status onyx_pas_smc(uint32_t fn,uint32_t info,const uint64_t args[10],uint64_t result[4],unsigned *returned)
{
 uint64_t r[8]={fn,info,args[0],args[1],args[2],0,0,0};
 unsigned polls=0,reason=11;*returned=0;onyx_pas_smc_begin();
 for(unsigned events=0;events<100;events++){
  if(!onyx_pas_smc_regs(r)){reason=1;goto unresolved;}
  if(r[0]==2||r[0]==3){
   uint64_t kind=r[0],wq=r[1],call=r[2],flags=r[3];
   onyx_pas_smc_progress(kind,wq,call);
   if(wq>0xffffffffu||call>0xffffffffu){reason=2;goto unresolved;}
   if(kind==2){
    /* Stock IRQ work retrieves wake contexts with FAST GET_WQ_CTX on
     * this multi-SMC firmware. Poll only while this CPU owns all SCM.
     * Never resume until a matching explicit wake is received. */
    for(;;){
     if(polls++>=5000){reason=3;goto unresolved;}
     uint64_t wake[8]={0xc2002403u,0,0,0,0,0,0,0};
     if(!onyx_pas_smc_regs(wake)){reason=4;goto unresolved;}
     if(wake[0]){reason=5;goto unresolved;}
     if(wake[2]){
      if(wake[1]!=wq){reason=6;goto unresolved;}
      if(wake[2]!=1&&wake[2]!=2){reason=7;goto unresolved;}
      if(wake[3]>1){reason=8;goto unresolved;}
      break;
     }
     if(wake[3]>1){reason=8;goto unresolved;}
     onyx_pas_smc_delay();
    }
    r[0]=0x42002402u; /* WAITQ_RESUME, original call-context token */
   }else{
    if(flags!=1&&flags!=2){reason=9;goto unresolved;}
    r[0]=0x42002401u; /* WAITQ_ACK; sole outstanding client owns wake */
   }
   r[1]=1;r[2]=call;for(unsigned j=3;j<8;j++)r[j]=0;
   continue;
  }
  if(r[0]&&(int64_t)r[0]>0){reason=10;goto unresolved;}
  *returned=1;
  result[0]=r[0]?r[0]:1;result[1]=r[1];result[2]=r[2];result[3]=r[3];
  return r[0]?0x8000000000000007ULL:0;
 }
unresolved:
 onyx_pas_smc_failure(result,reason);
 /* Includes exhausted INTERRUPTED, bad/wrong wake, and WAITQ timeout.
  * Returned=0 keeps the lease, domain and secure context quarantined. */
 return 0x8000000000000012ULL;
}
