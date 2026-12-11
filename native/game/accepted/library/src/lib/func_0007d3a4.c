#include "game/panel_constructor.h"

void D_8017C584(Panel *panel, s32 index);
void *resource_free(void *buffer);
void func_000566f4(Panel *panel, u32 key);

void func_0007d3a4(u32 key)
{
    Panel *panel;

    if (func_0005526c(5) == 0) {
        panel = func_00051eb0(5, 0, D_8017C584, 0x98, 0xAA, 0xA8, 0xBA,
                              0x1C, 0x9E, 0x124, 0xC6);
    } else {
        panel = panel_find_by_id(5);
        resource_free(panel->content);
    }
    func_000566f4(panel, key);
}
