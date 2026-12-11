#include "game/army_org.h"
#include "game/character_record.h"

extern u8 D_80190F81;
u8 class_get_unit_size(int primary, int secondary);
u8 class_get_leadership(int primary, int secondary);
u8 func_000c23dc(u8 member);
u8 func_000c248c(u8 member);
u8 func_000c2650(u8 member);
u8 func_000bf728(u8 squad, u8 member, u8 slot);
s32 func_000bea34(u8 member);
s32 func_000bba9c(void *record);
u8 func_000bbb9c(u8 legion);
s32 army_org_find_squad_legion(s32 squad);

#define H(base, off) (*(u16 *)((base) + (off)))
#define SH(base, off) (*(s16 *)((base) + (off)))
#define WORK g_army_org_workspace
#define MODE H(WORK, 0x182)
#define SLOT H(WORK, 0x19A)
#define SELECTED_MEMBER H(WORK, 0x18A)
#define ACTIVE_SQUAD H(WORK, 0x18C)
#define MENU_ID (*(s32 *)(WORK + 0x1BD4))

static inline s32 last_soldier(void)
{
    s32 soldiers = func_000bbb9c((u8)army_org_find_squad_legion((u8)ACTIVE_SQUAD));
    s32 remaining = soldiers - 1;
    return remaining == army_org_count_squad_soldier_slots(ACTIVE_SQUAD);
}

u8 func_000c7d6c(u8 squad)
{
    u8 *menu = WORK;
    s32 unavailable = 0;
    ArmyOrgWorkspace *rows = (ArmyOrgWorkspace *)(menu + squad * sizeof(ArmyOrgSquad));
    u8 leader = rows->squads[0].members[rows->squads[0].leader];
    u8 member = rows->squads[0].members[H(menu, 0x19A)];
    u8 previous = rows->squads[0].members[H(menu, 0x19C)];
    u16 mode = H(menu, 0x182);
    CharacterRecord *record;
    u8 primary, secondary, size, previous_size, total;
    s16 selected;

    if (mode == 1 || mode == 2) {
        previous_size = 0;
        if (menu[0x9A] == 1) {
            record = &g_player_character_records[0].record;
            if (member < PLAYER_CHARACTER_TABLE_COUNT) {
                record = &g_player_character_records[member].record;
            }
            previous_size = class_get_unit_size(record->primary_class_id, record->secondary_class_id);
        }
        selected = SH(WORK, 0x18A);
        record = &g_player_character_records[0].record;
        if (selected < PLAYER_CHARACTER_TABLE_COUNT) {
            record = &g_player_character_records[selected].record;
        }
        primary = record->primary_class_id;
        secondary = record->secondary_class_id;
        size = class_get_unit_size(primary, secondary);
        mode = MODE;
        if (mode == 1 && ((WORK[0x9A] == 0) & (member == ARMY_ORG_EMPTY_SLOT))) {
            unavailable++;
            goto done;
        }
        if (SH(WORK, 0x18A) == 0 && !D_80190F81 && MODE == 2) {
            unavailable++;
            goto done;
        }
        if (size == 2 && func_000c23dc((u8)SELECTED_MEMBER)) {
            unavailable++;
            goto done;
        }
        if (func_000c2650((u8)SELECTED_MEMBER)) {
            unavailable++;
            goto done;
        }
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 1 && ((WORK[0x9A] == 1) & (previous_size == 2)) && func_000c248c(previous)) {
            unavailable++;
            goto done;
        }
        if (MODE == 2 && func_000bf728(squad, (u8)SELECTED_MEMBER, (u8)SLOT)) {
            unavailable++;
            goto done;
        }
        if (MODE == 2 && H(WORK, 0x10C6) == 1 && WORK[0x10B9] == 5 && !class_get_leadership(primary, secondary)) {
            unavailable++;
            goto done;
        }
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 2 && (u8)func_000bea34(member)) {
            unavailable++;
            goto done;
        }
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 2 && ARMY_ORG_WORKSPACE->squads[squad].leader == SLOT && !class_get_leadership(primary, secondary)) {
            unavailable++;
            goto done;
        }
        if (member < 100 && MODE == 2 && ARMY_ORG_WORKSPACE->squads[ACTIVE_SQUAD].leader == SLOT && !(u8)func_000bba9c(record)) {
            unavailable++;
            goto done;
        }
        if (MENU_ID == 9 && MODE == 2 && (u8)army_org_is_legion_commander_squad((u8)ACTIVE_SQUAD)
                && SLOT == ARMY_ORG_WORKSPACE->squads[squad].leader && class_get_leadership(primary, secondary) != 2) {
            unavailable++;
            goto done;
        }
        if (MENU_ID == 9 && MODE == 2 && ((member != ARMY_ORG_EMPTY_SLOT) & (member >= 100))
                && (u8)army_org_is_legion_commander_squad((u8)ACTIVE_SQUAD) && last_soldier()) {
            unavailable++;
            goto done;
        }
        mode = MODE;
        if (mode != 1) {
            total = army_org_get_squad_slot_cost(ACTIVE_SQUAD);
            total += size == 2 ? 2 : 1;
            if (member != ARMY_ORG_EMPTY_SLOT || MODE == 1) {
                total -= class_get_unit_size(g_player_character_records[member].record.primary_class_id, g_player_character_records[member].record.secondary_class_id) == 2 ? 2 : 1;
            }
            unavailable += total >= 6;
        }
    } else if (mode == 6) {
        if ((u8)func_000bea34(leader) || member == ARMY_ORG_EMPTY_SLOT || (ARMY_ORG_WORKSPACE->members[member].flags & 0x80)) {
            unavailable = 1;
        }
    } else if (mode == 0) {
        u8 member_class = g_player_character_records[member].record.secondary_class_id;
        if (MENU_ID == 9) {
            if (member >= 100) {
                if ((u8)army_org_is_legion_commander_squad((u8)H(menu, 0x18C)) && last_soldier()) {
                    unavailable = 1;
                    goto done;
                }
            }
        }
        if (member == ARMY_ORG_EMPTY_SLOT || (ARMY_ORG_WORKSPACE->members[member].flags & 0x10)
                || (ARMY_ORG_WORKSPACE->members[member].flags & 0x82) == 0x80 || (u32)(member_class - 0x51) < 3) {
            unavailable++;
        }
    }
done:
    return unavailable;
}
