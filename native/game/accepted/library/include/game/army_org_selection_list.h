#ifndef GAME_ARMY_ORG_SELECTION_LIST_H
#define GAME_ARMY_ORG_SELECTION_LIST_H

#include "game/army_org.h"

typedef struct {
    u16 page, active, field_04, cursor;
    u16 previous_cursor, previous_page, previous_mode;
    u16 field_0E;
    s32 duration, active_step;
    u8 field_18, mode;
    u16 member_cursor, squad_cursor, legion_cursor;
} ArmyOrgSelectionCursor;

typedef struct {
    u8 reserved_000[0x134];
    ArmyOrgSelectionCursor lists[2];
    u8 reserved_174[0x18A - 0x174];
    u16 member;
    u16 squad;
    u16 legion;
    u8 reserved_190[0x198 - 0x190];
    u16 legion_slot;
    u16 formation_slot;
    u8 reserved_19C[0x1A2E - 0x19C];
    u8 member_indices[0x1A92 - 0x1A2E];
    u8 squad_indices[ARMY_ORG_PLAYER_SQUAD_LIMIT];
    u8 legion_indices[6];
} ArmyOrgSelection;

typedef union {
    ArmyOrgWorkspace army;
    ArmyOrgSelection selection;
} ArmyOrgListWorkspace;

void army_org_update_list_selection(s32 list_index, u8 check_action, u8 input_mode);
void army_org_resolve_list_selections(void);

#endif
