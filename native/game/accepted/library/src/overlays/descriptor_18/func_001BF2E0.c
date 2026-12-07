#include "overlays/descriptor_18_script_text.h"
#include "game/combat_draw_commands.h"

extern u8 D_8022A068[];
extern void *D_8022A090[];
extern void func_0004ef34(void *, s32, s32);
extern void func_000577a0(s32, s32);

void func_001BF2E0(Panel *panel, s32 index) {
    s16 y;
    u32 line;
    s32 slot;
    ScriptResource *resource;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A068);
    COMBAT_DRAW_PAIR(0xFA000000, ((u8 *)panel)[0x19]);
    y = panel->field30;
    for (line = 0; line < 2; line++) {
        func_0004ef34(D_8022A090[line], panel->field2C + 20, y);
        y += 20;
    }
    if (panel->field26 == 0) {
        resource = 0;
        for (slot = 0; slot < 4; slot++) {
            if (D_8022A4E0[slot].panel && D_8022A4E0[slot].selection_panel == panel) {
                resource = &D_8022A4E0[slot];
                break;
            }
        }
        func_000577a0(panel->field2C, panel->field30 + resource->selection * 20 + 4);
    }
}
