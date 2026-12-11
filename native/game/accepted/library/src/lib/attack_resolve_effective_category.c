typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;

s32 class_get_row_attack_id(s32, s32, s32);
int equipment_get_element(s32);
s32 equipment_find_weapon(s32, s32, s32, s32);
s32 equipment_find_spellbook(u16, u16, u16, u16);

u8 attack_resolve_effective_category(u8 *arg0, s32 arg1, s32 arg2, s32 arg3, u8 arg4, u16 arg5, u16 arg6, u16 arg7, u16 arg8) {
    u8 attack_byte;
    s32 item_id_u16;
    s32 sec_class_0;
    s32 sec_class_2;
    s32 sec_class_3;
    s32 sec_class_1;
    s32 equip3;
    s32 equip2;
    s32 equip1;
    s32 equip0;
    s32 prim_off_2;
    s32 prim_off_3;
    s32 attack_id;
    s32 prim_off_0;
    s32 prim_off_1;
    s32 matched_item;
    s32 attack_delta;
    s32 loaded_0;
    s32 loaded_1;
    s32 loaded_2;
    s32 loaded_3;
    s32 saved_arg1;
    s32 saved_arg2;
    u32 category;
    u32 final_category;
    u8 local_result;
    u8 element;

    local_result = 0;
    saved_arg2 = arg2;
    saved_arg1 = arg1;
    element = arg4;
    if (arg0 != 0) {
        *arg0 = arg3;
    }
    arg1 = (*(u8 *)((s8 *)((((arg3 & 0xFF) * 0x10) + 0x80190000)) + (-0x5580)));
    category = arg1;
    if ((category >= 2U) && (((category == 2) | (category == 5)) == 0)) {
        if (!(arg5 & 0xFFFF)) {
            prim_off_0 = (saved_arg1 & 0xFF) * 0x48;
            sec_class_0 = saved_arg2 & 0xFF;
            if ((*(u8 *)((s8 *)((prim_off_0 + 0x80180000)) + (0x7C59))) == sec_class_0) {
                loaded_0 = (*(u16 *)((s8 *)((prim_off_0 + 0x80180000)) + (0x7C42)));
            } else {
                loaded_0 = (*(u16 *)((s8 *)(((sec_class_0 * 0x48) + 0x80180000)) + (0x7C42)));
            }
            arg5 = loaded_0;
        }
        if ((arg6 & 0xFFFF) == 0) {
            prim_off_1 = (saved_arg1 & 0xFF) * 0x48;
            sec_class_1 = saved_arg2 & 0xFF;
            if ((*(u8 *)((s8 *)((prim_off_1 + 0x80180000)) + (0x7C59))) == sec_class_1) {
                loaded_1 = (*(u16 *)((s8 *)((prim_off_1 + 0x80180000)) + (0x7C44)));
            } else {
                loaded_1 = (*(u16 *)((s8 *)(((sec_class_1 * 0x48) + 0x80180000)) + (0x7C44)));
            }
            arg6 = loaded_1;
        }
        if ((arg7 & 0xFFFF) == 0) {
            prim_off_2 = (saved_arg1 & 0xFF) * 0x48;
            sec_class_2 = saved_arg2 & 0xFF;
            if ((*(u8 *)((s8 *)((prim_off_2 + 0x80180000)) + (0x7C59))) == sec_class_2) {
                loaded_2 = (*(u16 *)((s8 *)((prim_off_2 + 0x80180000)) + (0x7C46)));
            } else {
                loaded_2 = (*(u16 *)((s8 *)(((sec_class_2 * 0x48) + 0x80180000)) + (0x7C46)));
            }
            arg7 = loaded_2;
        }
        if ((arg8 & 0xFFFF) == 0) {
            prim_off_3 = (saved_arg1 & 0xFF) * 0x48;
            sec_class_3 = saved_arg2 & 0xFF;
            if ((*(u8 *)((s8 *)((prim_off_3 + 0x80180000)) + (0x7C59))) == sec_class_3) {
                loaded_3 = (*(u16 *)((s8 *)((prim_off_3 + 0x80180000)) + (0x7C48)));
            } else {
                loaded_3 = (*(u16 *)((s8 *)(((sec_class_3 * 0x48) + 0x80180000)) + (0x7C48)));
            }
            arg8 = loaded_3;
        }
        if ((arg5 & 0xFFFF) == 0xF3) {
            arg5 += element;
        }
        if ((arg6 & 0xFFFF) == 0xF3) {
            arg6 += element;
        }
        if ((arg7 & 0xFFFF) == 0xF3) {
            arg7 += element;
        }
        if ((arg8 & 0xFFFF) == 0xF3) {
            arg8 += element;
        }
        equip0 = arg5 & 0xFFFF;
        equip1 = arg6 & 0xFFFF;
        equip2 = arg7 & 0xFFFF;
        equip3 = arg8 & 0xFFFF;
        matched_item = equipment_find_spellbook(equip0, equip1, equip2, equip3);
        if ((matched_item & 0xFFFF) || (matched_item = equipment_find_weapon(equip0, equip1, equip2, equip3), attack_delta = arg3 - 0x2D, ((matched_item & 0xFFFF) != 0))) {
            local_result = equipment_get_element(matched_item & 0xFFFF);
            attack_delta = arg3 - 0x2D;
        }
        if ((((((u8) attack_delta < 2U) | ((attack_byte = (u8) arg3), (attack_byte == 0x2F))) != 0) || (attack_byte == 0x30)) && (((matched_item & 0xFFFF) == 0) || (((local_result == 0) | ((u8) local_result >= 8U)) != 0))) {
            arg3 = class_get_row_attack_id(saved_arg1 & 0xFF, saved_arg2 & 0xFF, 0);
            if (arg0 != 0) {
                *arg0 = arg3;
            }
            goto compute_category;
        }
        attack_id = arg3 & 0xFF;
        if (local_result == 7) {
            item_id_u16 = matched_item & 0xFFFF;
            if (item_id_u16 == 0xF9) {
                if (arg0 != 0) {
                    *arg0 = 0x63;
                }
                goto block_108;
            }
            if (item_id_u16 == 0xFA) {
                if (arg0 != 0) {
                    *arg0 = 0x64;
                }
                goto block_108;
            }
            if (item_id_u16 == 0xFB) {
                if (arg0 != 0) {
                    *arg0 = 0x65;
                }
                goto block_108;
            }
            if (item_id_u16 == 0xFC) {
                if (arg0 != 0) {
                    *arg0 = 0x66;
                }
                goto block_108;
            }
            return 3U;
        } else {
            switch (attack_id) {
            case 0x2D:
                if (arg0 != 0) {
                    *arg0 = (*(u8 *)((s8 *)((local_result + 0x80190000)) + (-0x4B94)));
                }
                return 3U;
            case 0x2F:
                if (arg0 != 0) {
                    *arg0 = (*(u8 *)((s8 *)((local_result + 0x80190000)) + (-0x4B84)));
                }
                return 3U;
            case 0x2E:
                if (arg0 != 0) {
                    *arg0 = (*(u8 *)((s8 *)((local_result + 0x80190000)) + (-0x4B8C)));
                }
                return 3U;
            case 0x30:
                if (arg0 != 0) {
                    *arg0 = (*(u8 *)((s8 *)((local_result + 0x80190000)) + (-0x4B7C)));
                }
                return 3U;
            case 0x33:
                if (arg0 != 0) {
                    *arg0 = 0x37;
                }
                return 3U;
            case 0x34:
                if (arg0 != 0) {
                    *arg0 = 0x57;
                }
                return 3U;
            case 0x35:
                if (arg0 != 0) {
                    *arg0 = 0x59;
                }
                return 3U;
            case 0x36:
                if (arg0 != 0) {
                    *arg0 = 0x5F;
                }
                return 3U;
            case 0x91:
                goto case_91;
            default:
                goto compute_category;
            }
block_108:
            return 3U;
case_91:
            if (arg0 != 0) {
                *arg0 = (*(u8 *)((s8 *)((local_result + 0x80190000)) + (-0x4B74)));
            }
            return 4U;
        }
    } else {
        return category;
    }

compute_category:
    final_category = arg3 & 0xFF;
    final_category = (*(u8 *)((s8 *)(((final_category * 0x10) + 0x80190000)) + (-0x5580)));
    return final_category;
}
