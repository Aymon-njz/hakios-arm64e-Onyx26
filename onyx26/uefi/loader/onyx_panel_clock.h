#ifndef ONYX_PANEL_CLOCK_H
#define ONYX_PANEL_CLOCK_H
#include <stdint.h>
#define ONYX_PANEL_CLOCK_COUNT 6
struct onyx_panel_clock_entry {uint64_t id,hz,on,enabled;};
struct onyx_panel_clock_handoff {
 uint64_t version,ready,count,controller;
 struct onyx_panel_clock_entry clock[ONYX_PANEL_CLOCK_COUNT];
};
_Static_assert(sizeof(struct onyx_panel_clock_handoff)==224,"Onyx panel clock handoff");
#endif
