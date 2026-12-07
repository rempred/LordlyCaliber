#include "game/ovl09_menu.h"
#include "game/boot_state_slot_callbacks.h"

typedef struct {
    u16 flags;
    u8 flags2;
    u8 flags3;
    u8 field04[0x10];
    BootStateSlotCallback update;
    BootStateSlotCallback draw;
    BootStateSlotCallback exit;
    u16 size;
    u8 field22[2];
    s32 field24;
    u8 padding28[0x60];
    u8 parameters[3];
} SceneSettings;
extern SceneSettings D_800E7A30;
extern u8 D_800E7A33;

extern s16 D_800E91D0;
extern s32 *D_800E9230, *D_80214E60;
extern u8 D_800E9238, D_800E9236, D_800E9248;

void func_00155380(s32 slot)
{
    u8 *state;
    D_800E7A30.flags2 |= 8;
    D_800E7A33 |= 1;
    D_800E7A30.flags2 |= 1;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.update = func_0015550C;
    D_800E7A30.draw = func_00155CA4;
    D_800E7A30.size = 0x7C;
    D_800E7A30.field24 = 0;
    D_800E91D0 = slot;
    D_800E9230 = D_80214E60;
    D_800E9238 = D_800E7A30.parameters[0];
    D_800E9236 = D_800E7A30.parameters[1];
    D_800E9248 = D_800E7A30.parameters[2];
    state = ((u8 *)D_80213670);
    D_80213670->count = func_00155D14(*(MenuEntry **)(state + 0x60), state[0x66]);
    D_80213670->current = func_00155D58(D_80213670->entries, D_80213670->group);
    D_80213670->saved[0] = 0;
    D_80213670->saved[1] = 0;
    D_80213670->saved[2] = 0;
    D_80213670->saved[3] = 0;
    D_80213670->saved[4] = 0;
    D_80213670->previous = 255;
    D_80213670->last = D_80213670->current;
    D_80213670->parent = 0;
    D_80213670->step = 0;
    {
        MenuState *first_state = D_80213670;
        MenuState *last_state;
        first_state->reverse = 0;
        last_state = D_80213670;
        first_state->transition = 255;
        first_state->opacity = 0;
        last_state->panel = 0;
        last_state->phase = 0;
    }
}
