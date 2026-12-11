#include "common/bcopy.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_window_calls.h"
#include "game/character_record.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define FIELD(type, base, offset) (*(type *)((u8 *)(base) + (offset)))

extern u8 D_801939D4;
extern u8 D_801939D8;

void *resource_alloc(u32 size);
void *resource_free(void *allocation);
void *resource_load_decompressed(u32 key);
void func_000cc460(void);
void func_000BA2C0(s32 type, s32 mode);
u16 func_000bc0bc(void);
u16 func_000bbdac(u16 category);
void func_0009bc80(s32 first, s32 window, u8 page);
void func_0009b0f0(s32 first, s32 window, u8 page);
void func_000b8a94(void);
void func_000b4a50(s32 message, u8 mode);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b9234(s32 id);
u8 *func_000b8e70(s32 id);
void func_000b90e4(u8 *window, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 w, s32 h);
s32 func_000b246c(void);
void func_000b1f24(u8 first, u8 second);
s32 func_000bbd80(s32 entry);
s32 func_000bbd50(s32 entry);
void func_000c4a40(void *buffer, s32 mode);
void army_org_load_class_sprite(s32 resource_index, s32 grayscale);
void func_000b4700(s16 *x, s16 *y, s16 *w, s16 *h);
void func_000b904c(u8 *window, s16 x, s16 y, s16 w, s16 h,
                   s16 target_x, s16 target_y, s16 target_w, s16 target_h);
void func_000b9014(u8 *window, s32 x, s32 y, s32 w, s32 h);

static inline void show_class_message(CharacterRecord *record)
{
    army_org_play_sound_effect(7);
    army_org_load_class_sprite(record->primary_class_id, 0);
    func_000b4a50((record->primary_class_id - 81) | 0x1E0000, 1);
}

void func_000cc828(void)
{
    u8 *detail_flag;
    u8 previous_selection;
    s16 left, top, right, bottom;
    float closing_scale, opening_scale;
    s16 phase;
    s16 subphase;
    s32 check;
    s32 action;
    u16 message_id;
    s32 arriving = 0;
    u16 selected_entry;
    ArmyOrgListCursor *saved_cursor;
    ArmyOrgListCursor *cursor;
    u8 *window;
    u8 member;
    u8 old_category;
    u8 category_index;
    u8 new_category;
    CharacterRecord *record;

    phase = MENU_PHASE;
    cursor = (ArmyOrgListCursor *)(WORK + 0x1BDA);
    saved_cursor = (ArmyOrgListCursor *)(WORK + 0x1BE4);
    switch (phase) {
    case 0:
        FIELD(void *, WORK, 0x64) = resource_load_decompressed(0x01DCBFC2);
        FIELD(void *, WORK, 0x80) = resource_load_decompressed(0x01E39C4E);
        FIELD(void *, WORK, 0x1ED0) = resource_alloc(0x210U);
        func_000cc460();
        {
            u8 *menu = WORK;
            u8 *display;
            menu[0x14D] = 1;
            display = WORK;
            *(u16 *)(menu + 0x136) = 14;
            *(u16 *)(display + 0x130) = 14;
        }
        func_000BA2C0(0, 2);
        WORK[0x1DFF] = func_000bc0bc();
        WORK[0x9D] = 0U;
        WORK[0x1DED] = func_000bbdac(CATEGORY(WORK));
        {
            u8 *menu = WORK;
            u8 count = menu[0x1DED];
            ArmyOrgListCursor *list = (ArmyOrgListCursor *)(menu + 0x1BDA);

            list->position = 0;
            list->visible_count = 3;
            list->first_visible = 0;
            list->last_index = count - 1;

            *(u16 *)(menu + 0x5E8) = ((u16 *)(menu + 0x1BEE))[list->position];
            (*(u16 *)(menu + 0x122))++;
        }
        return;
    case 1:
        func_000c0a30(0U, 0x1E0, 0xA);
        {
            u8 *menu = WORK;
            *(float *)(menu + 0x5F0) = 80.0f;
            *(float *)(menu + 0x5F4) = -60.0f;
            menu[0x99] = 1;
        }
        func_000b93d4(0x400, 10, func_0009bc80, 16, 220, 28, 228, 24, 92, 160, 224);
        func_000b8a94();
        MENU_PHASE++;
        func_000b4a50(0x50023, 1U);
        func_000ae30c(10, 0, 0);
        return;
    case 2:
        FIELD(s32, WORK, 0x10AC) = 0x309;
        FIELD(s16, WORK, 0x10C4) = 1;
        func_000b876c(0xBC, 0xCC, 1);
        WORK[0x10A9] = 9;
        WORK[0x99] = 1;
        WORK[0x97] = 0;
        func_000c0a30(0U, 0x1E0, 0xA);
        MENU_PHASE++;

        /* fall through */
    case 3:
        old_category = WORK[0x9D];
        detail_flag = &D_801939D8;
        *detail_flag = 0;
        if (D_800E8700 & 0x200) {
            if (WORK[0x1DFF] >= 2) {
                army_org_play_sound_effect(2);
                category_index = WORK[0x9D];
                if (category_index == 0) {
                    category_index = WORK[0x1DFF];
                }
                WORK[0x9D] = category_index - 1;
            }
        } else if (D_800E8700 & 0x100) {
            if (WORK[0x1DFF] >= 2) {
                army_org_play_sound_effect(2);
                WORK[0x9D] = (WORK[0x9D] + 1) % (s32)WORK[0x1DFF];
            }
        } else {
            action = func_000c8d28(&cursor->position);
            switch (action) {
            case 3:
                army_org_play_sound_effect(0x10);
                *detail_flag = 1;
                func_000b4a50(ROW_INDEX(WORK, cursor->position) | 0x160000, 0U);
                break;
            case 2:
                army_org_play_sound_effect(1);
                func_000b9234(0x400);
                MENU_PHASE = 99;
                func_000ae30c(10, 0, 0);
                break;
            case 1:
                army_org_play_sound_effect(6);
                /* Copy the four cursor fields and the following saved position. */
                memcpy(cursor, saved_cursor, sizeof(*cursor) + sizeof(s16));
                {
                    u16 selection = (u16)cursor->position;

                    saved_cursor->visible_count = 1;
                    saved_cursor->first_visible = selection;
                }
                func_000b90e4(func_000b8e70(0x400), func_0009b0f0, 0x18, 0xA0, 0xA0, 0xE0);
                MENU_PHASE = 5;
                func_000ae30c(0xAU, 0U, 0U);
                break;
            default:
                if (func_000b246c() < 0) {
                    func_000b1f24(0U, 1U);
                }
                break;
            }
        }
        new_category = WORK[0x9D];
        if (old_category != new_category) {
            WORK[0x1DED] = func_000bbdac((WORK + new_category)[0x1E00]);
            {
                s32 limit = WORK[0x1DED] - 1;

                cursor->first_visible = 0;
                cursor->position = 0;
                cursor->last_index = limit;
            }
        }
        selected_entry = ROW_INDEX(WORK, cursor->position);
        previous_selection = WORK[0x5E9];
        FIELD(u16, WORK, 0x5E8) = selected_entry;
        if (selected_entry != previous_selection) {
            func_000c0a30(0U, 0x1E4, 0xA);
            return;
        }
        /* fall through to the unused phases */
    case 9 ... 98:
    default:
        return;
    case 4:
        arriving++;
        MENU_PHASE++;

        /* fall through */
    case 5:
        func_000c0a30(0U, 0x1F7, 9);
        func_000b876c(0, 0, 0);
        WORK[0x97] = 1;
        WORK[0x99] = 0;
        WORK[0x10A9] = 8;
        MENU_PHASE++;
        if (!arriving) {
            s32 reason;
            if ((u16)(func_000bbd80(WORK[0x5E9]) - 1) < 2) {
                reason = 39;
            } else if ((u16)func_000bbd50(WORK[0x5E9]) == 5) {
                reason = 39;
            } else {
                reason = 40;
            }
            if (WORK[0x9E] != 0) {
                WORK[0x9E] = 0U;
                func_000b4a50(reason | 0x50000, 1);
                return;
            }
        }
        break;
    case 6:
        member = WORK[0x18B];
        record = (CharacterRecord *)((u32)g_player_character_records + member * sizeof(CharacterRecord56));
        if (D_800E8100 & 0x1000) {
            if (member == 0xFF) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = member;
            func_000c4a40(WORK + 0x610, WORK[0x98] == 1);
            func_000ae30c(13, 1, 0);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            func_000b876c(0xBC, 0xCC, 1);
            func_000b90e4(func_000b8e70(0x400), func_0009bc80, 0x18, 0x5C, 0xA0, 0xE0);
            MENU_PHASE = 2;
            func_000ae30c(0xAU, 0U, 0U);
            return;
        }
        message_id = 0;
        if (D_800E8100 & 0x8000) {
            check = func_000c01dc(member, 0x1F7U, 9U);
            switch (check) {
            case -1:
                WORK[0x10A9] = 0;
                FIELD(s16, WORK, 0x10C4) = 0;
                army_org_play_sound_effect(6);
                func_000b9234(0x400);
                MENU_PHASE++;
                func_000ae30c(0x3E9U, 0U, 0U);
                break;
            case 3: {
                u8 kind = record->secondary_class_id;
                if ((u32)(kind - 36) < 3 || (u32)(kind - 42) < 14) {
                    message_id = 55;
                } else {
                    show_class_message(record);
                }
                break;
            }
            case 1:
                message_id = 53;
                break;
            case 5:
                message_id = 38;
                break;
            case 6:
            case 7:
                message_id = 109;
                break;
            case 2:
                message_id = 54;
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 9:
                if ((u32)(record->primary_class_id - 81) < 17) {
                    show_class_message(record);
                } else {
                    message_id = 55;
                }
                break;
            case 10:
            case 11: {
                s32 selected = *(u16 *)(WORK + 0x5E8);
                u32 index = (u16)selected;
                u8 alternate = g_class_records[index].related_class_id;
                message_id = 113;
                if ((u32)(selected - 36) < 3) {
                    break;
                }
                message_id = 112;
                if (index < 42) {
                    break;
                }
                if (!alternate || ((alternate != 0) & (alternate >= 42))) {
                    message_id = 113;
                }
                break;
            }
            case 12:
                message_id = 114;
                break;
            }
            if (message_id != 0) {
                func_000b4a50(message_id | 0x40000, 1);
                return;
            }
        } else {
            func_000b1f24(0U, 0U);
            return;
        }
        break;
    case 7:
        FIELD(u16, WORK, 0x5E8) = ROW_INDEX(WORK, saved_cursor->position);
        func_000b876c(0, 0, 0);
        FIELD(s32, WORK, 0x1BD4) = 0x14;
        MENU_PHASE = 3;
        return;
    case 8: {
        u8 *menu = WORK;

        subphase = FIELD(s16, menu, 0x124);
        switch (subphase) {
        case 0:
            closing_scale = FIELD(float, WORK, 0x24F8) * 0.95f;
            FIELD(float, WORK, 0x24F8) = closing_scale;
            if (closing_scale < 2.0f) {
                WORK[0x88] = 1;
                FIELD(u16, WORK, 0x130) = 0x40EU;
                FIELD(s32, WORK, 0x10AC) = 0x309;
                FIELD(s16, WORK, 0x10C4) = 1;
                func_000b4700(&left, &top, &right, &bottom);
                window = func_000b8e70(0);
                func_000b904c(window, FIELD(s16, window, 0xE), FIELD(s16, window, 0x12),
                             FIELD(s16, window, 0x16), FIELD(s16, window, 0x1A),
                             left, top, right, bottom);
                func_000b9014(window, left, top, right, bottom);
                func_000b876c(0xBC, 0xCC, 1);
                func_000b93d4(0x400, 10, func_0009b0f0, 16, 220, 28, 228, 24, 160, 160, 224);
                WORK[0x1DED] = func_000bbdac(CATEGORY(WORK));
                cursor->last_index = (s16) (WORK[0x1DED] - 1);
                FIELD(u16, WORK, 0x5E8) = ROW_INDEX(WORK, cursor->position);
                func_000c0a30(0U, 0x1F3, 9);
                FIELD(s16, WORK, 0x124)++;
                return;
            }
            break;
        case 1:
            opening_scale = FIELD(float, WORK, 0x24F8) * 1.19f;
            FIELD(float, WORK, 0x24F8) = opening_scale;
            if (opening_scale > 14.0f) {
                u8 *active;

                menu[0x609] = 0;
                active = WORK;
                FIELD(u16, menu, 0x130) &= 0xFBFF;
                *(s16 *)(active + 0x122) = 4;
                *(s32 *)(active + 0x10AC) = 0x309;
                *(s16 *)(active + 0x10C4) = 1;
                return;
            }
            break;
        }
        break;
    }
    case 99:
        FIELD(u16, WORK, 0x130) &= 0xFBFF;
        resource_free(FIELD(void *, WORK, 0x1ED0));
        resource_free(FIELD(void *, WORK, 0x80));
        resource_free(FIELD(void *, WORK, 0x64));
        func_000b4bb8();
        break;
    }
}
