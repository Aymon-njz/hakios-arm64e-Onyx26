#include <stdint.h>
#include <stdarg.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define EFIAPI
#define EFI_ERROR(x) ((x)!=0)
typedef uint64_t efi_status;
typedef struct {uint32_t a;uint16_t b,c;uint8_t d[8];} efi_guid;
static void print(const char *f,...){(void)f;}
static void flush_log(void){}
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

static unsigned ids,enables,disables,fail_at,unknown_rate,rate_error,disabled[6];
static efi_status get_id(void *p,const char *name,uint64_t *id){(void)p;assert(strstr(name,"disp"));*id=++ids;return 0;}
static efi_status enable(void *p,uint64_t id){(void)p;assert(id==enables+1);enables++;return 0;}
static efi_status disable(void *p,uint64_t id){(void)p;disabled[disables++]=(unsigned)id;return 0;}
static efi_status on(void *p,uint64_t id,uint8_t *value){(void)p;*value=id!=fail_at;return 0;}
static efi_status freq(void *p,uint64_t id,uint32_t *hz){(void)p;(void)id;*hz=unknown_rate?0:19200000;return rate_error?1:0;}
static struct onyx_efi_clock clock_impl={.version=0x10009,.get_id=get_id,.enable=enable,.disable=(void *)disable,.is_on=on,.is_enabled=on,.get_freq=freq};
static efi_status locate(const efi_guid *g,void *unused,void **result){(void)unused;assert(g->a==0x241afae6&&g->b==0x885f&&g->c==0x4f6c);*result=&clock_impl;return 0;}
static struct {efi_status (*locate_protocol)(const efi_guid *,void *,void **);} bs={locate},*BS=&bs;

#include "onyx_panel_clock_efi.h"

int main(void){struct onyx_panel_clock_handoff h=onyx_firmware_panel_prepare();assert(h.ready&&enables==6&&disables==0&&h.controller==0xae94000);for(unsigned n=0;n<6;n++)assert(h.clock[n].id==n+1&&h.clock[n].hz==19200000&&h.clock[n].on&&h.clock[n].enabled);
ids=enables=disables=0;unknown_rate=1;h=onyx_firmware_panel_prepare();assert(h.ready&&enables==6);for(unsigned n=0;n<6;n++)assert(h.clock[n].hz==0&&h.clock[n].on&&h.clock[n].enabled);
ids=enables=disables=0;unknown_rate=0;rate_error=1;h=onyx_firmware_panel_prepare();assert(h.ready&&enables==6);for(unsigned n=0;n<6;n++)assert(h.clock[n].hz==0);
rate_error=unknown_rate=0;
ids=enables=disables=0;fail_at=4;h=onyx_firmware_panel_prepare();assert(!h.ready&&enables==3&&disables==0);puts("PASS retained running clocks with known, unknown or unavailable software rate; stopped gate refusal without disabling firmware clocks");}
