/*
 * Compare attack and defense totals before and after a squad edit.
 * Return projected movement and pack capacity alongside the combat totals.
 */
#include "game/army_org_squad_panel.h"
#include "game/army_org_formation_rows.h"
#include "game/class_field_lookups.h"
#include "game/character_record.h"

s32 army_org_calc_member_row_attack_total(ArmyOrgSquad *squad, u8 member, u8 row);
u16 army_org_calc_preview_physical_defense(u8 table, u8 member);
u16 army_org_calc_preview_magic_defense(u8 table, u8 member);
u8 class_get_item_capacity(s32 primary, s32 secondary);
s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);

#define PREVIEW_HALF(menu, offset) (*(u16 *)((menu) + (offset)))
#define MENU_HALF(offset) PREVIEW_HALF(g_army_org_workspace, (offset))

static inline u8 formation_row(const u8 (*rows)[ARMY_ORG_SQUAD_FORMATION_SLOTS], s32 formation,
                               s32 slot)
{
    return rows[formation][slot];
}

void func_000C0EDC(ArmyOrgSquad *squad, s32 formation, s32 *movement, s32 *new_attack,
                   s32 *new_stats, s32 *old_attack, s32 *old_stats, s32 *capacity)
{
    u8 movement_type;
    s32 before_stats;
    s32 after_attack;
    s32 clear_slot;
    u8 primary, secondary, attack_row;
    s32 slot;
    s32 count;
    s32 after_stats;
    s32 before_attack;
    u8 movement_types[5];
    s32 removed_leader;
    for (clear_slot = 4; clear_slot >= 0; clear_slot--)
        movement_types[clear_slot] = 0;
    before_stats = 0;
    before_attack = 0;
    *capacity = 0;
    for (count = 0, slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = squad->members[slot];
        if (member != ARMY_ORG_EMPTY_SLOT) {
            CharacterRecord *record = &g_player_character_records[0].record;
            if (member < 100)
                record = &g_player_character_records[member].record;
            movement_types[count] =
                class_get_movement_type(record->primary_class_id, record->secondary_class_id);
            count++;
            before_attack +=
                army_org_calc_member_row_attack_total(squad, member, formation_row(data_000dbdd8.rows, formation, slot));
            before_stats += army_org_calc_preview_physical_defense(0, member);
            before_stats += army_org_calc_preview_magic_defense(0, member);
        }
    }
    after_attack = 0;
    after_stats = 0;
    removed_leader = 0;
    if (g_army_org_workspace[0x9A] == 1 && MENU_HALF(0x182) == 6) {
        MENU_HALF(0xA4) |= 0x100;
    }
    if (MENU_HALF(0x19A) == squad->leader && g_army_org_workspace[0x9A] == 1) {
        MENU_HALF(0xA4) |= 0x400;
    }
    count = 0;
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = squad->members[slot];
        if (g_army_org_workspace[0x9A] == 1 && g_army_org_workspace[0x9C] != 1 &&
            MENU_HALF(0x182) != 6 &&
            (slot == MENU_HALF(0x19A) ||
             ((slot == MENU_HALF(0x19C) || slot == MENU_HALF(0x19A)) && MENU_HALF(0x182) == 1))) {
            u8 *preview = g_army_org_workspace;
            if (!preview[0x10B8]) {
                if (PREVIEW_HALF(preview, 0x182) == 0) {
                    member = ARMY_ORG_EMPTY_SLOT;
                    removed_leader += (s32)(slot == squad->leader);
                } else if (PREVIEW_HALF(preview, 0x182) == 1) {
                    if (PREVIEW_HALF(preview, 0x19C) != PREVIEW_HALF(preview, 0x19A)) {
                        if (slot == PREVIEW_HALF(preview, 0x19C)) {
                            member = squad->members[PREVIEW_HALF(preview, 0x19A)];
                        } else if (slot == PREVIEW_HALF(preview, 0x19A)) {
                            member = squad->members[PREVIEW_HALF(preview, 0x19C)];
                        }
                    }
                } else {
                    member = preview[0x18B];
                }
            }
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            CharacterRecord *record = &g_player_character_records[0].record;
            if (member < 100)
                record = &g_player_character_records[member].record;
            secondary = record->secondary_class_id;
            primary = record->primary_class_id;
            movement_type = class_get_movement_type(primary, secondary);
            movement_types[count++] = movement_type;
            attack_row = formation_row(data_000dbdd8.rows, formation, slot);
            *capacity += class_get_item_capacity(primary, secondary);

            after_attack += army_org_calc_member_row_attack_total(squad, member, attack_row);
            after_stats += army_org_calc_preview_physical_defense(0, member);
            after_stats += army_org_calc_preview_magic_defense(0, member);
        }
    }
    MENU_HALF(0xA4) &= ~0x500;
    if (removed_leader) {
        *capacity = after_attack = after_stats = 0;
    }
    *old_attack = before_attack;
    *old_stats = before_stats;
    *new_attack = after_attack;
    *new_stats = after_stats;
    if (g_army_org_workspace[0x9A] == 1) {
        *movement = (u8)army_resolve_squad_movement_type(movement_types[0], movement_types[1],
                                                         movement_types[2], movement_types[3],
                                                         movement_types[4]);
    } else {
        *movement = squad->field_1D;
    }
    if (removed_leader) {
        *movement = 0;
    }
}
