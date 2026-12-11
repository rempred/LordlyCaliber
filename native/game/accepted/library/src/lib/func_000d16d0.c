#include "game/army_org_window.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_sprite_preview.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define MEMBER(base) (*(s16 *)((base) + 0x18A))
#define SLOT(base) H(base, 0x1E20)
#define ENTRY(cursor) g_equipment_inventory[ROW_INDEX(WORK, (cursor)->position)]

extern u8 D_801939D4;
extern u8 D_801EF870[];
void func_000b4a70(s32 message);
void func_000c9708(s32 count, u8 *positions);
void func_000BA2C0(s32 type, s32 mode);
u16 func_000c0a30(u8 mode, u16 checks, u8 enabled);
void func_000b8a94(void);
void func_000b1f4c(s32 first, u8 second, u8 mode);
void func_000c4a40(void *buffer, s32 mode);
void func_000bc7e4(s32 clear, s32 set);
s32 func_000c01dc(u8 member, u16 mask, u8 mode);
u8 *func_000b8e70(s32 id);
void func_000b9234(s32 id);
void func_000b1f24(u8 first, u8 second);
void func_000b893c(void);
s32 func_000b93d4(u16 kind, u8 mode, ArmyOrgWindowCallback draw, s16 x, s16 y, s16 w, s16 h, s16 x2, s16 y2, s16 w2, s16 h2);
void func_0009c90c(s32 first, s32 window, u8 alternate);
void func_0009f1bc(s32 first, s32 window, u8 alternate);
void func_000d1564(u8 member);
void func_000b876c(s16 x, s16 y, s8 enabled);
s32 func_000c977c(u8 *positions, u16 *slot, u8 mode);
void func_000b8980(void);
void func_000b8d70(void);
u8 equipment_get_rank(s32 equipment);
u8 func_000431a8(s32 primary, s32 secondary);
u16 army_org_get_default_equipment_slot(s32 table, u8 member, u8 slot);
void func_000bb2f4(u8 *record, u16 slot, s32 item);

static inline s32 member_message(u8 member)
{
    switch (func_000c01dc(member, 0x1E3, 1)) {
    case -1:
        return 0;
    case 1:
        return 0x32;
    case 2:
        return 0x33;
    case 6:
    case 7:
        return 0x34;
    case 8:
        return -1;
    default:
        return 0x27;
    }
}

void func_000d16d0(void)
{
    u16 buttons, old_slot, action, item, saved_slot, equipped_id;
    u8 member, primary, changed;
    s32 secondary;
    s32 message;
    CharacterRecord *character;
    ArmyOrgListCursor *cursor;
    InventoryEntry *entry;
    s32 current_item;
    u16 default_item;

    switch (MENU_PHASE) {
    case 0:
        MENU_PHASE++;
        func_000b4a70(0x50016);
        break;
    case 1: {
        u8 *menu, *active;
        func_000c9708(4, D_801EF870);
        menu = WORK;
        menu[0x14D] = 1;
        active = WORK;
        SLOT(menu) = 0;
        H(menu, 0x136) = 14;
        H(active, 0x130) = 14;
        func_000BA2C0(0, 2);
        WORK[0x9C] = 1;
        MENU_PHASE++;
    }
        /* fall through */
    case 2:
        func_000c0a30(0, 0x1E3, 1);
        func_000b8a94();
        MENU_PHASE++;
        func_000ae30c(10, 0, 0);
        break;
    case 3: {
        u8 *menu = WORK;
        *(s32 *)(menu + 0x10AC) = 777;
        H(menu, 0x10C4) = 1;
        func_000b1f4c(0, 0, 2);
        MENU_PHASE++;
    }
        /* fall through */
    case 4:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            u8 *menu = WORK;
            if (MEMBER(menu) != ARMY_ORG_EMPTY_SLOT) {
                D_801939D4 = MEMBER(menu);
                func_000c4a40(menu + 0x610, menu[0x98] == 1);
                func_000ae30c(13, 1, 0);
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            func_000bc7e4(0x80, 2);
            MENU_PHASE = 99;
        } else if (buttons & 0x8000) {
            message = member_message(MEMBER(WORK));
            if (message == -1) {
                army_org_play_sound_effect(7);
            } else if (!message) {
                army_org_play_sound_effect(6);
                if (func_000b8e70(17)) {
                    func_000b9234(17);
                }
                SLOT(WORK) = 1;
                MENU_PHASE++;
            } else {
                func_000b4a70(message | 0x40000);
            }
        } else {
            func_000b1f24(0, 0);
        }
        break;
    case 5:
        func_000c6fe8(MEMBER(WORK));
        func_000b893c();
        func_000b93d4(0x400, 10, func_0009c90c, 24, 216, 32, 224, 24, 146, 178, 224);
        MENU_PHASE++;
        /* fall through */
    case 6:
refresh_member:
        func_000d1564((u8)MEMBER(WORK));
        WORK[0x99] = 1;
        {
            u8 *selection = WORK, *display;
            selection[0x9A] = 0;
            display = WORK;
            *(float *)(selection + 0x5F0) = 80.0f;
            display[0x10A9] = 9;
        }
        func_000b876c(282, 156, 1);
        MENU_PHASE++;
        func_000ae30c(10, 0, 0);
        break;
    case 7:
        old_slot = SLOT(WORK);
        action = func_000c977c(WORK + 0x1E08, &SLOT(WORK), 0);
        if (MEMBER(WORK) == ARMY_ORG_EMPTY_SLOT) {
            SLOT(WORK) = old_slot;
        }
        if (old_slot != SLOT(WORK)) {
            army_org_play_sound_effect(2);
            MENU_PHASE--;
            goto refresh_member;
        }
        member = (u8)MEMBER(WORK);
        switch (action) {
        case 3:
            if (member != ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(16);
                item = army_org_get_character_equipment(0, member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0, (u8)SLOT(WORK));
                func_000b4a70(item | 0x100000);
            } else {
                army_org_play_sound_effect(7);
            }
            break;
        case 2:
            func_000b8980();
            func_000b9234(0x400);
            {
                u8 *selection = WORK, *display;
                selection[0x99] = 0;
                display = WORK;
                *(float *)(selection + 0x5F0) = 0;
                display[0x10A9] = 0;
            }
            func_000b876c(0, 0, 0);
            func_000b8d70();
            MENU_PHASE = 3;
            func_000ae30c(17, 0, 0);
            break;
        case 1:
            message = member_message(member);
            if (message == -1) {
                army_org_play_sound_effect(7);
            } else if (message != 0) {
                func_000b4a70(message | 0x40000);
            } else {
                character = &g_player_character_records[member].record;
                primary = character->primary_class_id;
                secondary = character->secondary_class_id;
                if (army_org_get_character_equipment(0, member, (u8)SLOT(WORK))
                    && !((func_000431a8(primary, secondary) >> (SLOT(WORK) - 1)) & 1)) {
                    army_org_play_sound_effect(6);
                    H(WORK, 0x10C4) = 0;
                    WORK[0x9A] = 1;
                    func_000b876c(282, 132, 1);
                    WORK[0x1E22] = 1;
                    H(WORK, 0xA4) |= 0x10;
                    func_000b93d4(3, 10, func_0009f1bc, 288, 215, 296, 223, 188, 148, 296, 223);
                    MENU_PHASE++;
                    func_000ae30c(10, 0, 0);
                } else {
                    func_000b4a70(0x4000C);
                }
            }
            break;
        default: {
            u8 last_member;

            last_member = (u8)MEMBER(WORK);
            func_000b1f24(0, 1);
            if (last_member != MEMBER(WORK)) {
                MENU_PHASE = 6;
                SLOT(WORK) = 1;
                goto refresh_member;
            }
        }
            break;
        }
        break;
    case 8:
        cursor = (ArmyOrgListCursor *)(WORK + 0x1BDA);
        switch (func_000c8d28(&cursor->position)) {
        case 3:
            army_org_play_sound_effect(16);
            {
                s32 help_item;

                member = (u8)MEMBER(WORK);
                if (member == ARMY_ORG_EMPTY_SLOT || !army_org_get_character_equipment(0, member, (u8)SLOT(WORK))) {
                    help_item = 0;
                } else {
                    help_item = ENTRY(cursor).equipment_id;
                }
                func_000b4a70(help_item | 0x100000);
            }
            break;
        case 2:
            func_000b9234(3);
            func_000b876c(282, 156, 1);
            WORK[0x1E22] = 0;
            {
                u8 *active = WORK, *phase;
                active[0x9A] = 0;
                phase = WORK;
                H(active, 0xA4) &= ~0x10;
                H(phase, 0x10C4) = 1;
                (*(s16 *)(phase + 0x122))--;
            }
            func_000ae30c(10, 0, 0);
            break;
        case 1:
            WORK[0x60B] = 9;
            member = (u8)MEMBER(WORK);
            if (member == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                break;
            }
            character = &g_player_character_records[member].record;
            primary = character->primary_class_id;
            secondary = character->secondary_class_id;
            equipped_id = army_org_get_character_equipment(0, member, (u8)SLOT(WORK));
            default_item = army_org_get_default_equipment_slot(0, member, (u8)SLOT(WORK));
            item = ENTRY(cursor).equipment_id;
            current_item = equipped_id;
            if (!current_item) {
                func_000b4a70(0x4000C);
                break;
            }
            if (!equipment_get_rank(item)) {
                func_000b4a70(0x40062);
                break;
            }
            if ((func_000431a8(primary, secondary) >> (SLOT(WORK) - 1)) & 1) {
                func_000b4a70(0x4000C);
                break;
            }
            {
                s32 already_equipped;

                /* KMC barrier: preserves the equipped ID register across the slot checks. */
                do { already_equipped = current_item == item; } while (0);
                if (already_equipped) {
                    army_org_play_sound_effect(7);
                    break;
                }
            }
            entry = &ENTRY(cursor);
            changed = 0;
            if (default_item == entry->equipment_id || entry->equipped_count < entry->total_count) {
                u16 index;

                H(WORK, 0xA4) &= ~0x10;
                index = inventory_find_equipment_index(current_item);
                if (default_item != current_item) {
                    g_equipment_inventory[index].equipped_count--;
                }
                func_000bb2f4((u8 *)character, SLOT(WORK), entry->equipment_id != default_item ? entry->equipment_id : 0);
                if (entry->equipment_id != default_item) {
                    entry->equipped_count++;
                }
                army_org_play_sound_effect(0);
                changed = 1;
            } else {
                army_org_play_sound_effect(7);
            }
            if (changed) {
                func_000c6fe8((u8)MEMBER(WORK));
                func_000b9234(3);
                *(s32 *)(WORK + 0x10AC) = 777;
                H(WORK, 0x10C4) = 1;
                WORK[0x10A9] = 9;
                func_000b876c(282, 156, 1);
                WORK[0x1E22] = 0;
                WORK[0x9A] = 0;
                MENU_PHASE--;
                func_000ae30c(10, 0, 0);
            }
            break;
        default:
            saved_slot = SLOT(WORK);
            func_000c977c(WORK + 0x1E08, &SLOT(WORK), 1);
            if (saved_slot != SLOT(WORK)) {
                func_000d1564((u8)MEMBER(WORK));
                army_org_play_sound_effect(2);
            }
            break;
        }
        break;
    case 99:
        func_000b4bb8();
        break;
    }
}
