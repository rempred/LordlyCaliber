#include "game/army_org.h"
#include "game/character_equipment.h"

typedef struct ClassChangeMenu {
    u8 reserved_000[0x18B];
    u8 member;
    u8 reserved_18C[0x5E8 - 0x18C];
    s16 selected_class;
    s16 list_cursor;
    u8 current_class;
    u8 reserved_5ED[0x60C - 0x5ED];
    s8 can_accept;
    u8 reserved_60D[0x1BF6 - 0x60D];
    s16 field_1BF6;
    u8 reserved_1BF8[2];
    s16 field_1BFA;
    u16 class_count;
    u16 equipment_slots[4];
    u8 reserved_1C06[0x1C0E - 0x1C06];
    u16 class_list[1];
} ClassChangeMenu;

#define CLASS_CHANGE_MENU ((ClassChangeMenu *)g_army_org_workspace)

s32 func_000bbd50(s32);
void army_org_build_class_change_list(void);
void army_org_count_class_change_availability(void);
void func_000c6e38(u16);
void func_000cf62c(s32);

/*
 * Rebuild class-change screen state for the current actor.
 * An invalid member index resets the result list, equipment preview slots, and UI state.
 * Otherwise, resolve the active class, rebuild class lists, locate the selected entry,
 * populate the four equipment slots, and update acceptance state.
 */
void func_000d0150(u8 keep_previous) {
    u8 member;
    u8 primary_class;
    u8 fallback_class;
    u8 mapped_class;
    u8 prev_class;
    u8 selected_class;
    s32 i;
    s32 status;

    member = CLASS_CHANGE_MENU->member;
    if (((member == 0) | (member >= 100)) != 0) {
        ClassChangeMenu *menu = CLASS_CHANGE_MENU;
        menu->current_class = 0;
        menu->selected_class = 0;
        CLASS_CHANGE_MENU->list_cursor = 0;
        CLASS_CHANGE_MENU->class_list[0] = 0;
        CLASS_CHANGE_MENU->class_count = 1;
        for (i = 3; i >= 0; i--) {
            CLASS_CHANGE_MENU->equipment_slots[i] = 0;
        }
        CLASS_CHANGE_MENU->can_accept = 0;
        CLASS_CHANGE_MENU->field_1BFA = 0;
        CLASS_CHANGE_MENU->field_1BF6 = 0;
        return;
    }

    prev_class = 0;
    if (keep_previous) {
        prev_class = *((u8 *)&CLASS_CHANGE_MENU->selected_class + 1);
    }

    primary_class = *(u8 *)(member * 0x38 + 0x80193BD1);
    mapped_class = *(u8 *)(primary_class + 0x801EF3B8);
    fallback_class = *(u8 *)(member * 0x38 + 0x80193BD2);

    if (mapped_class == 0) {
        selected_class = fallback_class;
    } else if (*(u8 *)(primary_class * 0x48 + 0x80187C59) == fallback_class) {
        selected_class = mapped_class;
    } else {
        selected_class = fallback_class;
    }

    {
        ClassChangeMenu *menu = CLASS_CHANGE_MENU;
        menu->current_class = selected_class;
        menu->selected_class = selected_class;
    }

    if (keep_previous) {
        selected_class = prev_class;
    }

    func_000cf62c(selected_class);
    func_000c6e38(member);
    army_org_build_class_change_list();
    army_org_count_class_change_availability();

    CLASS_CHANGE_MENU->list_cursor = 0;
    for (i = 0; i < CLASS_CHANGE_MENU->class_count; i++) {
        if (selected_class == (CLASS_CHANGE_MENU->class_list[i] & 0x7F)) {
            CLASS_CHANGE_MENU->list_cursor = i;
            break;
        }
    }

    for (i = 0; i < 4; i++) {
        u16 equip = army_org_get_character_equipment(0, member, (u8)(i + 1));
        u8 *workspace = g_army_org_workspace;
        s32 offset = i * 2;
        *(u16 *)((workspace + offset) + 0x1BFE) = equip;
    }

    status = func_000bbd50(*((u8 *)&CLASS_CHANGE_MENU->selected_class + 1));
    CLASS_CHANGE_MENU->can_accept = (((u32)((status - 1) & 0xFFFF) < 2U) | ((status & 0xFFFF) == 5));
    CLASS_CHANGE_MENU->selected_class = selected_class;
}
