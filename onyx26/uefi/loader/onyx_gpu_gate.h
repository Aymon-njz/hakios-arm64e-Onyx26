#ifndef ONYX_GPU_GATE_H
#define ONYX_GPU_GATE_H
#include <stdint.h>
#include "onyx_gpu_parent_clock.h"
/* Dedicated GPU CPH leaf only. Shared PLL/provider setup is external.
 * A completed provider vote and sole firmware-CPU ownership are required. */
struct onyx_gpu_gate_io {void *context;uint32_t (*read)(void *);void (*write)(void *,uint32_t);void (*delay)(void *,unsigned);};
static int onyx_gpu_gate_activate(struct onyx_gpu_gate_io *io)
{
 if(!io||!io->read||!io->write||!io->delay)return -1;
 uint32_t old=io->read(io->context);
 if(old==0xffffffffu)return -4;
 if(onyx_parent_leaf_running(old))return 0;
 io->write(io->context,old|1u);
 if(!(io->read(io->context)&1))return -2;
 for(unsigned n=0;n<200;n++){
  uint32_t value=io->read(io->context);
  if(onyx_parent_leaf_running(value))return 0;
  io->delay(io->context,10);
 }
 return -3;
}
#endif
