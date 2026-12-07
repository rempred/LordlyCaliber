#ifndef OB64_GAME_OVL14_SLOT_CALLBACKS_H
#define OB64_GAME_OVL14_SLOT_CALLBACKS_H

#include "game/boot_state_slot_callbacks.h"

typedef struct {
    BootStateSlotCallback update;
    BootStateSlotCallback draw;
    BootStateSlotCallback exit;
    unsigned short size;
} SceneFuncs;
extern SceneFuncs D_800E7A44;

#endif
