#include "onyx_adsp_power_wire.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
 const uint64_t m0=0x88010000,m1=0x88020000;
 assert(onyx_adsp_power_allowed(0x42000201,0x82,1,m0,0,m0,m1));
 assert(onyx_adsp_power_allowed(0x42000201,0x82,36,m1,0,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000201,0x82,1,m1,0,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000201,0x82,13,m0,0,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000201,0x82,1,0x100000000ULL,0,m0,m1));
 assert(onyx_adsp_power_allowed(0x42000202,3,1,0x9a300000,0x4080000,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000202,3,1,0x9a300000,0x4081000,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000202,3,1,0x9ee00000,0x4080000,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000202,3,36,0x99d80000,0x80001,m0,m1));
 assert(onyx_adsp_power_allowed(0x42000202,3,36,0x99d80000,0x80000,m0,m1));
 assert(onyx_adsp_power_allowed(0x42000205,1,1,0,0,m0,m1));
 assert(onyx_adsp_power_allowed(0x42000206,1,36,0,0,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000205,1,1,1,0,m0,m1));
 assert(!onyx_adsp_power_allowed(0x42000210,1,1,0,0,m0,m1));
 puts("PASS isolated ADSP metadata, exact Onyx memory limits, GPU PAS exclusion and unknown-call rejection");
}
