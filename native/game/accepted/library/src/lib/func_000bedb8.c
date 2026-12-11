#include "game/army_org.h"
#include "game/character_equipment_preview.h"

extern const u8 D_801EF3B8[];
extern s32 g_player_goth;
extern struct {
    u8 pad[4];
    u16 state;
} *D_800C4BBC;

s32 func_000c37ec(s32 current_class, s32 new_class);
s32 func_000bec90(s32 member, s32 equipment);
s32 func_000bf228(s32 equipment);
s32 army_org_calc_class_change_equipment_cost(s32 member, s32 new_class);
s32 event_flag_test(s16 flag);

#define CLASS_CHANGE_ERROR(menu) ((menu)[0x5ED])

#define RESET_CLASS_CHANGE_ERROR(menu) do { CLASS_CHANGE_ERROR(menu) = 0; } while (0)

#define CHECK_CLASS_STAT(number, field, compare) {                          \
    if (!(u8)valid) {                                                       \
        goto finish;                                                        \
    }                                                                       \
    limit = requirements[number];                                           \
    if (limit != 0xFF) {                                                    \
        valid = (u32)entry->record.field compare (u32)limit ? valid : 0;    \
    }                                                                       \
}

s32 func_000bedb8(s32 member, s32 class_id)
{
    u8 new_class, mapped, current, primary, limit;
    u32 valid;
    s32 purchases, slot;
    u8 *requirements, *menu;
    CharacterRecord56 *entry;
    u32 member_index;

    valid = 1;
    member_index = (u8)member;
    menu = g_army_org_workspace;
    new_class = (u8)class_id;
    RESET_CLASS_CHANGE_ERROR(menu);
    entry = &g_player_character_records[member_index];
    current = entry->record.secondary_class_id;
    requirements = *(u8 **)(g_army_org_workspace + 0x80) + new_class * 8;
    primary = entry->record.primary_class_id;
    mapped = D_801EF3B8[primary];
    if (mapped && g_class_records[primary].related_class_id == current) {
        current = mapped;
    }
    if ((u8)valid && !(u8)func_000c37ec(current, new_class)) {
        CLASS_CHANGE_ERROR(g_army_org_workspace) = 1;
        valid = 0;
    }

    CHECK_CLASS_STAT(0, strength, >=);
    CHECK_CLASS_STAT(1, vitality, >=);
    CHECK_CLASS_STAT(2, intelligence, >=);
    CHECK_CLASS_STAT(3, mentality, >=);
    CHECK_CLASS_STAT(4, agility, >=);
    CHECK_CLASS_STAT(5, dexterity, >=);
    CHECK_CLASS_STAT(6, alignment, >=);
    CHECK_CLASS_STAT(7, alignment, <=);
    if (!(u8)valid) {
        goto finish;
    }

    purchases = 0;
    for (slot = 0; slot < 4; slot++) {
        if (current != new_class) {
            u16 equipment = g_army_org_default_equipment_getters[slot](new_class, new_class);
            if (equipment && !(u8)func_000bec90((u8)member, equipment)) {
                u16 stock = inventory_find_equipment_index(equipment);
                InventoryEntry *inventory;
                if (stock == EQUIPMENT_INVENTORY_NOT_FOUND) {
                    valid = 0;
                    continue;
                }
                inventory = &g_equipment_inventory[stock];
                if (inventory->equipped_count >= inventory->total_count) {
                    if ((u8)func_000bf228(equipment)) {
                        valid = 0;
                    } else {
                        purchases++;
                    }
                }
                if (!(u8)valid) {
                    CLASS_CHANGE_ERROR(g_army_org_workspace) = 3;
                }
            }
        }
    }

    if (((u8)valid != 0) & ((u8)purchases != 0)) {
        u8 *state = *(u8 **)D_800C4BBC->pad;
        if (state && *(u16 *)(state + 4) == 3) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 5;
            valid = 0;
        }
    }
    if (((u8)valid != 0) & ((u8)purchases != 0)) {
        if ((u32)g_player_goth < (u32)army_org_calc_class_change_equipment_cost((u8)member, new_class)) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 4;
            valid = 0;
        }
    }
    if ((u8)valid && (u8)(new_class - 0x22) < 2) {
        u32 allowed = valid & -(event_flag_test(3) != 0);
        u32 qualifies = entry->field_36 == 99;
        valid = allowed & -qualifies;
        if (!(u8)valid) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 2;
        }
    }
finish:
    return (u8)valid;
}

