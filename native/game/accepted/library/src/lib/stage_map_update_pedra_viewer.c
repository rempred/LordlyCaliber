/*
 * Handle left and right input, entry and exit for the Pedra viewer.
 * Alternate two ScenarioSlot177 records to slide the previous and next
 * models through a 26-frame transition.
 */
#include "game/scenario_177ed0.h"
#include "game/boot_command_stream.h"

extern float sinf(float);
extern void func_0015DF10(u32);
extern u8 D_80219EDF, D_80219EE8, D_80219EE9, D_8021CAD9, D_8021CADA, D_8021CADB;
extern u8 D_8021CA80, D_8021CA81, D_8018F53C, D_80218D90, D_80218D91;
extern u16 *D_801F0CA0, *D_800C4BDC, *D_800C4C4C, *D_800C4C0C;
extern const double D_8021C9C0, D_8021C9C8, D_8021C9D0, D_8021C9D8, D_8021C9E0;

#define DEPTH_STEP(frame) ((D_8021C9C0 - (frame)) * D_8021C9C8 + D_8021C9D0)

void func_00178450(void) {
    u8 active, direction;
    s32 pass, start_frame;
    ScenarioSlot177 *slot;
    if (!D_80219EDF) {
        D_8021CADA = 0;
        D_8021CAD8 = D_8021CAD9 = D_8021CADB = D_80219EE8;
        D_8021CA81 = func_0017A428();
        if (!D_8021CA81) {
            D_80219EDF = 0;
            return;
        }
        func_0017A170(0, 1);
        D_8018F53C = 1;
        D_80219EDF++;
    }
    if (!D_80219EE4) {
        if (D_80219EE9 >= 2) {
            D_80219EDF = 0;
            D_80218D90 = 0;
            D_80218D91 = 0;
            D_8018F53C = 0;
            D_80219EE8 = D_8021CAD8;
            boot_command_stream_resource_node_dispatch(0x21BD618, 0, -17);
            boot_command_stream_resource_node_dispatch(0x21BB2EE, 0, -17);
            D_80219EE9 = 0;
        }
        return;
    }
    active = D_8021CADA;
    slot = &D_8021CA88[active];
    if ((*D_800C4BDC & (D_801F0CA0[0] | D_801F0CA0[1])) && !(slot->flags & 4)) {
        if (!(slot->flags & 2)) func_0015DF10(1);
        slot->flags |= 2;
    }
    if (!(slot->flags & 7) && D_8021CA81 >= 2) {
        if ((*D_800C4C4C & 0x200) || (*D_800C4C0C & 0x2020)) {
            D_8021CAD8 = D_8021CAD8 - 1 < 0 ? D_8021CA81 - 1 : D_8021CAD8 - 1;
            D_8021CA80 = 0;
            slot->flags |= 4;
            func_0017A170(active ^ 1, 0);
            func_0015DF10(0x2CF);
        } else if ((*D_800C4C4C & 0x100) || (*D_800C4C0C & 0x10)) {
            D_8021CAD8 = D_8021CAD8 + 1 > D_8021CA81 - 1 ? 0 : D_8021CAD8 + 1;
            D_8021CA80 = 1;
            slot->flags |= 4;
            func_0017A170(active ^ 1, 0);
            func_0015DF10(0x2CF);
        }
    }
    direction = D_8021CA80;
    start_frame = slot->frame;
    if (slot->flags & 4) {
        pass = 0;
    } else {
        pass = 1;
    }

    for (; pass < 2; pass++, direction ^= 1) {
        if (slot->flags & 2) {
            if (slot->frame == 0) {
                slot->depth = -4000.0f;
                slot->flags &= ~2;
                if (active == D_8021CADA) {
                    D_80219EE4 = 0;
                    return;
                }
            } else {
                if (slot->frame < 22) slot->depth -= DEPTH_STEP(slot->frame);
                else slot->depth = 0.0f;
                slot->frame--;
            }
        } else if (slot->flags & 1) {
            if (slot->frame == 26) {
                slot->depth = 0.0f;
                slot->flags &= ~1;
            } else {
                if (slot->frame < 22) slot->depth += DEPTH_STEP(slot->frame);
                else slot->depth = 0.0f;
                slot->frame++;
            }
        } else if (slot->flags & 4) {
            if (start_frame >= 4) {
                if (!direction) {
                    slot->x = sinf((((start_frame - 4) * 180 / 22) + 180) * D_8021C9D8) * 420.0f;
                } else {
                    slot->x = sinf(((start_frame - 4) * 180 / 22) * D_8021C9E0) * 420.0f;
                }
            }
            if (pass == 0) {
                if (slot->frame == 0) {
                    slot->depth = -4000.0f;
                    slot->x = 0.0f;
                    slot->flags &= ~4;
                } else {
                    if (slot->frame < 6) {
                        slot->depth = -40000.0f;
                        slot->x = 0.0f;
                    } else slot->depth -= DEPTH_STEP(slot->frame - 4);
                    slot->frame--;
                }
            } else if (slot->frame == 26) {
                slot->flags &= ~4;
                slot->depth = 0.0f;
                slot->x = 0.0f;
                D_8021CADA ^= 1;
                boot_command_stream_resource_node_dispatch(0x21BD618, 0, -20, func_0017A488(D_8021CADB));
                D_8021CADB = D_8021CAD8;
            } else {
                if (slot->frame == 13) D_8021CAD9 = D_8021CAD8;
                if (slot->frame < 22) {
                    slot->depth += DEPTH_STEP(slot->frame);
                } else {
                    slot->depth = 0.0f;
                    slot->x = 0.0f;
                }
                slot->frame++;
            }
        }
        slot = &D_8021CA88[active ^ 1];
    }
}
