#include "game/scenario_19c760.h"
#include "game/scenario_item_views.h"

extern u8 D_8021B4D6, D_8021B45C, D_8021B4A8[], D_8021B4C0[], D_8021B4F0[];
extern s32 D_801F3658;
extern u8 D_801971F1[][25];
extern void memset_00023780(void *, int);

static __inline__ s32 slot_group(s32 slot)
{
    if (slot < 9)
        return D_8021B45C;
    if (slot < 18)
        return D_801F3658;
    return -1;
}

void func_001A1440(void)
{
    int slot;
    s32 selected_group;
    u8 selected_member, selected_size;
    u8 left, right;
    if (D_8021B4D6 < 9)
        selected_group = D_8021B45C;
    else if (D_8021B4D6 < 18)
        selected_group = D_801F3658;
    else
        selected_group = -1;
    slot = 0;
    left = 0;
    right = 0;
    selected_member = D_8021B4A8[D_8021B4D6];
    selected_size = D_8021B4C0[D_8021B4D6];
    for (; slot < 9; slot++) {
        if (slot != D_8021B4D6)
            left += D_8021B4C0[slot];
        if (slot + 9 != D_8021B4D6)
            right += D_8021B4C0[slot + 9];
    }
    memset_00023780(D_8021B4F0, 22);
    for (slot = 0; slot < 22; slot++) {
        u8 flags = 0;
        u8 crosses = 0;
        s32 group;
        s32 need_check;
        u8 member, size, status;
        if (slot < 18 && D_8021B4D6 < 18)
            crosses = slot / 9 != (u8)(D_8021B4D6 / 9);
        if (slot == D_8021B4D6)
            flags |= 16;

        group = slot_group(slot);
        member = D_8021B4A8[slot];
        size = D_8021B4C0[slot];
        if (((member != 0) & (member < 100)) && (g_player_character_records[member].status_flags & 2)) {
            if (crosses || D_8021B4D6 >= 18)
                flags |= 8;
        }
        if (selected_size == 1) {
            if (((selected_member >= 100) & (selected_group >= 0)) && (D_801971F1[selected_group][0] & 2)) {
                need_check = crosses | (slot >= 18);
                if (need_check && (u8)func_001A11F8(selected_group, group) != 1 && member < 100)
                    flags |= 32;
            } else if (((selected_member != 0) & (selected_member < 100)) &&
                       (g_player_character_records[selected_member].status_flags & 2)) {
                need_check = crosses | (slot >= 18);
                if (need_check)
                    flags |= 8;
            }
            if (!size) {
                if (slot < 9) {
                    if (left == 5)
                        flags |= 1;
                    else if ((u8)func_001A131C(slot, selected_size))
                        flags |= 4;
                } else if (slot < 18) {
                    if (right == 5)
                        flags |= 1;
                    else if ((u8)func_001A131C(slot, selected_size))
                        flags |= 4;
                }
            } else if (size == 1) {
                if (member >= 100 && (group >= 0 && (D_801971F1[group][0] & 2))) {
                    if (crosses) {
                        status = func_001A11F8(group, selected_group);
                        if (!status)
                            flags |= 32;
                        else if (status == 2) {
                            if (selected_member < 100)
                                flags |= 32;
                        }
                    } else if (slot >= 18 || D_8021B4D6 >= 18) {
                        if ((u8)func_001A11F8(group, selected_group) != 1 && selected_member < 100)
                            flags |= 32;
                    }
                }
            } else {
                if (D_8021B4D6 < 9) {
                    if (crosses) {
                        if (left >= 4)
                            flags |= 1;
                    } else if (left >= 5 || ((left >= 4) & (slot >= 18)))
                        flags |= 1;
                } else if (D_8021B4D6 < 18) {
                    if (crosses) {
                        if (right >= 4)
                            flags |= 1;
                    } else if (right >= 5 || ((right >= 4) & (slot >= 18)))
                        flags |= 1;
                }
                if ((u8)func_001A131C(D_8021B4D6, size))
                    flags |= 2;
            }
        } else if (!size) {
            if (slot < 9) {
                if (left >= 4)
                    flags |= 1;
                else if ((u8)func_001A131C(slot, selected_size))
                    flags |= 2;
            } else if (slot < 18) {
                if (right >= 4)
                    flags |= 1;
                else if ((u8)func_001A131C(slot, selected_size))
                    flags |= 2;
            }
        } else if (size == 1) {
            if ((slot < 9) & (left >= 5))
                flags |= 1;
            if (((unsigned)(slot - 9) < 9) & (right >= 5))
                flags |= 1;
            else {
                if (member >= 100 && (group >= 0 && (D_801971F1[group][0] & 2))) {
                    if (crosses) {
                        status = func_001A11F8(group, selected_group);
                        if (!status)
                            flags |= 32;
                        else if (status == 2) {
                            if (selected_member < 100)
                                flags |= 32;
                        } else if (status != 2 && (u8)func_001A131C(slot, selected_size))
                            flags |= 2;
                    } else if (slot >= 18 || D_8021B4D6 >= 18) {
                        if ((u8)func_001A11F8(group, selected_group) != size) {
                            if (selected_member < 100)
                                flags |= 32;
                        } else if ((u8)func_001A131C(slot, selected_size))
                            flags |= 2;
                    }
                }
                if ((u8)func_001A131C(slot, selected_size))
                    flags |= 2;
            }
        }
        if (flags) {
            if (flags & 1)
                flags = 0x36;
            else if (flags & 2)
                flags = 0x37;
            else if (flags & 4)
                flags = 0x38;
            else if (flags & 8)
                flags = 0x39;
            else if (flags & 16)
                flags = 0x3A;
            else if (flags & 32)
                flags = 0x3B;
        }
        D_8021B4F0[slot] = flags;
    }
}
