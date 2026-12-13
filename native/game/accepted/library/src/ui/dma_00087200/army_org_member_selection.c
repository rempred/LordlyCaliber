/*
 * Army organization remembers a member by ID but displays a position in
 * the current list. ArmyOrgListWorkspace overlays the roster and the list
 * view. The member, squad and legion IDs at 0x18A through 0x18E index the
 * roster. The arrays at 0x1A2E, 0x1A92 and 0x1AB0 map list rows to IDs.
 *
 * When changing list order, rebuild those arrays before restoring the
 * cursor. The two formation editor grids also share four holding bytes
 * immediately before member_indices.
 */
#include "game/army_org.h"
#include "game/army_org_selection_list.h"

typedef struct {
    u8 reserved[0x182];
    u16 mode, cursor;
    u8 reserved186[0x1A4 - 0x186];
    u16 source_member;
} MenuFields;

#define LIST_WORKSPACE ((ArmyOrgListWorkspace *)g_army_org_workspace)

extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;

/* === List positions === */
/* Return the first row for a member ID, or 0xFF. The bound is the full member count. */
static inline s32 member_position(u8 key)
{
    s32 scan;
    for (scan = 0; scan < ARMY_ORG_WORKSPACE->member_count; scan++) {
        if (LIST_WORKSPACE->selection.member_indices[scan] == key)
            return scan;
    }
    return ARMY_ORG_EMPTY_SLOT;
}

/* Search the first limit squad rows for the low byte of key. A miss returns 0xFF. */
static inline s32 squad_position(ArmyOrgListWorkspace *workspace, u16 key, s32 limit)
{
    const ArmyOrgSelection *list;
    s32 scan = 0;
    if (scan < limit) {
        list = &workspace->selection;
        do {
            if (list->squad_indices[scan] == (u8)key)
                return scan;
        } while (++scan < limit);
    }
    return ARMY_ORG_EMPTY_SLOT;
}

/* Search all six legion index bytes, including any unused tail. Return 0xFF on a miss. */
static inline s32 legion_position(const ArmyOrgSelection *list, u8 key)
{
    s32 scan;
    for (scan = 0; scan < (s32)sizeof(list->legion_indices); scan++) {
        if (list->legion_indices[scan] == key)
            return scan;
    }
    return ARMY_ORG_EMPTY_SLOT;
}

/* Mirror the list row, including a possible 0xFF, at workspace offset 0x184. */
static inline void store_cursor(ArmyOrgListWorkspace *workspace, u8 selected)
{
    workspace->selection.lists[0].cursor = selected;
    ((MenuFields *)workspace)->cursor = selected;
}

/* === Restore a member and its containing rows === */
/*
 * Read the member from D_801939D4 and use D_801939D5 and D_801939D6 for
 * its squad and legion when assigned. Restore the outer cursor first.
 * An unsuccessful inner search leaves the previous slot value in place.
 */
void army_org_restore_member_selection(void)
{
    s32 index;
    u8 selected;
    u8 legion;
    u16 squad;
    u8 member;
    ArmyOrgListWorkspace *workspace = LIST_WORKSPACE;
    u8 *flags;
    s32 squad_count;
    u16 squad_number;
    u16 legion_number;
    u32 member_number = D_801939D4;

    /* Keep both the source ID at 0x1A4 and the active member at 0x18A. */
    member = member_number;
    ((MenuFields *)workspace)->source_member = member_number;
    workspace->selection.member = member_number;
    flags = &workspace->army.members[member].flags;
    /* A free member only needs a list position. Keep the current page. */
    if (!(*flags & ARMY_ORG_FLAG_ASSIGNED)) {
        selected = member_position(member);
        store_cursor(LIST_WORKSPACE, selected);
        return;
    }

    squad_number = D_801939D5;
    workspace->selection.squad = squad_number;
    squad = squad_number;
    /* Without member bit 0x20 the squad is the outer selection on page 3. */
    if (!(*flags & 0x20)) {
        ((MenuFields *)workspace)->mode = 3;
        squad_count = workspace->army.squad_count;
        workspace->selection.lists[0].page = 3;
        workspace->selection.lists[0].field_04 = 3;
        selected = squad_position(workspace, squad_number, squad_count);
        store_cursor(LIST_WORKSPACE, selected);
        workspace = LIST_WORKSPACE;
        for (index = 0; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            if (workspace->army.squads[(u8)squad].members[index] == member) {
                workspace->selection.formation_slot = index;
                break;
            }
        }
        return;
    }

    /* Page 4 needs both a squad position in the legion and a cell in that squad. */
    legion_number = D_801939D6;
    ((MenuFields *)workspace)->mode = 4;
    workspace->selection.lists[0].page = 4;
    workspace->selection.lists[0].field_04 = 4;
    legion = legion_number;
    workspace->selection.legion = legion_number;

    selected = legion_position(&workspace->selection, legion_number);
    store_cursor(LIST_WORKSPACE, selected);
    {
        ArmyOrgListWorkspace *list_workspace = LIST_WORKSPACE;

        /* These five links are squad IDs in formation order, separate from squad_indices. */
        for (index = 0; index < ARMY_ORG_LEGION_SQUAD_SLOTS; index++) {
            if (list_workspace->army.legions[legion].squads[index] == (u8)squad) {
                list_workspace->selection.legion_slot = index;
                break;
            }
        }
    }
    {
        s32 member_key;
        index = 0;
        member_key = member;
        workspace = LIST_WORKSPACE;
        for (; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            if (workspace->army.squads[(u8)squad].members[index] == member_key) {
                workspace->selection.formation_slot = index;
                break;
            }
        }
    }
}

/* === Formation and holding slots === */
/*
 * Return the occupant ID or 0xFF. For a grid lookup the caller supplies
 * both indices. For any slot of 9 or more, the live cursor supplies the
 * actual index. A squad value of 0x80 or higher bypasses both lookups.
 */
u8 func_000c1578(u16 squad, u16 slot)
{
    if (squad < 0x80) {
        if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS) {
            return ARMY_ORG_WORKSPACE->squads[squad].members[slot];
        } else {
            u16 selected = LIST_WORKSPACE->selection.formation_slot;
            /* Only the upper bound is checked. Slots 9 to 12 use 0x1A2A to 0x1A2D. */
            if (selected < 13) {
                return (g_army_org_workspace + selected)[0x1A21];
            }
        }
    }
    return ARMY_ORG_EMPTY_SLOT;
}
