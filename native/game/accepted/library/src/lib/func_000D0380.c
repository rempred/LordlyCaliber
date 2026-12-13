#include "game/army_org_selection_list.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_inventory_menu.h"
#include "game/menu_cursor_stack.h"

void func_000BA2C0(s32 list_index, s32 selection);
void func_000b3438(void);
void army_org_show_message(s32 message);
u16 army_org_count_release_candidates(void);
void army_org_create_selection_panel(void);
void func_000c4a40(void *buffer, s32 mode);
u8 *army_org_find_window(s32 id);
s32 army_org_is_window_confirm_pressed(u8 *window);
int event_flag_test(s16 value);
void army_org_load_class_sprite(s32 resource, s32 grayscale);
void army_org_clear_member_flags(s32 clear, s32 set);
void army_org_expand_member_preview(void);
void army_org_update_default_selection(void);
s32 army_org_find_member_squad(s32 member);
void army_org_show_message_with_choice(s32 message, s32 mode);
void army_org_collapse_member_preview(void);
void army_org_close_window_by_id(s32 id);
s32 army_org_find_squad_legion(s32 squad);
void army_org_disband_legion(u16 legion);
void army_org_detach_legion_squad(u16 legion, u16 slot);
s32 func_000bd26c(s32 legion);
s32 army_org_calc_legion_field_0b(s32 legion);
void army_org_build_legion_list(void);
u16 army_org_build_independent_squad_list(void);
void army_org_disband_squad(u16 squad);
void army_org_rebuild_formation_draw_masks(s32 squad);
void army_org_refresh_squad(u16 squad);
void character_delete_record(u8 roster, u8 member);
void army_org_update_squad_item_capacity(s32 squad);
s32 army_org_get_squad_movement_type(s32 squad);
void army_org_compact_member_order(void);
u16 army_org_build_free_member_list(void);
struct ListMenu;
void army_org_normalize_list_cursor(struct ListMenu *menu);

extern u8 D_801939D4;

typedef struct {
    u8 bytes_0[155];
    u8 field_9b;
    u8 bytes_9c[4];
    u8 field_a0;
    u8 bytes_a1[129];
    s16 phase;
    u8 bytes_124[22];
    u16 field_13a;
    u8 bytes_13c[72];
    u16 field_184;
    u8 bytes_186[4];
    s16 field_18a;
    u8 bytes_18c[2];
    u16 field_18e;
    u8 bytes_190[8];
    u16 field_198;
    u16 field_19a;
} MenuFields;

static inline void show_message(s32 first, s32 second)
{
    army_org_show_message(first | second);
}

static inline s32 in_class_range(s32 primary)
{
    return (u32)(primary - 0x51) < 3;
}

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

#define WORK g_army_org_workspace
#define H(base, off) (*(u16 *)((base) + (off)))

void func_000D0380(void)
{
    u16 squad, legion, slot;
    s16 member;
    u8 changed;
    s32 squad_index;
    u8 *squad_workspace;
    ArmyOrgSquad *row;
    ArmyOrgLegion *group;
    u16 *buttons;
    s16 selected_member;
    s16 view_member;
    s16 phase;
    u8 *menu;
    s16 next_phase;
    u32 index;
    u8 *member_flags;
    u8 display_class;
    u8 character;
    u16 primary_class;
    CharacterRecord *record;

    menu = g_army_org_workspace;
    phase = ((MenuFields *)menu)->phase;
    switch (phase) {
    case 0:
        menu[0x14D] = 1;
        {
            u8 *display = WORK;
            *(s16 *)(menu + 0x136) = 0xE;
            *(s16 *)(display + 0x130) = 0xE;
        }
        func_000BA2C0(0, 2);
        func_000b3438();
        WORK[0x609] = 0;
        ((MenuFields *)WORK)->phase = (s16) ((u16) ((MenuFields *)WORK)->phase + 1);
        army_org_show_message(0x50019);
        return;
    case 1:
        *(s32 *)(WORK + 0x10AC) = 0x309;
        *(s16 *)(WORK + 0x10C4) = 1;
        WORK[0x10A9] = 7;
        army_org_count_release_candidates();
        army_org_update_list_selection(0, 0U, 2U);
        army_org_create_selection_panel();
        ((MenuFields *)WORK)->phase = (s16) ((u16) ((MenuFields *)WORK)->phase + 1);
        return;
    case 2:
        buttons = &D_800E8100;
        if (!(*buttons & 0x1000)) {
            goto check_selection;
        }
        view_member = ((MenuFields *)WORK)->field_18a;
        if (view_member == 0xFF) {
            goto reject_input;
        }
        D_801939D4 = (u8) view_member;
        func_000c4a40(g_army_org_workspace + 0x610, 0);
        army_org_push_menu_state(0xDU, 1U, 0U);
        return;
    check_selection:
        if (!(army_org_is_window_confirm_pressed(army_org_find_window(0)) & 0xFF)) {
            goto check_cancel;
        }
        WORK[0x609] = 0;
        character = WORK[0x18B];
        index = character & 0xFF;
        member_flags = g_army_org_workspace + ((index * 2) + 0x1872);
        if (index != 0xFF) {
            goto check_member;
        }
    reject_input:
        army_org_play_sound_effect(7);
        return;
    check_member:
        if (!(*member_flags & 0x80)) {
            goto accept_member;
        }
        primary_class = g_player_character_records[index].record.primary_class_id;
        if (in_class_range(primary_class)) {
            goto show_class;
        }
        if ((u8)primary_class != 0x54) {
            goto check_special_class;
        }
        if (event_flag_test(1) == 0) {
            goto show_class;
        }
    check_special_class:
        if (g_player_character_records[index].record.primary_class_id != 0xA3) {
            goto select_reason;
        }
    show_class:
        army_org_play_sound_effect(7);
        army_org_load_class_sprite((s32) g_player_character_records[character].record.primary_class_id, 0);
        show_message((g_player_character_records[character].record.primary_class_id - 0x51), 0x1C0000);
        return;
    select_reason:
        {
            s32 reason;
            if (*member_flags & 0x10) {
                reason = 0x3D;
            } else {
                reason = ((index >= 0x64U) | (index == 0)) ? 0x3F : 0x3E;
            }
            show_message(0x40000, reason);
            return;
        }
    accept_member:
        army_org_clear_member_flags(0x80, 2);
        army_org_play_sound_effect(6);
        {
            u8 *state = WORK;
            D_801939D4 = H(state, 0x18A);
            func_000c6fe8(H(state, 0x18A));
        }
        army_org_expand_member_preview();
        goto advance_menu;
    check_cancel:
        if (!(*buttons & 0x4000)) {
            goto update_input;
        }
        army_org_play_sound_effect(1);
        ((MenuFields *)WORK)->phase = 0x63;
        return;
    update_input:
        army_org_update_default_selection();
        return;
    case 3:
        ((MenuFields *)WORK)->phase = (s16) (phase + 1);
        if (army_org_is_squad_leader(WORK[0x18B]) & 0xFF) {
            goto leader_prompt;
        }
        goto member_prompt;
    leader_prompt:
        {
            u8 commander = army_org_is_legion_commander_squad((u8)army_org_find_member_squad(g_army_org_workspace[0x18B]));
            u8 code = commander ? 0 : 0x6F;
            army_org_show_message_with_choice(code | 0x4006E, 1);
            return;
        }
    member_prompt:
        army_org_show_message_with_choice(0x40030, 1);
        return;
    case 4:
        if (((MenuFields *)WORK)->field_9b != 0) {
            goto cancel_release;
        }
        ((MenuFields *)WORK)->phase = (s16) (phase + 1);
        ((MenuFields *)WORK)->field_a0 = (u8) (((MenuFields *)WORK)->field_a0 | 0x80);
        return;
    cancel_release:
        army_org_collapse_member_preview();
        army_org_count_release_candidates();
        ((MenuFields *)WORK)->phase = 2;
        army_org_push_menu_state(10, 0, 0);
        return;
    case 5:
        ((MenuFields *)WORK)->phase = (s16) (phase + 1);
        record = &g_player_character_records[((MenuFields *)WORK)->field_18a].record;
        display_class = record->primary_class_id;
        if (display_class < 0x54U) {
            goto done;
        }
        army_org_load_class_sprite((s32) display_class, 0);
        show_message((record->primary_class_id - 0x50), 0x1C0000);
        return;
    case 6:
        army_org_close_window_by_id(0);
    advance_menu:
        next_phase = (u16) ((MenuFields *)WORK)->phase + 1;
        ((MenuFields *)WORK)->phase = next_phase;
        army_org_push_menu_state(0xAU, 0U, 0U);
        return;
    case 7:
        if (army_org_find_window(0) != 0) {
            goto done;
        }
        selected_member = ((MenuFields *)WORK)->field_18a;
        if (selected_member >= 0x64) {
            goto done;
        }
        member = selected_member;
        legion = ARMY_ORG_EMPTY_SLOT;
        squad = ARMY_ORG_EMPTY_SLOT;
        if (ARMY_ORG_WORKSPACE->members[(u8)member].flags & 8) {
            squad = (u8)army_org_find_member_squad((u8)member);
            {
                s32 initial_offset = (u16)squad * (s32)sizeof(ArmyOrgSquad);
                row = (ArmyOrgSquad *)(WORK + (initial_offset + 0x117C));
                if ((WORK + initial_offset)[0x117F] == H(WORK, 0x19A) && (row->flags & 8)) {
                    u8 detached_legion = (u8)army_org_find_squad_legion((u8)squad);
                    slot = H(WORK, 0x198);
                    if (!slot) {
                        army_org_disband_legion(detached_legion);
                    } else {
                        ArmyOrgLegion *assignment = &ARMY_ORG_WORKSPACE->legions[detached_legion];
                        army_org_detach_legion_squad(detached_legion, slot);
                        assignment->field_0A = func_000bd26c(H(WORK, 0x18E));
                        assignment->field_0B = army_org_calc_legion_field_0b(H(WORK, 0x18E));
                    }
                    army_org_build_legion_list();
                    army_org_build_independent_squad_list();
                }
            }
            {
                s32 stride;
                squad_workspace = WORK;
                squad_index = (u16)squad;
                stride = (squad_index * (s32)(sizeof(ArmyOrgSquad) / sizeof(u16))) << 1;
                changed = 0;
                if ((squad_workspace + stride)[0x117D] & 8) {
                    changed = 1;
                    legion = (u8)army_org_find_squad_legion((u8)squad);
                }
                ((WORK + stride) + H(WORK, 0x19A))[0x1180] = ARMY_ORG_EMPTY_SLOT;
                if ((WORK + stride)[0x117F] == H(WORK, 0x19A)) {
                    army_org_disband_squad(squad);
                } else {
                    army_org_rebuild_formation_draw_masks(squad);
                    army_org_refresh_squad(squad);
                }
            }
            if (changed) {
                if (legion == ARMY_ORG_EMPTY_SLOT) {
                    goto removed_member;
                }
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
        ARMY_ORG_WORKSPACE->members[(u8)member].flags = 0;
        army_org_compact_member_order();
        army_org_build_free_member_list();
        army_org_normalize_list_cursor((struct ListMenu *)(g_army_org_workspace + 0x134));
        army_org_resolve_list_selections();
        {
            MenuFields *state = (MenuFields *)WORK;
            MenuFields *control;
            state->field_a0 &= 0x7F;
            control = (MenuFields *)WORK;
            state->field_184 = state->field_13a;
            control->phase = 1;
        }
        return;
    case 99:
        army_org_reset_menu_after_action();
    done:
        return;
    }
}
