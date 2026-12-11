#include "common/bcopy.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window_calls.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define H(base, offset) (*(u16 *)((base) + (offset)))
#define SH(base, offset) (*(s16 *)((base) + (offset)))
#define WORD(base, offset) (*(s32 *)((base) + (offset)))
#define CURRENT_SLOT(base) H(base, 0x198)
#define SQUAD_SLOT(base, index) (((base) + (index))[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)])
#define SAVED_SLOT(base) H(base, 0x19E)
#define LEGION_INDEX(base) H(base, 0x18E)
#define PHASE(base) SH(base, 0x122)

#define PREVIEW_LEGION(menu) (((ArmyOrgWorkspace *)(menu))->legions[ARMY_ORG_ACTIVE_LEGION_LIMIT])

extern u8 D_801939D6, D_801939D5;
void func_000A0DAC(s32 unused, s32 window_address, u8 layer);
void func_000a118c(s32 unused, s32 window_address, u8 page);
void func_000a0560(s32 unused, s32 window_address, u8 page);
void func_000b4a70(s32 message);
void func_000BA2C0(s32 type, s32 mode);
u16 func_000c4380(void);
void func_000b8a94(void);
void func_000c4a40(void *object, s32 request);
void func_000b1f00(void);
s32 func_000ba8a8(s32 member);
void func_000b8bf0(void);
void func_000b876c(s16 x, s16 y, s8 enabled);
u8 func_000bea90(u8 squad);
u8 *func_000b8e70(s32 id);
void func_000b90e4(u8 *window, ArmyOrgWindowCallback pending, s32 left, s32 top, s32 right, s32 bottom);
void func_000c8c60(u16 legion);
s32 func_000b246c(void);
s32 func_000be820(u8 squad);
void func_000b4700(s16 *x, s16 *y, s16 *w, s16 *h);
void func_000b9234(s32 id);
void func_000b6eac(u8 *legion);
s32 func_000bd318(s32 legion);
s32 func_000bd26c(s32 legion);
void func_000b4bb8(void);

static inline u8 update_preview(u8 *legion, u8 *menu)
{
    u8 *preview, *slot;
    u8 squad, leader, invalid;
    preview = (u8 *)&PREVIEW_LEGION(menu);
    memcpy(legion, preview, sizeof(ArmyOrgLegion));
    slot = &preview[CURRENT_SLOT(WORK)];
    squad = SQUAD_SLOT(slot, 0);
    SQUAD_SLOT(slot, 0) = SQUAD_SLOT(preview, SAVED_SLOT(WORK));
    SQUAD_SLOT(preview, SAVED_SLOT(WORK)) = squad;
    leader = PREVIEW_LEGION(menu).squads[0];
    invalid = 0;
    if (leader != ARMY_ORG_EMPTY_SLOT && (u8)func_000be820(leader))
        goto check_columns;
    invalid = 1;
    goto store_missing;
check_columns:
    if (PREVIEW_LEGION(menu).squads[1] == ARMY_ORG_EMPTY_SLOT &&
        PREVIEW_LEGION(menu).squads[3] != ARMY_ORG_EMPTY_SLOT)
        goto add_missing;
    {
        u8 slot = PREVIEW_LEGION(menu).squads[2];
        if (slot == ARMY_ORG_EMPTY_SLOT && PREVIEW_LEGION(menu).squads[4] != slot)
            goto add_missing;
    }
    goto store_missing;
add_missing:
    invalid += 1;
store_missing:
    return invalid;
}

void func_000d98fc(void)
{
    u16 current_legion;
    s16 cancel_x, cancel_y, cancel_w, cancel_h;
    s16 finish_x, finish_y, finish_w, finish_h;
    s16 confirm_x, confirm_y, confirm_w, confirm_h;
    s16 inspected_squad;
    s16 phase;
    s32 legion_offset;
    s32 old_squad;
    u8 invalid;
    s32 changed;
    u16 cursor;
    u16 position;
    u16 target_slot;
    u16 next_menu;
    u16 next_page;
    u8 *preview_menu;
    u8 *window;
    u8 *status_menu;
    u8 *preview;
    u8 *preview_slot;
    u8 swap_squad;
    u8 leader;
    u8 displaced;
    u8 destination_squad;
    u8 source_squad;
    u8 legion_flags;
    u8 inspect_id;
    u8 selected_squad;
    u8 previous_mode;
    u8 middle_squad;
    u8 *highlight_row;
    u8 *legion_rows;
    u8 *legion;
    u8 *highlight;
    u8 *cancel_row;
    u8 *commit_row;
    u8 *legion_slot;

    phase = PHASE(WORK);
    switch (phase) {
    case 0:
        if (ARMY_ORG_WORKSPACE->legion_count == 0) {
            PHASE(WORK) = 99;
            func_000b4a70(0x4000A);
            return;
        }
        PHASE(WORK) = phase + 1;
        func_000b4a70(0x50015);
        return;
    case 1:
        SH(WORK, 0x136) = 8;
        func_000BA2C0(0, 4);
        {
            u8 *menu, *flags, *active;
            WORK[0x14D] = 0;
            menu = WORK;
            menu[0x609] = 3;
            flags = WORK;
            SH(menu, 0x130) = 8;
            flags[0x9C] = 1;
            active = WORK;
            SH(active, 0x19A) = 0;
            PHASE(active)++;
        }

    /* Fall through to refresh the list. */
    case 2:
        func_000c4380();
        func_000b8a94();
        WORK[0x9A] = 0;
        goto advance_phase;
    case 3:
        if (D_800E8100 & 0x1000) {
            D_801939D6 = (u8)LEGION_INDEX(WORK);
            func_000c4a40(WORK + 0x610, 4);
            func_000ae30c(13, 1, 0);
            return;
        }
        if (!(D_800E8100 & 0x8000)) {
            goto check_legion_cancel;
        }
        {
            u8 *menu = WORK;
            s32 index = LEGION_INDEX(menu);
            legion_flags = ((ArmyOrgWorkspace *)menu)->legions[index].flags;
        }
        if (legion_flags & ARMY_ORG_FLAG_LOCKED) {
            goto locked_legion;
        }
        if (legion_flags & 0x80) {
            goto reject_selection;
        }
        army_org_play_sound_effect(6);
        PHASE(WORK)++;
        if (WORK[0x9E] == 0) {
            return;
        }
        WORK[0x9E] = 0;
        func_000b4a70(0x50009);
        return;
    check_legion_cancel:
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(WORK) = 99;
            return;
        }
        func_000b1f00();
        return;
    case 4: {
        u8 *menu;
        source_squad = func_000ba8a8(1);
        menu = WORK;
        highlight_row = menu + source_squad * sizeof(ArmyOrgSquad);
    }
        highlight_row[0x117D] |= 0x80;
        {
            u8 *menu = WORK;
            u16 old_mode = menu[0x14D];
            u16 position = H(menu, 0x13A);
            menu[0x14D] = 2;
            H(menu, 0x140) = old_mode;
            H(menu, 0x13C) = position;
        }
        func_000b8bf0();
        func_000b876c(0x20, 0xB4, 1);
        PHASE(WORK)++;
    /* Fall through to handle the current input. */
    case 5:
        if (!(D_800E8100 & 0x1000)) {
            goto check_squad_accept;
        }
        {
            u8 *menu = WORK;
            int index = LEGION_INDEX(menu);
            u8 *legion = menu + index * sizeof(ArmyOrgLegion);
            int selected = CURRENT_SLOT(menu);
            inspect_id = (legion + selected)[0x10D6];
        }
        if (inspect_id >= 0x80) {
            goto reject_selection;
        }
        inspected_squad = inspect_id;
        SH(WORK, 0x18C) = inspected_squad;
        D_801939D5 = (u8)inspected_squad;
        func_000c4a40(WORK + 0x610, 2);
        next_menu = 13;
        next_page = 1;
        goto change_menu;
    check_squad_accept:
        if (!(D_800E8100 & 0x8000)) {
            goto check_squad_cancel;
        }
        cursor = CURRENT_SLOT(WORK);
        legion_rows = WORK + (LEGION_INDEX(WORK) * sizeof(ArmyOrgLegion));
        if ((legion_rows + cursor)[0x10D6] != ARMY_ORG_EMPTY_SLOT) {
            goto check_legion_flags;
        }
    reject_selection:
        army_org_play_sound_effect(7);
        return;
    check_legion_flags:
        if (!(legion_rows[0x10D5] & ARMY_ORG_FLAG_LOCKED)) {
            goto check_leader;
        }
    locked_legion:
        func_000b4a70(0x4005E);
        return;
    check_leader:
        if (cursor != 0) {
            goto select_squad;
        }
        if (!func_000bea90(legion_rows[0x10D6])) {
            goto select_squad;
        }
        func_000b4a70(0x40049);
        return;
    select_squad:
        army_org_play_sound_effect(6);
        {
            u8 *menu = WORK;
            current_legion = LEGION_INDEX(menu);
            legion = menu + (current_legion * sizeof(ArmyOrgLegion) + 0x10D4);
            position = CURRENT_SLOT(menu);
            SAVED_SLOT(menu) = position;
            selected_squad = SQUAD_SLOT(legion, position);
        }
        if (selected_squad == ARMY_ORG_EMPTY_SLOT) {
            goto open_window;
        }
        highlight = WORK + (selected_squad * sizeof(ArmyOrgSquad));
        highlight[0x117D] |= 0x80;
    open_window:
        window = func_000b8e70(0);
        func_000b90e4(window, func_000A0DAC, 0x18, SH(window, 0x12), 0x9A, (s16)(WORD(window, 0x10) + 0x30));
        func_000b93d4(2U, 0xAU, func_000a118c, 0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
        func_000b876c(0, 0, 0);
        WORK[0xA2] = 1;
        WORK[0x9A] = 1;
    advance_phase:
        PHASE(WORK)++;
        return;
    check_squad_cancel:
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            {
                s32 picked = func_000ba8a8(1);
                u8 *menu = WORK;
                u8 *squad = menu + (u8)picked * sizeof(ArmyOrgSquad);
                squad[0x117D] &= 0x7F;
            }
            {
                u8 *menu = WORK;
                previous_mode = menu[0x14D];
                WORK[0x14D] = 0;
                SH(menu, 0x140) = previous_mode;
            }
            func_000b8bf0();
            func_000b876c(0, 0, 0);
            goto return_to_list;
        }
        func_000c8c60(LEGION_INDEX(WORK));
        if (func_000b246c() >= 0) {
            return;
        }
        WORK[0x14D] = 0;
        func_000b1f4c(0, 0U, 1U);
        WORK[0x14D] = 2U;
        return;
    case 6:
        changed = 0;
        current_legion = LEGION_INDEX(WORK);
        legion_offset = current_legion * sizeof(ArmyOrgLegion);
        legion = (u8 *)&ARMY_ORG_WORKSPACE->legions[current_legion];
        if (!(D_800E8100 & 0x8000)) {
            goto check_swap_cancel;
        }
        target_slot = CURRENT_SLOT(WORK);
        if (SAVED_SLOT(WORK) == target_slot) {
            army_org_play_sound_effect(7);
            goto refresh_preview;
        }
        if (target_slot != 0) {
            goto preview_swap;
        }
        if (!func_000bea90((WORK + legion_offset)[0x10D6])) {
            goto preview_swap;
        }
        func_000b4a70(0x40049);
        goto refresh_preview;
    preview_swap:
        preview_menu = WORK;
        preview = (u8 *)&PREVIEW_LEGION(preview_menu);
        source_squad = SQUAD_SLOT(legion, SAVED_SLOT(preview_menu));
        memcpy(legion, preview, sizeof(ArmyOrgLegion));
        preview_slot = &preview[CURRENT_SLOT(WORK)];
        swap_squad = SQUAD_SLOT(preview_slot, 0);
        SQUAD_SLOT(preview_slot, 0) = SQUAD_SLOT(preview, SAVED_SLOT(WORK));
        SQUAD_SLOT(preview, SAVED_SLOT(WORK)) = swap_squad;
        leader = PREVIEW_LEGION(preview_menu).squads[0];
        if (leader == ARMY_ORG_EMPTY_SLOT) {
            func_000b4a70(0x40043);
            goto refresh_preview;
        }
        if (!((u8)func_000be820(leader))) {
            func_000b4a70(0x4003A);
            goto refresh_preview;
        }
        if (PREVIEW_LEGION(preview_menu).squads[1] != ARMY_ORG_EMPTY_SLOT) {
            goto check_right_column;
        }
        if (PREVIEW_LEGION(preview_menu).squads[3] != ARMY_ORG_EMPTY_SLOT) {
            goto invalid_formation;
        }
    check_right_column:
        middle_squad = PREVIEW_LEGION(preview_menu).squads[2];
        if (middle_squad != ARMY_ORG_EMPTY_SLOT) {
            goto check_capacity;
        }
        if (PREVIEW_LEGION(preview_menu).squads[4] == middle_squad) {
            goto check_capacity;
        }
    invalid_formation:
        func_000b4a70(0x40008);
        goto refresh_preview;
    check_capacity:
        if ((army_org_count_squad_soldier_slots(preview[2]) + 1) < (s32)((ArmyOrgLegion *)legion)->count) {
            PHASE(WORK)++;
            func_000b4a70(0x4001B);
            goto refresh_preview;
        }
        {
            u8 *menu;
            u8 *squad;
            s32 member = source_squad;
            if (member == ARMY_ORG_EMPTY_SLOT)
                goto apply_swap;
            menu = WORK;
            squad = menu + member * sizeof(ArmyOrgSquad);
            squad[0x117D] &= 0x7F;
        }
    apply_swap:
        if (CURRENT_SLOT(WORK) == SAVED_SLOT(WORK)) {
            goto refresh_preview;
        }
        army_org_play_sound_effect(0);
        legion_slot = legion + CURRENT_SLOT(WORK);
        displaced = SQUAD_SLOT(legion_slot, 0);
        SQUAD_SLOT(legion_slot, 0) = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
        SQUAD_SLOT(legion, SAVED_SLOT(WORK)) = displaced;
        changed++;
        ((ArmyOrgLegion *)legion)->capacity =
            (s8)(army_org_count_squad_soldier_slots(((ArmyOrgLegion *)legion)->squads[0]) + 1);
        func_000b876c(0x20, 0xB4, 1);
        WORK[0x9A] = 0;
        PHASE(WORK)--;
        goto refresh_preview;
    check_swap_cancel:
        if (!(D_800E8100 & 0x4000)) {
            goto move_swap_cursor;
        }
        army_org_play_sound_effect(1);
        WORK[0x9A] = 0;
        source_squad = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
        if (source_squad == ARMY_ORG_EMPTY_SLOT) {
            goto cancel_window;
        }
        cancel_row = WORK + (source_squad * sizeof(ArmyOrgSquad));
        cancel_row[0x117D] &= 0x7F;
    cancel_window:
        window = func_000b8e70(0);
        func_000b4700(&cancel_x, &cancel_y, &cancel_w, &cancel_h);
        func_000b9234(2);
        func_000b90e4(window, func_000a0560, cancel_x, cancel_y, cancel_w, cancel_h);
        func_000b876c(0x20, 0xB4, 1);
        WORK[0x9A] = 0;
        PHASE(WORK)--;
        func_000ae30c(10, 0, 0);
        goto refresh_preview;
    move_swap_cursor:
        func_000c8c60(current_legion);
    refresh_preview:
        status_menu = WORK;
        if (PHASE(status_menu) != 6) {
            goto check_committed;
        }
        invalid = update_preview(legion, status_menu);
        WORK[0xA2] = invalid != 0;
    check_committed:
        if (changed == 0) {
            return;
        }
        window = func_000b8e70(0);
        func_000b4700(&finish_x, &finish_y, &finish_w, &finish_h);
        func_000b9234(2);
        func_000b90e4(window, func_000a0560, finish_x, finish_y, finish_w, finish_h);
        next_menu = 0xA;
        next_page = 0;
    change_menu:
        func_000ae30c(next_menu, next_page, 0U);
        return;
    case 7:
        if (WORK[0x9B] != 0) {
            goto previous_phase;
        }
        legion = WORK + ((LEGION_INDEX(WORK) * sizeof(ArmyOrgLegion)) +
                         ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions));
        source_squad = SQUAD_SLOT(legion, SAVED_SLOT(WORK));
        destination_squad = SQUAD_SLOT(legion, CURRENT_SLOT(WORK));
        old_squad = source_squad;
        if (old_squad == ARMY_ORG_EMPTY_SLOT) {
            goto commit_slots;
        }
        commit_row = WORK + (old_squad * sizeof(ArmyOrgSquad));
        commit_row[0x117D] &= 0x7F;
    commit_slots:
        SQUAD_SLOT(legion, CURRENT_SLOT(WORK)) = source_squad;
        SQUAD_SLOT(legion, SAVED_SLOT(WORK)) = destination_squad;
        ((ArmyOrgLegion *)legion)->capacity = (s8)(army_org_count_squad_soldier_slots(destination_squad) + 1);
        func_000b6eac(legion);
        ((ArmyOrgLegion *)legion)->field_0B = func_000bd318(LEGION_INDEX(WORK));
        ((ArmyOrgLegion *)legion)->field_0A = func_000bd26c(LEGION_INDEX(WORK));
        window = func_000b8e70(0);
        func_000b4700(&confirm_x, &confirm_y, &confirm_w, &confirm_h);
        func_000b9234(2);
        func_000b90e4(window, func_000a0560, confirm_x, confirm_y, confirm_w, confirm_h);
        WORK[0x609] = 3;
    return_to_list:
        PHASE(WORK) -= 2;
        func_000ae30c(10, 0, 0);
        return;
    previous_phase:
        PHASE(WORK) = phase - 1;
        return;
    case 99:
        func_000b4bb8();
        return;
    }
}
