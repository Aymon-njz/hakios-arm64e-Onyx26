/* Included after BS/print and firmware GPU gate declarations. */
/* Prefix ABI from QcomPkg/Include/Protocol/EFIClock.h. */
struct onyx_efi_clock {
 uint64_t version;
 efi_status (EFIAPI *get_id)(void *,const char *,uint64_t *);
 efi_status (EFIAPI *enable)(void *,uint64_t);
 void *disable;
 efi_status (EFIAPI *is_enabled)(void *,uint64_t,uint8_t *);
 efi_status (EFIAPI *is_on)(void *,uint64_t,uint8_t *);
 void *set_freq;
 efi_status (EFIAPI *get_freq)(void *,uint64_t,uint32_t *);
 void *calc_freq;void *reserved_9_through_30[22];
 efi_status (EFIAPI *get_component_id)(void *,const char *,uint64_t *);
};
static struct onyx_gpu_parent_clock
onyx_firmware_parent_prepare(void)
{
 struct onyx_gpu_parent_clock result={.version=1,.status=1};
 const efi_guid guid={0x241afae6,0x885f,0x4f6c,{0xa7,0xea,0xc2,0x8e,0xab,0x79,0xc3,0xe5}};
 struct onyx_efi_clock *clock=NULL;
 efi_status rc=BS->locate_protocol(&guid,NULL,(void **)&clock);
 print("GPU parent: Clock protocol lookup=%x\n",rc);
 if(EFI_ERROR(rc)||!clock)return result;
 print("GPU parent: Clock protocol version=%x\n",clock->version);
 if((clock->version>>16)!=1||!clock->get_id||!clock->enable||!clock->is_enabled||!clock->is_on||!clock->get_freq)return result;
 /* The GPU CPH gate is an undivided child of fixed GPLL0 in Tuna.
  * Some ClockDxe versions do not recursively initialize that provider.
  * Let firmware initialize/enable it, then require the expected 600MHz
  * configuration. No explicit frequency-set or raw PLL-write request. */
 uint64_t source_id=0;uint32_t source_hz=0;
 int source_valid=0;
 efi_status source_lookup=clock->get_id(clock,"gcc_gpll0",&source_id);
 if((EFI_ERROR(source_lookup)||!source_id)&&clock->version>=0x10009&&clock->get_component_id){
  source_id=0;source_lookup=clock->get_component_id(clock,"gcc_gpll0",&source_id);
 }
 print("GPU provider: gcc_gpll0 lookup=%x id=%x\n",source_lookup,source_id);
 if(!EFI_ERROR(source_lookup)&&source_id){
  efi_status rate_status=clock->get_freq(clock,source_id,&source_hz);
  print("GPU provider: initial reported-Hz=%d status=%x\n",(uint64_t)source_hz,rate_status);
  /* GetFreq on a source requires its detected active configuration.
   * Actual Onyx ClockDxe initializes that metadata in EnableClock(source).
   * Do not require the metadata to exist before its initialization. */
  unsigned metadata_missing=rate_status==0x8000000000000013ULL&&source_hz==0;
  unsigned expected_rate=!EFI_ERROR(rate_status)&&source_hz>=599999000&&source_hz<=600001000;
  if(((source_id>>16)&255)==3&&(metadata_missing||expected_rate)){
   efi_status enable_status=clock->enable(clock,source_id);
   print("GPU provider: source initialization/enable status=%x; no frequency-set request\n",enable_status);
   if(!EFI_ERROR(enable_status)){
    efi_status c=clock->get_freq(clock,source_id,&source_hz);
    print("GPU provider: post-enable configured-Hz=%d status=%x; running state must pass at GPU leaf\n",(uint64_t)source_hz,c);
    /* ClockDxe's IsClockEnabled/IsClockOn do not support source IDs.
     * Require its configured rate here and actual running leaf below. */
    source_valid=!EFI_ERROR(c)&&source_hz>=599999000&&source_hz<=600001000;
   }
  }
 }
 const char *names[]={"gcc_gpu_gpll0_cph_clk_src","gcc_gpu_gpll0_clk_src"};
 uint64_t attempted_id=0;
 for(unsigned n=0;n<2;n++){
  struct onyx_gpu_parent_clock candidate={.version=1,.status=1};
  rc=clock->get_id(clock,names[n],&candidate.id);
  print("GPU parent: lookup %s status=%x id=%x\n",names[n],rc,candidate.id);
  if(EFI_ERROR(rc)||!candidate.id)continue;
  if(candidate.id==attempted_id){print("GPU parent: alias resolves to the same unusable clock; no duplicate enable\n");continue;}
  attempted_id=candidate.id;
  rc=clock->enable(clock,candidate.id);
  print("GPU parent: %s firmware enable status=%x\n",names[n],rc);
  result=candidate;
  if(EFI_ERROR(rc))continue;
  uint8_t enabled=0,on=0;uint32_t hz=0;
  efi_status a=clock->is_enabled(clock,candidate.id,&enabled),b=clock->is_on(clock,candidate.id,&on),c=clock->get_freq(clock,candidate.id,&hz);
  candidate.hz=hz;candidate.enabled=enabled;candidate.on=on;
  /* This loader's tiny formatter supports d/x/s, not u. Cast to the
   * formatter's 64-bit argument ABI so status values stay correctly aligned. */
  print("GPU parent: %s enabled=%d on=%d Hz=%d status=%x/%x/%x; vote retained\n",names[n],(uint64_t)enabled,(uint64_t)on,(uint64_t)hz,a,b,c);
  int rate_valid=!EFI_ERROR(c)&&hz>=599999000&&hz<=600001000;
  /* NOT_STARTED is the observed missing leaf-rate metadata. Derive the
   * rate only for this fixed undivided route, with a successfully enabled/configured
   * provider AND a separately verified running/enabled leaf. */
  if(!rate_valid&&c==0x8000000000000013ULL&&hz==0&&source_valid){
   candidate.hz=source_hz;rate_valid=1;
   print("GPU parent: undivided rate derived from validated firmware provider Hz=%d\n",(uint64_t)source_hz);
  }
  if(!EFI_ERROR(a)&&!EFI_ERROR(b)&&rate_valid&&enabled==1&&on==1){
   candidate.status=0;return candidate;
  }
  if(!EFI_ERROR(a)&&!EFI_ERROR(b)&&enabled==1&&on==0&&rate_valid&&source_valid){
   print("GPU parent: provider validated; attempt dedicated leaf activation on firmware CPU\n");
   if(!onyx_efi_gpu_gate()){
    candidate.on=1;candidate.status=ONYX_PARENT_READY;
    print("GPU parent: firmware-CPU hardware leaf verification passed\n");return candidate;
   }
   print("GPU parent: firmware-CPU leaf activation failed; no retry on either CPU\n");return candidate;
  }
  result=candidate;
 }
 if(result.status==ONYX_PARENT_PROVIDER_ONLY)return result;
 print("GPU parent: no alias supplied a running 600MHz clock; handoff remains invalid\n");
 return result;
}
