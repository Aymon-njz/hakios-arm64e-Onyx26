/* Included after the reviewed ClockDxe protocol prefix. Retain only the
 * already-running firmware video path. Never reset or retune display clocks. */
#include "onyx_panel_clock.h"
static struct onyx_panel_clock_handoff
onyx_firmware_panel_prepare(void)
{
 static const efi_guid guid={0x241afae6,0x885f,0x4f6c,{0xa7,0xea,0xc2,0x8e,0xab,0x79,0xc3,0xe5}};
 static const char *const names[ONYX_PANEL_CLOCK_COUNT]={
  "gcc_disp_ahb_clk","disp_cc_mdss_ahb_clk","disp_cc_mdss_byte0_clk",
  "disp_cc_mdss_byte0_intf_clk","disp_cc_mdss_esc0_clk","disp_cc_mdss_pclk0_clk"};
 struct onyx_panel_clock_handoff handoff={.version=1,.count=ONYX_PANEL_CLOCK_COUNT,.controller=0x0ae94000};
 struct onyx_efi_clock *clock=NULL;unsigned retained=0;
 print("panel-bootstrap: before ClockDxe lookup\n");flush_log();
 efi_status rc=BS->locate_protocol(&guid,NULL,(void **)&clock);
 if(EFI_ERROR(rc)||!clock||(clock->version>>16)!=1||!clock->get_id||!clock->enable||
    !clock->is_on||!clock->is_enabled||!clock->get_freq)return handoff;
 for(unsigned n=0;n<ONYX_PANEL_CLOCK_COUNT;n++){
  uint8_t on=0,enabled=0;uint32_t hz=0;
  print("panel-bootstrap: clock %d %s before ID lookup\n",(uint64_t)n,names[n]);flush_log();
  rc=clock->get_id(clock,names[n],&handoff.clock[n].id);
  if(EFI_ERROR(rc)||!handoff.clock[n].id)goto fail;
  print("panel-bootstrap: clock %d ID=%x before state query\n",(uint64_t)n,handoff.clock[n].id);flush_log();
  if(EFI_ERROR(clock->is_on(clock,handoff.clock[n].id,&on))||!on)goto fail;
  /* Add our reference to a clock which firmware has already configured. */
  print("panel-bootstrap: clock %d before retain\n",(uint64_t)n);flush_log();
  rc=clock->enable(clock,handoff.clock[n].id);
  if(EFI_ERROR(rc))goto fail;
  retained++;
  print("panel-bootstrap: clock %d retained; before final state/rate query\n",(uint64_t)n);flush_log();
  efi_status on_rc=clock->is_on(clock,handoff.clock[n].id,&on);
  efi_status enabled_rc=clock->is_enabled(clock,handoff.clock[n].id,&enabled);
  efi_status rate_rc=clock->get_freq(clock,handoff.clock[n].id,&hz);
  print("panel: clock %d on=%d enabled=%d Hz=%d status=%x/%x/%x\n",
      (uint64_t)n,(uint64_t)on,(uint64_t)enabled,(uint64_t)hz,on_rc,enabled_rc,rate_rc);
  /* GetClockFreqHz explicitly reports zero when the driver's software rate
   * is unknown. That is not a stopped gate: IsClockOn and IsClockEnabled
   * are the authoritative state checks. Never infer or program a rate. */
  if(EFI_ERROR(on_rc)||EFI_ERROR(enabled_rc)||!on||!enabled)goto fail;
  if(EFI_ERROR(rate_rc))hz=0;
  handoff.clock[n].hz=hz;handoff.clock[n].on=on;handoff.clock[n].enabled=enabled;
  print("panel: retained %s id=%x hz=%d\n",names[n],handoff.clock[n].id,(uint64_t)hz);
 }
 handoff.ready=1;print("panel-bootstrap: handoff ready\n");flush_log();return handoff;
fail:
 /* Firmware may have left a running gate outside ClockDxe's reference
  * accounting. Never DisableClock here: dropping our apparent last reference
  * could blank that boot display. Keep any acquired references until reboot;
  * an incomplete handoff never authorizes XNU DSI access. */
 print("panel: clock handoff incomplete after %d retained clocks; no DSI access and no clock disable\n",(uint64_t)retained);
 return handoff;
}
