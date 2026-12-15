/*
 * Reduce excess squads first, then let the player release excess members.
 * Rebuild the affected legion, squad and member lists after each removal.
 */
#include "game/army_org_action_menu.h"
#include "game/army_org_window_calls.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

#define WORK ARMY_ORG_ACTION_MENU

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
    ArmyOrgActionMenu *menu;
    u16 buttons;
    u16 next_page, next_mode;
    s32 message = 0;
    u16 reason, squad, legion, slot;
    u8 member, changed;
    ArmyOrgLegion *group;
    ArmyOrgSquad *row;
    ArmyOrgActionMenu *squad_workspace;
    s32 squad_index;

    switch (WORK->menu_phase) {
    case 0:
        army_org_get_roster_excess_counts(&squad_count, &member_count);
        if (squad_count) {
            ArmyOrgActionMenu *memory = WORK;
            s32 index, offset;
            index = memory->stack_index;
            offset = index * 0x5C;
            memory->menu_phase = 1;
            message = 0x46;
            *(s32 *)((u8 *)memory + offset + 0x1B08) = 0;
            memory->roster_page = 0;
        } else if (member_count) {
            ArmyOrgActionMenu *memory = WORK;
            s32 index, offset;
            index = memory->stack_index;
            offset = index * 0x5C;
            memory->menu_phase = 6;
            message = 0x47;
            *(s32 *)((u8 *)memory + offset + 0x1B08) = 1;
            memory->roster_page = 1;
            D_801939DC = member_count;
        }
        army_org_open_animated_window(0x16, 10, army_org_draw_roster_excess_counts, 24, 216, 32, 224, 24, 200, 112, 224);
        army_org_ensure_action_window();
        if (message) army_org_show_message(message | 0x40000);
        break;
    case 1: {
        ArmyOrgActionMenu *active;
        menu = WORK;
        menu->field_14D = 2;
        active = WORK;
        menu->field_136 = 12;
        active->selection_flags = 12;
        func_000BA2C0(0, 3);
        WORK->field_609 = 0;
        WORK->menu_phase++;
        break;
    }
    case 2:
        army_org_create_selection_panel();
        army_org_mark_squads_with_protected_leaders();
        WORK->menu_phase++;
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            if (WORK->selected_squad < 0x80) {
                D_801939D5 = WORK->selected_squad;
                func_000c4a40(WORK->preview, 2);
                army_org_push_menu_state(13, 1, 0);
                return;
            } else {
                army_org_play_sound_effect(7);
            }
        } else if (buttons & 0x8000) {
            if (WORK->selected_squad < 0x80 && !(ARMY_ORG_WORKSPACE->squads[WORK->selected_squad].flags & 0x80)) {
                WORK->menu_phase = 4;
                army_org_show_message(0x4002C);
            } else {
                army_org_play_sound_effect(7);
            }
        } else {
            army_org_update_default_selection();
        }
        break;
    case 4:
        if (!WORK->field_09B) {
            u16 squad, slot;
            u8 legion;
            ArmyOrgLegion *group;
            squad = WORK->selected_squad;
            if (((u8 *)WORK)[(u16)squad * sizeof(ArmyOrgSquad) + 0x117D] & 8) {
                legion = (u8)army_org_find_squad_legion((u8)squad);
                slot = WORK->legion_slot;
                if (!slot) {
                    army_org_disband_legion(legion);
                } else {
                    group = &ARMY_ORG_WORKSPACE->legions[legion];
                    army_org_detach_legion_squad(legion, slot);
                    group->field_0A = func_000bd26c(WORK->selected_legion);
                    group->field_0B = army_org_calc_legion_field_0b(WORK->selected_legion);
                }
                army_org_build_legion_list();
                army_org_build_independent_squad_list();
            }
            army_org_clear_squad_flags(0x80, 2);
            army_org_disband_squad(WORK->selected_squad);
            army_org_build_independent_squad_list();
            army_org_normalize_list_cursor((struct ListMenu *)((u8 *)WORK + 0x134));
            army_org_close_window_by_id(0);
            army_org_get_roster_excess_counts(&squad_count, &member_count);
            if (!squad_count) {
                if (!member_count) goto finish_release;
                WORK->menu_phase = 5;
            }
            next_page = 15;
            next_mode = 14;
            goto transition;
        } else {
            WORK->menu_phase = 3;
            next_page = 10;
            next_mode = 0;
            goto transition;
        }
    case 5:
        army_org_get_roster_excess_counts(&squad_count, &member_count);
        D_801939DC = member_count;
        {
            ArmyOrgActionMenu *memory = WORK;
            s32 *stack_index = &memory->stack_index;
            s32 index = *stack_index;
            s32 offset = index * 0x5C;
            *(s32 *)((u8 *)memory + offset + 0x1B08) = 1;
            memory->roster_page = 1;
        }
        WORK->menu_phase++;
        army_org_show_message(0x40047);
        break;
    case 6: {
        ArmyOrgActionMenu *active;
        menu = WORK;
        menu->field_14D = 1;
        active = WORK;
        menu->field_136 = 14;
        active->selection_flags = 14;
        func_000BA2C0(0, 2);
        WORK->field_609 = 0;
        func_000b3438();
        WORK->menu_phase++;
        break;
    }
    case 7:
        WORK->field_10AC = 777;
        WORK->field_10C4 = 1;
        WORK->field_10A9 = 7;
        army_org_update_selection_list_flags(0, 0xE9, 0);
        army_org_create_selection_panel();
        WORK->menu_phase++;
        break;
    case 8:
        if (D_800E8100 & 0x1000) {
            if ((s16)WORK->selected_member == ARMY_ORG_EMPTY_SLOT) {
                army_org_play_sound_effect(7);
                break;
            } else {
                D_801939D4 = (s16)WORK->selected_member;
                func_000c4a40(WORK->preview, 0);
                next_page = 13;
                next_mode = 1;
                goto transition;
            }
        } else {
            if ((u8)army_org_is_window_confirm_pressed(army_org_find_window(0))) {
                u8 selected;
                reason = 0;
                selected = (u8)(s16)WORK->selected_member;
                switch (army_org_check_member_selection(selected, 0xE9, 0)) {
                case -1:
                    army_org_clear_member_flags(0x80, 2);
                    army_org_play_sound_effect(6);
                    D_801939D4 = (s16)WORK->selected_member;
                    {
                        u16 *member_id = &WORK->selected_member;
                        func_000c6fe8((s16)*member_id);
                    }
                    army_org_expand_member_preview();
                    WORK->menu_phase++;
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
        WORK->menu_phase++;
        if ((u8)army_org_is_squad_leader((u8)(s16)WORK->selected_member)) {
            u8 code;
            u8 commander = army_org_is_legion_commander_squad((u8)army_org_find_member_squad((u8)(s16)WORK->selected_member));
            code = commander ? 0 : 0x6F;
            army_org_show_message_with_choice((s32)code | 0x4006E, 1);
        } else {
            army_org_show_message_with_choice(0x40030, 1);
        }
        break;
    case 10:
        if (!WORK->field_09B) {
            WORK->menu_phase++;
        } else {
            army_org_collapse_member_preview();
            army_org_update_selection_list_flags(0, 0xE9, 0);
            WORK->menu_phase = 8;
            army_org_push_menu_state(10, 0, 0);
        }
        break;
    case 11: {
        CharacterRecord *record;
        WORK->menu_phase++;
        record = &g_player_character_records[(u8)(s16)WORK->selected_member].record;
        if (record->primary_class_id >= 0x54) {
            army_org_load_class_sprite(record->primary_class_id, 0);
            army_org_show_message((record->primary_class_id - 0x50) | 0x1C0000);
        }
        break;
    }
    case 12:
        army_org_close_window_by_id(0);
        WORK->menu_phase++;
        army_org_push_menu_state(10, 0, 0);
        break;
    case 13:
        member = (u8)(s16)WORK->selected_member;
        legion = ARMY_ORG_EMPTY_SLOT;
        squad = ARMY_ORG_EMPTY_SLOT;
        if (ARMY_ORG_WORKSPACE->members[member].flags & 8) {
            changed = 0;
            squad = (u8)army_org_find_member_squad(member);
            {
                s32 initial_offset = (u16)squad * (s32)sizeof(ArmyOrgSquad);
                row = (ArmyOrgSquad *)((u8 *)WORK + (initial_offset + 0x117C));
                if (((u8 *)WORK + initial_offset)[0x117F] == WORK->formation_slot && (row->flags & 8)) {
                    changed = 1;
                    legion = (u8)army_org_find_squad_legion((u8)squad);
                    slot = WORK->legion_slot;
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
                if (((u8 *)squad_workspace + stride)[0x117D] & 8) {
                    changed++;
                    legion = (u8)army_org_find_squad_legion((u8)squad);
                }
                (((u8 *)WORK + stride) + WORK->formation_slot)[0x1180] = ARMY_ORG_EMPTY_SLOT;
                if (((u8 *)WORK + stride)[0x117F] == WORK->formation_slot) army_org_disband_squad(squad);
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
        army_org_normalize_list_cursor((struct ListMenu *)((u8 *)WORK + 0x134));
        func_000BA2C0(0, 2);
        if ((u8)army_org_get_roster_excess_counts(&squad_count, &member_count)) {
            WORK->menu_phase = 6;
        } else {
finish_release:
            WORK->menu_phase = 15;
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
        WORK->menu_phase = 99;
        break;
    case 99:
        WORK->field_120 = 1000;
        WORK->menu_phase = 0;
        break;
    }
}
