#include "game/army_org_selection_list.h"

extern u8 D_801939D4, D_801939D5, D_801939D6;

typedef struct {
    u8 reserved[0x182];
    u16 mode, cursor;
    u8 reserved186[0x1A4 - 0x186];
    u16 source_member;
} MenuFields;

static inline s32 member_position(u8 key)
{
    s32 scan;
    for (scan = 0; scan < ARMY_ORG_WORKSPACE->member_count; scan++) {
        if (((ArmyOrgSelection *)g_army_org_workspace)->member_indices[scan] == key)
            return scan;
    }
    return ARMY_ORG_EMPTY_SLOT;
}

static inline s32 squad_position(u8 *workspace, u16 key, s32 limit)
{
    const ArmyOrgSelection *list;
    s32 scan = 0;
    if (scan < limit) {
        list = (const ArmyOrgSelection *)workspace;
        do {
            if (list->squad_indices[scan] == (u8)key)
                return scan;
        } while (++scan < limit);
    }
    return ARMY_ORG_EMPTY_SLOT;
}

static inline s32 legion_position(const ArmyOrgSelection *list, u8 key)
{
    s32 scan;
    for (scan = 0; scan < (s32)sizeof(list->legion_indices); scan++) {
        if (list->legion_indices[scan] == key)
            return scan;
    }
    return ARMY_ORG_EMPTY_SLOT;
}

static inline void store_cursor(u8 *workspace, u8 selected)
{
    ((ArmyOrgSelection *)workspace)->lists[0].cursor = selected;
    ((MenuFields *)workspace)->cursor = selected;
}

void func_000c132c(void)
{
    s32 index;
    u8 selected;
    u8 legion;
    u16 squad;
    u8 member;
    u8 *workspace = g_army_org_workspace;
    u8 *flags;
    s32 squad_count;
    u16 squad_number;
    u16 legion_number;
    u32 member_number = D_801939D4;

    member = member_number;
    ((MenuFields *)workspace)->source_member = member_number;
    ((ArmyOrgSelection *)workspace)->member = member_number;
    flags = &((ArmyOrgWorkspace *)workspace)->members[member].flags;
    if (!(*flags & ARMY_ORG_FLAG_ASSIGNED)) {
        selected = member_position(member);
        store_cursor(g_army_org_workspace, selected);
        return;
    }

    squad_number = D_801939D5;
    ((ArmyOrgSelection *)workspace)->squad = squad_number;
    squad = squad_number;
    if (!(*flags & 0x20)) {
        ((MenuFields *)workspace)->mode = 3;
        squad_count = ((ArmyOrgWorkspace *)workspace)->squad_count;
        ((ArmyOrgSelection *)workspace)->lists[0].page = 3;
        ((ArmyOrgSelection *)workspace)->lists[0].field_04 = 3;
        selected = squad_position(workspace, squad_number, squad_count);
        store_cursor(g_army_org_workspace, selected);
        workspace = g_army_org_workspace;
        for (index = 0; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            if (((ArmyOrgWorkspace *)workspace)->squads[(u8)squad].members[index] == member) {
                ((ArmyOrgSelection *)workspace)->formation_slot = index;
                break;
            }
        }
        return;
    }

    legion_number = D_801939D6;
    ((MenuFields *)workspace)->mode = 4;
    ((ArmyOrgSelection *)workspace)->lists[0].page = 4;
    ((ArmyOrgSelection *)workspace)->lists[0].field_04 = 4;
    legion = legion_number;
    ((ArmyOrgSelection *)workspace)->legion = legion_number;

    selected = legion_position((const ArmyOrgSelection *)workspace, legion_number);
    store_cursor(g_army_org_workspace, selected);
    {
        u8 *list_workspace = g_army_org_workspace;

        for (index = 0; index < ARMY_ORG_LEGION_SQUAD_SLOTS; index++) {
            if (((ArmyOrgWorkspace *)list_workspace)->legions[legion].squads[index] == (u8)squad) {
                ((ArmyOrgSelection *)list_workspace)->legion_slot = index;
                break;
            }
        }
    }
    {
        s32 member_key;
        index = 0;
        member_key = member;
        workspace = g_army_org_workspace;
        for (; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            if (((ArmyOrgWorkspace *)workspace)->squads[(u8)squad].members[index] == member_key) {
                ((ArmyOrgSelection *)workspace)->formation_slot = index;
                break;
            }
        }
    }
}
