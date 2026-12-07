#include "game/scenario_19c760.h"
#include "game/character_record.h"

#include "game/character_display_records.h"

extern int func_00044130(int, int, int);
extern int func_00044238(int, int, int);
extern int func_00044358(int);
extern u8 func_0004440c(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
extern u16 func_001535A4(u8, u8, u8), func_00152FBC(u8, u8, u8), func_001532B0(u8, u8, u8);

extern u8 D_8018AA83[][16];

s32 func_001A215C(u8 group_index, u8 direction)
{
    s32 slot;
    u8 primary, secondary, action, member, position;
    u8 forward_position;
    u8 column;
    s32 action_type;
    s32 amount;
    s32 attacks;
    u8 leader_bonus;
    s32 total;
    total = 0;
    leader_bonus = D_80193BC0[D_801971F2[group_index].members[0]].record.secondary_class_id == 0x21;
    for (slot = 0; slot < 5; slot++) {
        member = D_801971F2[group_index].members[slot];
        position = D_801971F2[group_index].positions[slot];
        if (member) {
            if (member >= 100) {
                primary = secondary = 1;
            } else {
                primary = D_80193BC0[member].record.primary_class_id;
                secondary = D_80193BC0[member].record.secondary_class_id;
            }
            {
                forward_position = position;
                column = position;
                switch (direction) {
                case 0:
                    if (forward_position < 3)
                        position = 2;
                    else if (forward_position < 6)
                        position = 1;
                    else
                        position = 0;
                    break;
                case 1:
                    if (forward_position < 3)
                        position = 0;
                    else if (forward_position < 6)
                        position = 1;
                    else
                        position = 2;
                    break;
                case 2:
                    forward_position = (u8)(forward_position % 3U);
                    if (forward_position == 0)
                        position = 0;
                    else if (forward_position == 1)
                        position = 1;
                    else
                        position = 2;
                    break;
                case 3:
                    column = (u8)(column % 3U);
                    if (column == 0)
                        position = 2;
                    else if (column == 1)
                        position = 1;
                    else
                        position = 0;
                    break;
                }
            }
            action = func_00044130(primary, secondary, position);
            func_0004440c(
                &action, primary, secondary, action, D_80193BC0[member].record.element,
                D_80193BC0[member].record.equipment_slot_0, D_80193BC0[member].record.equipment_slot_1,
                D_80193BC0[member].record.equipment_slot_2, D_80193BC0[member].record.equipment_slot_3);
            action_type = (u8)func_00044358(action);
            if ((u32)(D_8018AA83[action][0] - 1) < 2) {
                switch (action_type) {
                case 3:
                    amount = func_001535A4(0, member, position);
                    break;
                case 4:
                case 5:
                    amount = func_00152FBC(0, member, position);
                    break;
                default:
                    amount = func_001532B0(0, member, position);
                    break;
                }
            } else
                amount = 0;
            attacks = slot != 0;
            attacks &= leader_bonus;
            attacks += (u8)func_00044238(primary, secondary, position);
            total += amount * attacks;
        }
    }
    return total;
}
