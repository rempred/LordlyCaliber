/*
 * Prepare a Pedra model slot and its image, color pattern and initial pose.
 * Use the Pedra timer for intensity and load shared model and name data
 * when opening the viewer.
 */
#include "game/scenario_177ed0.h"
#include "game/boot_command_stream.h"

extern u8 D_802195B0[];
extern u16 D_802199B8[];

void func_0017A170(u8 index, u8 initial) {
    ScenarioSlot177 *slot = &D_8021CA88[index];
    s32 unit = func_0017A488(D_8021CAD8);
    int y, x;
    u8 palette;
    slot->unit = unit;
    if (D_801F1060[unit] == 0) {
        slot->intensity = 160;
    } else {
        slot->intensity = (168 - D_801F1060[unit]) / 168.0f * 64.0 + 64.0;
    }
    if (initial) {
        slot->flags = 1;
        D_8021CADC[index] = boot_command_stream_dispatch(0x021BD618, 0, -3, unit);
        D_8021CAE4 = boot_command_stream_dispatch(0x021BD618, 0, -3, 7);
        {
            u32 *header = boot_command_stream_dispatch(0x021BB2EE, 0, -4, 0);
            u32 offset;
            /* The stream cursor is published before the first offset is read. */
            D_8021E334 = header;
            offset = *header;
            D_8021E334 = header + 1;
            D_80219EE4 = (u8 *)header + offset;
        }
    } else {
        slot->flags = 4;
        D_8021CADC[index] = boot_command_stream_dispatch(0x021BD618, 0, -3, unit);
    }
    palette = unit * 16;
    for (y = 0; y < 48; y++) {
        for (x = 0; x < 32; x++) {
            D_8021CAF0[index][y * 32 + x] =
                D_802199B8[palette + D_802195B0[(y % 32) * 32 + x]];
        }
    }
    slot->x = 0.0f;
    slot->y = 0.0f;
    slot->frame = 0;
    slot->depth = -4000.0f;
    slot->scale = 0.5f;
    slot->angle = 180.0f;
    slot->step = 2.0f;
}
