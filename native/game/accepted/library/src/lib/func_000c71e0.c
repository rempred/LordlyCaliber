#include "game/army_org_window_calls.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, off) (*(u16 *)((base) + (off)))
#define S(base, off) (*(s16 *)((base) + (off)))
#define W(base, off) (*(s32 *)((base) + (off)))
#define PHASE S(WORK, 0x122)
#define SQUAD H(WORK, 0x18C)
#define MEMBER S(WORK, 0x18A)

extern u8 D_801939D4;
extern u8 D_801939D5;
extern s32 D_801939DC;
s32 army_org_get_roster_excess_counts(u8 *squads, u8 *members);
void army_org_draw_roster_excess_counts(s32 first, s32 window, u8 mode);
void army_org_ensure_action_window(void);
void army_org_show_message(s32 message);
void func_000BA2C0(s32 first, s32 second);
void army_org_create_selection_panel(void);
u16 army_org_mark_squads_with_protected_leaders(void);
void func_000c4a40(void *buffer, s32 mode);
s32 army_org_find_squad_legion(s32 squad);
void army_org_disband_legion(u16 legion);
void army_org_detach_legion_squad(u16 legion, u16 slot);
s32 func_000bd26c(s32 legion);
s32 army_org_calc_legion_field_0b(s32 legion);
void army_org_build_legion_list(void);
u16 army_org_build_independent_squad_list(void);
void army_org_clear_squad_flags(s32 clear, s32 set);
void army_org_disband_squad(u16 squad);
struct ListMenu;
void army_org_normalize_list_cursor(struct ListMenu *menu);
void army_org_close_window_by_id(s32 id);
void func_000b3438(void);
u8 *army_org_find_window(s32 id);
s32 army_org_is_window_confirm_pressed(u8 *window);
void army_org_clear_member_flags(s32 clear, s32 set);
void army_org_expand_member_preview(void);
void army_org_load_class_sprite(s32 resource, s32 grayscale);
void army_org_update_default_selection(void);
s32 army_org_find_member_squad(s32 member);
void army_org_show_message_with_choice(s32 message, s32 mode);
void army_org_collapse_member_preview(void);
void army_org_rebuild_formation_draw_masks(s32 squad);
void army_org_refresh_squad(u16 squad);
void character_delete_record(u8 roster, u8 member);
void army_org_update_squad_item_capacity(s32 squad);
s32 army_org_get_squad_movement_type(s32 squad);
void army_org_compact_member_order(void);
u16 army_org_build_free_member_list(void);
void army_org_pop_menu_state(void);

static inline void update_movement(u16 squad)
{
    u8 previous, current;
    ArmyOrgSquad *row;
    u16 legion;

    army_org_update_squad_item_capacity(squad);
    previous = army_org_get_squad_movement_type(squad);
    row = &ARMY_ORG_WORKSPACE->squads[squad];
    current = army_org_get_squad_movement_type(squad);
    row->field_1D = current;
    if (previous != current && (row->flags & 8)) {
        legion = (u8)army_org_find_squad_legion((u8)squad);
        ARMY_ORG_WORKSPACE->legions[legion].field_0A = func_000bd26c(legion);
    }
}

static inline void show_member_class(s32 selected)
{
    army_org_play_sound_effect(7);
    army_org_load_class_sprite(g_player_character_records[(u8)selected].record.primary_class_id, 0);
    army_org_show_message((g_player_character_records[(u8)selected].record.primary_class_id - 0x51) | 0x1C0000);
}

void func_000c71e0(void)
{
    u8 squad_count, member_count;
    u8 *menu;
    u16 buttons;
    u16 next_page, next_mode;
    s32 message = 0;
    u16 reason, squad, legion, slot;
    u8 member, changed;
    ArmyOrgLegion *group;
    ArmyOrgSquad *row;
    u8 *squad_workspace;
    s32 squad_index;

    switch (PHASE) {
    case 0:
        army_org_get_roster_excess_counts(&squad_count, &member_count);
        if (squad_count) {
            u8 *memory = WORK;
            s32 index, offset;
            index = W(memory, 0x1BD0);
            offset = index * 0x5C;
            S(memory, 0x122) = 1;
            message = 0x46;
            *(s32 *)(memory + offset + 0x1B08) = 0;
            W(memory, 0x78) = 0;
        } else if (member_count) {
            u8 *memory = WORK;
            s32 index, offset;
            index = W(memory, 0x1BD0);
            offset = index * 0x5C;
            S(memory, 0x122) = 6;
            message = 0x47;
            *(s32 *)(memory + offset + 0x1B08) = 1;
            W(memory, 0x78) = 1;
            D_801939DC = member_count;
        }
        army_org_open_animated_window(0x16, 10, army_org_draw_roster_excess_counts, 24, 216, 32, 224, 24, 200, 112, 224);
        army_org_ensure_action_window();
        if (message) army_org_show_message(message | 0x40000);
        break;
    case 1: {
        u8 *active;
        menu = WORK;
        menu[0x14D] = 2;
        active = WORK;
        H(menu, 0x136) = 12;
        H(active, 0x130) = 12;
        func_000BA2C0(0, 3);
        WORK[0x609] = 0;
        PHASE++;
        break;
    }
    case 2:
        army_org_create_selection_panel();
        army_org_mark_squads_with_protected_leaders();
        PHASE++;
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (SQUAD < 0x80) {
                D_801939D5 = SQUAD;
                func_000c4a40(WORK + 0x610, 2);
                army_org_push_menu_state(13, 1, 0);
                return;
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x8000) {
            if (SQUAD < 0x80 && !(ARMY_ORG_WORKSPACE->squads[SQUAD].flags & 0x80)) {
                PHASE = 4;
                army_org_show_message(0x4002C);
            } else {
                army_org_play_sound_effect(7);
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 4:
        if (!WORK[0x9B]) {
            u16 squad, slot;
            u8 legion;
            ArmyOrgLegion *group;
            squad = SQUAD;
            if (WORK[(u16)squad * sizeof(ArmyOrgSquad) + 0x117D] & 8) {
                legion = (u8)army_org_find_squad_legion((u8)squad);
                slot = H(WORK, 0x198);
                if (!slot) {
                    army_org_disband_legion(legion);
                } else {
                    group = &ARMY_ORG_WORKSPACE->legions[legion];
                    army_org_detach_legion_squad(legion, slot);
                    group->field_0A = func_000bd26c(H(WORK, 0x18E));
                    group->field_0B = army_org_calc_legion_field_0b(H(WORK, 0x18E));
                }
                army_org_build_legion_list();
                army_org_build_independent_squad_list();
            }
            army_org_clear_squad_flags(0x80, 2);
            army_org_disband_squad(SQUAD);
            army_org_build_independent_squad_list();
            army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
            army_org_close_window_by_id(0);
            army_org_get_roster_excess_counts(&squad_count, &member_count);
            if (!squad_count) {
                if (!member_count) goto finish_release;
                PHASE = 5;
            }
            next_page = 15;
            next_mode = 14;
            goto transition;
        } else {
            PHASE = 3;
            next_page = 10;
            next_mode = 0;
            goto transition;
        }
    case 5:
        army_org_get_roster_excess_counts(&squad_count, &member_count);
        D_801939DC = member_count;
        {
            u8 *memory = WORK;
            s32 index = W(memory, 0x1BD0);
            s32 offset = index * 0x5C;
            *(s32 *)(memory + offset + 0x1B08) = 1;
            W(memory, 0x78) = 1;
        }
        PHASE++;
        army_org_show_message(0x40047);
        break;
    case 6: {
        u8 *active;
        menu = WORK;
        menu[0x14D] = 1;
        active = WORK;
        H(menu, 0x136) = 14;
        H(active, 0x130) = 14;
        func_000BA2C0(0, 2);
        WORK[0x609] = 0;
        func_000b3438();
        PHASE++;
        break;
    }
    case 7:
        W(WORK, 0x10AC) = 777;
        H(WORK, 0x10C4) = 1;
        WORK[0x10A9] = 7;
        army_org_update_selection_list_flags(0, 0xE9, 0);
        army_org_create_selection_panel();
        PHASE++;
        break;
    case 8:
        if (D_800E8100 & 0x1000) {
            if (MEMBER == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                break;
            } else {
                D_801939D4 = MEMBER;
                func_000c4a40(WORK + 0x610, 0);
                next_page = 13;
                next_mode = 1;
                goto transition;
            }
        } else {
            if ((u8)army_org_is_window_confirm_pressed(army_org_find_window(0))) {
                u8 selected;
                reason = 0;
                selected = (u8)MEMBER;
                switch (army_org_check_member_selection(selected, 0xE9, 0)) {
                case -1:
                    army_org_clear_member_flags(0x80, 2);
                    army_org_play_sound_effect(6);
                    D_801939D4 = MEMBER;
                    func_000c6fe8(MEMBER);
                    army_org_expand_member_preview();
                    PHASE++;
                    army_org_push_menu_state(10, 0, 0);
                    break;
                case 1: reason = 0x3D; break;
                case 6:
                case 7: reason = 0x3F; break;
                case 4:
                    show_member_class(selected);
                    break;
                case 8: army_org_play_sound_effect(7); break;
                }
                if (reason) army_org_show_message(0x40000 | reason);
            } else {
                army_org_update_default_selection();
            }
        }
        break;
    case 9:
        PHASE++;
        if ((u8)army_org_is_squad_leader((u8)MEMBER)) {
            u8 code;
            u8 commander = army_org_is_legion_commander_squad((u8)army_org_find_member_squad((u8)MEMBER));
            code = commander ? 0 : 0x6F;
            army_org_show_message_with_choice((s32)code | 0x4006E, 1);
        } else {
            army_org_show_message_with_choice(0x40030, 1);
        }
        break;
    case 10:
        if (!WORK[0x9B]) {
            PHASE++;
        } else {
            army_org_collapse_member_preview();
            army_org_update_selection_list_flags(0, 0xE9, 0);
            PHASE = 8;
            army_org_push_menu_state(10, 0, 0);
        }
        break;
    case 11: {
        CharacterRecord *record;
        PHASE++;
        record = &g_player_character_records[(u8)MEMBER].record;
        if (record->primary_class_id >= 0x54) {
            army_org_load_class_sprite(record->primary_class_id, 0);
            army_org_show_message((record->primary_class_id - 0x50) | 0x1C0000);
        }
        break;
    }
    case 12:
        army_org_close_window_by_id(0);
        PHASE++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 13:
        member = (u8)MEMBER;
        legion = ARMY_ORG_EMPTY_SLOT;
        squad = ARMY_ORG_EMPTY_SLOT;
        if (ARMY_ORG_WORKSPACE->members[member].flags & 8) {
            changed = 0;
            squad = (u8)army_org_find_member_squad(member);
            {
                s32 initial_offset = (u16)squad * (s32)sizeof(ArmyOrgSquad);
                row = (ArmyOrgSquad *)(WORK + (initial_offset + 0x117C));
                if ((WORK + initial_offset)[0x117F] == H(WORK, 0x19A) && (row->flags & 8)) {
                    changed = 1;
                    legion = (u8)army_org_find_squad_legion((u8)squad);
                    slot = H(WORK, 0x198);
                    if (!slot) army_org_disband_legion(legion);
                    else army_org_detach_legion_squad(legion, slot);
                    army_org_build_legion_list();
                    army_org_build_independent_squad_list();
                }
            }
            {
                s32 stride;
                squad_workspace = WORK;
                squad_index = (u16)squad;
                stride = (squad_index * (s32)(sizeof(ArmyOrgSquad) / sizeof(u16))) << 1;
                if ((squad_workspace + stride)[0x117D] & 8) {
                    changed++;
                    legion = (u8)army_org_find_squad_legion((u8)squad);
                }
                ((WORK + stride) + H(WORK, 0x19A))[0x1180] = ARMY_ORG_EMPTY_SLOT;
                if ((WORK + stride)[0x117F] == H(WORK, 0x19A)) army_org_disband_squad(squad);
                else {
                    army_org_rebuild_formation_draw_masks(squad);
                    army_org_refresh_squad(squad);
                }
            }
            if (changed) {
                if (legion == ARMY_ORG_EMPTY_SLOT) goto removed_member;
                group = &ARMY_ORG_WORKSPACE->legions[legion];
                group->field_0A = func_000bd26c(legion);
                group->field_0B = army_org_calc_legion_field_0b(legion);
            }
        } else {
            ARMY_ORG_WORKSPACE->free_members--;
        }
removed_member:
        ARMY_ORG_WORKSPACE->member_count--;
        character_delete_record(0, member);
        if (squad != ARMY_ORG_EMPTY_SLOT) {
            update_movement(squad);
        }
        ARMY_ORG_WORKSPACE->members[member].flags = 0;
        army_org_compact_member_order();
        army_org_build_free_member_list();
        army_org_normalize_list_cursor((struct ListMenu *)(WORK + 0x134));
        func_000BA2C0(0, 2);
        if ((u8)army_org_get_roster_excess_counts(&squad_count, &member_count)) {
            PHASE = 6;
        } else {
finish_release:
            PHASE = 15;
        }
        next_page = 15;
        next_mode = 14;
transition:
        army_org_push_menu_state(next_page, next_mode, 0);
        break;
    case 14:
        if (!army_org_find_window(0)) army_org_pop_menu_state();
        break;
    case 15:
        PHASE = 99;
        break;
    case 99:
        H(WORK, 0x120) = 1000;
        PHASE = 0;
        break;
    }
}
