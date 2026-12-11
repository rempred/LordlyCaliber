#include "game/army_records.h"
#include "game/scenario_188b60.h"
#include "game/boot_command_stream.h"
#include "game/character_display_records.h"
#include "game/dialog134.h"
#include "game/unit_record_lookup.h"

extern u8 D_8021B59D, D_8021B59E, D_8021B5B8, D_8021B5B9, D_8021B580;
extern u8 D_8021B4E0, D_8021B4E1, D_80210219;
extern void *D_801ED5C0;
extern s32 D_801F3658, D_801F3618;
extern s32 D_8021B5A0, D_8021B5A4, D_8021B5A8, D_8021B5AC, D_8021B5B0, D_8021B5B4;
extern Panel *D_8021B588, *D_8021B58C, *D_8021B590;
extern s16 D_8021B5E6, D_8021B5E8, D_8021B5EC;
extern u8 D_8021B598[], D_8021B5C8[], D_801969BA[][11];
extern void func_0018D06C(void);
extern void func_0018D0E0(void);
extern void func_0018DB64(void);
extern void func_00052284(Panel *panel);
extern void func_0015DF10(u32 value);
extern u8 stage_legion_get_movement_type(u8 *record);

static __inline__ void show_slot_message(u8 message)
{
    D_8021B580 = message;
    D_8021B5B9 = 1;
    func_0015DF10(9);
}

static __inline__ void open_slot_panel(void)
{
    func_0018DB64();
    D_8021B4E0 = 1;
    D_8021B5A0 = 0;
    D_8021B5A8 = D_8021B59E;
    func_0015DF10(6);
}

void func_0018C4CC(void)
{
    /* Unreferenced local space below the saved registers in the retail frame. */
    u8 frame_padding[16];
    MapUnit *unit;
    s32 index, previous;
    s8 remaining;
    LegionRecord *record;
    if (!D_8021B59D || !D_801ED5C0) return;
    switch (D_8021B59D) {
    case 1:
        if (D_8021B5B8 + 10 >= 256) {
            D_8021B5B8 = 255;
            D_8021B59D = 2;
        } else {
            D_8021B5B8 += 10;
        }
        break;
    case 2:
        break;
    case 3:
        if (D_8021B5B8 - 24 < 0) {
            D_8021B5B8 = 0;
            D_8021B59D = 0;
            D_8021B5A0 = -100;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 4, -20, 2);
        } else {
            D_8021B5B8 -= 24;
        }
        return;
    }
    unit = g_map_unit_ptrs[D_801F3658];
    D_8021B5B4 = func_0012E968(unit);
    if (D_8021B5A8 == -1) D_8021B5AC = D_8021B598[D_8021B59E];
    func_0018D06C();
    if (D_8021B5A8 != -1) {
        D_8021B5B0 = D_8021B5C8[D_8021B5E6];
        func_0018D0E0();
    } else if (D_8021B5A4 != -1) {
        func_00052284(D_8021B58C);
        D_8021B5A4 = -1;
    }
    if (D_8021B4E0) {
        if (D_8021B4E0 >= 9) {
            if (!D_8021B590) {
                if (D_8021B4E1 == 1) {
                    func_0018CB54();
                    record = &g_legion_records[func_0012E968(unit)];
                    record->move_type = stage_legion_get_movement_type((u8 *)record);
                    D_8021B5A8 = -1;
                    D_8021B4E1 = 0;
                }
                D_8021B5EC = -1;
                D_8021B5E8 = 0; D_8021B5E6 = 0;
            }
            D_8021B4E0 = 0;
        } else {
            D_8021B4E0++;
        }
        D_8021B5A0 = 0;
        return;
    }
    if (!D_8021B5A0) return;
    if (D_8021B5B9) {
        if (func_00134830(D_8021B580, 0, 0, 0, 1, 120) != 2) {
            D_8021B5B9 = 0;
            D_8021B5A0 = 0;
        }
        return;
    }
    if (D_8021B5A0 > 0) {
        if (D_8021B59E == 0) {
            show_slot_message(0x44);
            return;
        }
        if (D_8021B5A8 == -1) {
            if (D_8021B5AC == 255) {
                remaining = 0;
                for (index = 0; index < 5; index++) {
                    if (D_801971F2[D_801969BA[D_8021B5B4][0]].members[index] >= 100) remaining++;
                }
                {
                    u8 *members = D_801969BA[D_8021B5B4];
                    for (index = 1; index < 5; index++) {
                        if (members[index] != 255) remaining--;
                    }
                }
                if (remaining <= 0) {
                    show_slot_message(0x43);
                    return;
                }
                if (D_8021B5AC == 255 && D_8021B5C8[0] == 255) {
                    show_slot_message(0x47);
                    return;
                }
            }
            if (D_8021B59E >= 3) {
                if (D_8021B598[D_8021B59E - 2] != 255) {
                    open_slot_panel();
                    return;
                } else {
                    show_slot_message(0x45);
                    return;
                }
            } else {
                open_slot_panel();
                return;
            }
        } else if (D_8021B5AC == 255 && D_8021B5E6 == D_8021B5EC) {
            D_8021B5A0 = 0;
            func_0015DF10(9);
            return;
        } else if (D_8021B5AC != 255 && D_8021B5E6 == D_8021B5EC && D_8021B59E < 3 &&
                   D_8021B598[D_8021B59E + 2] != 255) {
            show_slot_message(0x46);
            return;
        } else {
            {
                Panel **open_panel = &D_8021B590;
                func_00052284(*open_panel);
                *open_panel = 0;
            }
            D_8021B4E0 = 1;
            D_8021B4E1 = 1;
            func_0015DF10(0);
            return;
        }
    } else {
        if (D_8021B5A8 != -1) {
            {
                Panel **open_panel = &D_8021B590;
                func_00052284(*open_panel);
                *open_panel = 0;
            }
            D_8021B4E0 = 1;
            D_8021B4E1 = 0;
            D_8021B5A8 = -1;
            D_8021B5A0 = 0;
        } else {
            if (D_8021B588) func_00052284(D_8021B588);
            if (D_8021B5A4 != -1) func_00052284(D_8021B58C);
            D_80210219 = 0x11;
            D_8021B5A0 = 0;
            D_801F3618 = -1;
            D_8021B59D = 3;
            D_8021B5B8 -= 24;
        }
        func_0015DF10(1);
        return;
    }
}
