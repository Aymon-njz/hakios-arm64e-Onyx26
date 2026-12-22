/* Synchronized snapshot exception to the held GPU lease. Never release the
 * lease or poll USB/background firmware. Called only on the firmware CPU. */
static void onyx_gpu_snapshot_service(const struct kernel_live *live,uint64_t slide,uint64_t lease,int enabled)
{
 if(!enabled||!live||!lease||gpu_handoff.request!=lease||gpu_handoff.acknowledgement!=lease||gpu_handoff.request_pad[0]!=lease||scm_proxy.request!=scm_proxy.completed||scm_proxy.phase==4)return;
 struct kernel_live *mail=(struct kernel_live *)(uintptr_t)live;
 flush_dcache((uint64_t)(uintptr_t)&mail->journal_request,(uint64_t)(uintptr_t)&mail->journal_request+8);
 uint64_t req=mail->journal_request;
 if(req==mail->journal_ack)return;
 /* Explicit permit means kernel is waiting with no GPU job or SCM in
  * flight. Feed only at this serialized boundary, never in the held-lease
  * spin loop: storage time must not consume the next CP command budget. */
 wdt_pet();
 persist_kernel_progress(live,slide);
 wdt_pet();
 mail->journal_status=journal_snapshot_verified?1:2;
 mail->journal_ack=req;
 clean_dcache((uint64_t)(uintptr_t)&mail->journal_ack,(uint64_t)(uintptr_t)&mail->journal_ready+8);
}

/* Called only by the outer dispatch loop AFTER snapshot service returned. */
static void onyx_gpu_dispatch_resume(uint64_t lease)
{
 if(!lease||gpu_handoff.request!=lease||gpu_handoff.acknowledgement!=lease||
    gpu_handoff.request_pad[0]||scm_proxy.request!=scm_proxy.completed||scm_proxy.phase==4)return;
 uint64_t resume=gpu_handoff.request_pad[1];
 if(resume&&gpu_handoff.acknowledgement_pad[1]!=resume){
  gpu_handoff.acknowledgement_pad[1]=resume;
  __asm__ volatile("dmb oshst" ::: "memory");
 }
}
