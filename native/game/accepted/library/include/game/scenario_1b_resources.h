#ifndef OB64_SCENARIO_1B_RESOURCES_H
#define OB64_SCENARIO_1B_RESOURCES_H
#include "common/types.h"

/* The six loads and the intervening buffers are populated in func_001B5D48. */
typedef struct {
    s32 address[5];
    u8 *buffer[2];
    s32 strip_address;
} ScenarioPanelResources;
extern ScenarioPanelResources D_8021C990_resources;

extern void *g_scenario_end_transform_portraits[2];
extern u16 *g_scenario_end_transform_palettes[2];
#endif
