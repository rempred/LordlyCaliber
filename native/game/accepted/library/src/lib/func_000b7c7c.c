#include "game/army_org.h"
#include "game/scenario_item_views.h"

extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[], D_80190F81;
u16 func_000b86f8(u8 member);
u8 func_000b86c4(void);
u16 func_000baad4(void);
void func_000b3210(s32 squad);
void func_000b6eac(u8 *squad);
void func_000b6fe8(u16 squad);
void func_000b7164(u16 row);
void func_000b726c(u16 row, u16 column);
s32 army_org_find_squad_legion(s32 squad);
void func_000badd4(void);
u16 func_000bacec(void);
void army_org_update_squad_item_capacity(s32 squad);
s32 army_org_get_squad_movement_type(s32 squad);
s32 func_000bd26c(s32 row);
s32 func_000bd318(s32 row);

#define RESERVE_COUNT (((u8 *)g_player_soldier_hp_table)[0xC5])
#define MENU_MODE (*(u16 *)(g_army_org_workspace + 0x182))
#define MENU_SELECTED_SQUAD (*(u8 *)(g_army_org_workspace + 0x18D))
#define MENU_COLUMN (*(u16 *)(g_army_org_workspace + 0x198))
#define MEMBER(squad, slot) (ARMY_ORG_WORKSPACE->squads[squad].members[slot])
#define FLAGS(member) (ARMY_ORG_WORKSPACE->members[member].flags)

static inline void clear_squad_flags(u16 squad)
{
    s32 slot;
    for (slot = 0; slot < 9; slot++) {
        u8 member = MEMBER(squad, slot);
        if (member != 0xFF) FLAGS(member) &= ~4;
    }
}

static inline void remove_member(u16 member)
{
    if (member != 0xFF) {
        if (member >= 100) {
            u16 count = func_000b86f8(member);
            g_player_soldier_hp_table[member] = 0;
            ((u8 *)g_player_soldier_hp_table + 0x154)[member] = 0;
            D_80190F81 += count;
            FLAGS(member) = 0;
        }
        if (FLAGS(member) & 8) ARMY_ORG_WORKSPACE->free_members++;
        FLAGS(member) = 0;
        func_000baad4();
    }
}

void func_000b7c7c(u16 squad, u16 slot, u16 replacement)
{
    ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[squad];
    ArmyOrgMember *replacement_state = &ARMY_ORG_WORKSPACE->members[replacement];
    u8 old_member = MEMBER(squad, slot);
    u8 leader_removed = 0;
    u8 special;
    u16 mode = MENU_MODE;

    if (((mode == 6) | (mode == 0)) || mode == 1) special = 0;
    else special = replacement_state->kind == 3;
    clear_squad_flags(squad);

    if (MENU_MODE == 0) {
        u8 clear_row = 1;
        if (row->flags & 8) {
            u8 index = army_org_find_squad_legion((u8)squad);
            ArmyOrgLegion *assignment = &ARMY_ORG_WORKSPACE->legions[index];
            u16 column = MENU_COLUMN;
            if (column == 0) {
                if (row->members[row->leader] == old_member) {
                    func_000b7164(index);
                } else if ((old_member != 0xFF) & (old_member >= 100)) {
                    u8 other = army_org_find_squad_legion(MENU_SELECTED_SQUAD);
                    func_000b6eac((u8 *)&ARMY_ORG_WORKSPACE->legions[other]);
                }
            } else {
                if (row->members[row->leader] != old_member) goto remove_from_squad;
                func_000b726c(index, column);
                assignment->field_0A = func_000bd26c(index);
                assignment->field_0B = func_000bd318(index);
            }
            func_000badd4();
            func_000bacec();
        }
remove_from_squad:
        if ((old_member != 0xFF) & (old_member >= 100)) clear_row = 0;
        remove_member(old_member);
        MEMBER(squad, slot) = 0xFF;
        if (ARMY_ORG_WORKSPACE->squads[squad].leader == slot) {
            func_000b6fe8(squad);
            leader_removed++;
        } else if (clear_row) {
            ARMY_ORG_WORKSPACE->squads[squad].field_1F = 0;
        }
    } else if (special) {
        remove_member(old_member);
        MEMBER(squad, slot) = replacement;
        replacement_state->flags |= 0x82;
    } else {
        remove_member(old_member);
        if (replacement == 0) {
            u8 member = func_000b86c4();
            u16 soldiers;
            u8 *reserve_count = &RESERVE_COUNT;

            MEMBER(squad, slot) = member;
            FLAGS(member) = 0xC2;
            soldiers = *reserve_count < 3 ? *reserve_count : 3;
            RESERVE_COUNT = *reserve_count - soldiers;
            if (soldiers == 3) {
                g_player_soldier_hp_table[member] = D_80190F82.pool.maximum;
            } else {
                g_player_soldier_hp_table[member] = soldiers * (D_80190F82.pool.maximum / 3U);
            }
            D_80191010[member] = 0;
        } else {
            MEMBER(squad, slot) = replacement;
            replacement_state->flags = 0x82;
            if (MENU_MODE == 2) ARMY_ORG_WORKSPACE->squads[squad].field_1F = 0;
        }
    }
    if (!leader_removed) {
        army_org_update_squad_item_capacity(squad);
        row->field_1D = army_org_get_squad_movement_type(squad);
        func_000b3210(squad);
    }
}
