/*
 * Army organization selection and roster order
 *
 * The menu keeps two ArmyOrgSelectionCursor records at workspace +0x134 and +0x154. Pages 2,
 * 3 and 4 select members, squads and legions. A cursor indexes a list of IDs at +0x1A2E,
 * +0x1A92 or +0x1AB0. The corresponding selected IDs are halfwords at +0x18A, +0x18C and
 * +0x18E.
 *
 * When changing a roster limit, check the list storage, the order scans and the cursor bounds
 * together. The member list reserves row zero. The squad and legion lists start with the
 * first qualifying ID. Builders overwrite only the populated prefix.
 */
#include "game/army_org.h"
#include "game/army_org_selection_list.h"
#include "game/army_records.h"
#include "game/character_record.h"

/* === Selection views and page changes === */
enum {
    LEGION_SLOTS_OFFSET = ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads),
    WORKSPACE_LEGIONS_OFFSET = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions),
    SQUAD_SLOTS_OFFSET = ARMY_ORG_OFFSETOF(ArmyOrgSquad, members),
    WORKSPACE_SQUADS_OFFSET = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads)
};

/* The menu reads the stored slot byte before testing its slot limit. */
typedef struct {
    u8 prefix[LEGION_SLOTS_OFFSET];
    u8 slots[sizeof(ArmyOrgLegion) - LEGION_SLOTS_OFFSET];
} ArmyOrgLegionSlotView;

typedef struct {
    u8 prefix[WORKSPACE_LEGIONS_OFFSET];
    ArmyOrgLegionSlotView records[sizeof(((ArmyOrgWorkspace *)0)->legions) / sizeof(ArmyOrgLegion)];
} ArmyOrgLegionWorkspaceView;

typedef struct {
    u8 prefix[SQUAD_SLOTS_OFFSET];
    u8 slots[sizeof(ArmyOrgSquad) - SQUAD_SLOTS_OFFSET];
} ArmyOrgSquadSlotView;

typedef struct {
    u8 prefix[WORKSPACE_SQUADS_OFFSET];
    ArmyOrgSquadSlotView records[sizeof(((ArmyOrgWorkspace *)0)->squads) / sizeof(ArmyOrgSquad)];
} ArmyOrgSquadWorkspaceView;

typedef struct {
    u8 reserved_000[0x182];
    u16 active_page;
} SelectionPage;

typedef struct ListMenu {
    u16 page;
    u16 unk02;
    u16 h4;
    u16 cur;
    u16 unk08;
    u16 hA;
    u16 unk0C;
    u16 top;
    u8 unk10[9];
    u8 mode;
} ListMenu;

extern u8 g_character_roster_order[];
/* Player row +0x11 is the primary class byte. Each row spans 0x38 bytes. */
extern u8 D_80193BD1[][0x38];

void bzero(void *memory, s32 bytes);

#define SELECTION (((ArmyOrgListWorkspace *)g_army_org_workspace)->selection)
#define PAGE_STATE ((SelectionPage *)g_army_org_workspace)
#define SQUAD(index) (ARMY_ORG_WORKSPACE->squads[(u8)(index)])
#define LEGION_SLOT(cursor, slot) (((ArmyOrgLegionWorkspaceView *)g_army_org_workspace)->records[SELECTION.legion_indices[(cursor)]].slots[(slot)])
#define MEMBER_SLOT(squad, slot) (((ArmyOrgSquadWorkspaceView *)g_army_org_workspace)->records[(u8)(squad)].slots[(slot)])

/*
 * Restore the requested page for one list. Modes 1 and 2 can keep the enclosing page while
 * selecting a member or squad inside it. Save the resulting page and cursor as the previous
 * selection and set workspace byte +0x60A.
 */
static inline void restore_selection(s32 list_index, u16 page)
{
    ArmyOrgSelectionCursor *list = &SELECTION.lists[list_index];
    u8 restored = 0;
    s32 active = 0;
    s32 changed = list->page != page;
    u16 formation_slot, legion_slot;
    u8 squad;

    /*
     * The first word pairs the old page with its active bits. Only the matching bit matters.
     */
    if ((*(u32 *)(void *)list & 0xFFFF0002u) == 0x20002 ||
        (*(u32 *)(void *)list & 0xFFFF0004u) == 0x30004 ||
        (*(u32 *)(void *)list & 0xFFFF0008u) == 0x40008) {
        active = 1;
    }

    switch (page) {
    case 2:
        if (changed) {
            if (active && list->mode == 1) {
                /* Mode 1 can reach a member through a legion or squad without changing pages. */
                changed = 0;
                switch (list->page) {
                case 4:
                    legion_slot = SELECTION.legion_slot;
                    /*
                     * The cursor test accepts values below 6. ArmyOrgLegion has five squad IDs, so
                     * byte 5 here is the next field.
                     */
                    squad = LEGION_SLOT(list->cursor, legion_slot);
                    switch (squad) {
                    default:
                        if (legion_slot < 6) {
                            break;
                        }
                    case ARMY_ORG_EMPTY_SLOT:
                        /*
                         * An empty or rejected slot falls back to the commander squad and its leader
                         * cell.
                         */
                        SELECTION.legion_slot = 0;
                        squad = LEGION_SLOT(list->cursor, 0);
                        SELECTION.formation_slot = SQUAD(squad).leader;
                        break;
                    }
                    formation_slot = SELECTION.formation_slot;
                    switch (MEMBER_SLOT(squad, formation_slot)) {
                    default:
                        if (formation_slot < 9) {
                            break;
                        }
                    case ARMY_ORG_EMPTY_SLOT:
                        SELECTION.formation_slot = SQUAD(squad).leader;
                        break;
                    }
                    /* The legion path always reads the member ID back from the resolved cell. */
                    SELECTION.member = MEMBER_SLOT(squad, SELECTION.formation_slot);
                    restored++;
                    break;
                case 3:
                    squad = SELECTION.squad_indices[list->cursor];
                    formation_slot = SELECTION.formation_slot;
                    /* A valid occupied cell on the squad page leaves the saved member ID intact. */
                    switch (MEMBER_SLOT(squad, formation_slot)) {
                    default:
                        if (formation_slot < 9) {
                            break;
                        }
                    case ARMY_ORG_EMPTY_SLOT:
                        formation_slot = SQUAD(squad).leader;
                        SELECTION.formation_slot = formation_slot;
                        SELECTION.member = MEMBER_SLOT(squad, formation_slot);
                        break;
                    }
                    restored++;
                    break;
                }
            }
        }
        if (!restored) {
            if (changed) {
                list->member_cursor = 0;
                list->field_0E = 0;
                list->cursor = 0;
            }
            /* Row zero makes free_members itself a valid last index. */
            if (ARMY_ORG_WORKSPACE->free_members < list->cursor) {
                list->cursor = ARMY_ORG_WORKSPACE->free_members;
            }
            list->page = list->field_04 = 2;
            SELECTION.member = SELECTION.member_indices[list->cursor];
        }
        break;
    case 3:
        if (ARMY_ORG_WORKSPACE->independent_squads != 0) {
            if (changed) {
                if (active && list->mode == 2) {
                    changed = 0;
                    /* Mode 2 keeps the legion cursor when it can select a squad inside the legion. */
                    if (list->page == 4) {
                        legion_slot = SELECTION.legion_slot;
                        switch (LEGION_SLOT(list->cursor, legion_slot)) {
                        default:
                            if (legion_slot < 6) {
                                break;
                            }
                        case ARMY_ORG_EMPTY_SLOT:
                            SELECTION.legion_slot = 0;
                            squad = LEGION_SLOT(list->cursor, 0);
                            SELECTION.formation_slot = SQUAD(squad).leader;
                            break;
                        }
                        restored++;
                    }
                }
            }
            if (!restored) {
                if (changed) {
                    list->squad_cursor = 0;
                    list->field_0E = 0;
                    list->cursor = 0;
                    PAGE_STATE->active_page = 3;
                }
                list->page = list->field_04 = 3;
                SELECTION.squad = SELECTION.squad_indices[list->cursor];
            }
        } else {
            /* With no independent squads, take slot zero on the legion page. */
            if (list->page == 2) {
                list->legion_cursor = 0;
                list->field_0E = 0;
                list->cursor = 0;
            }
            PAGE_STATE->active_page = 4;
            SELECTION.legion_slot = 0;
            list->page = list->field_04 = 4;
            SELECTION.squad = LEGION_SLOT(list->cursor, SELECTION.legion_slot);
        }
        break;
    case 4:
        if (changed) {
            list->legion_cursor = 0;
            list->field_0E = 0;
            list->cursor = 0;
            PAGE_STATE->active_page = 4;
        }
        list->page = list->field_04 = 4;
        SELECTION.legion = SELECTION.legion_indices[list->cursor];
        break;
    }
    /* List zero always publishes the resulting page, including a retained parent page. */
    if (list_index == 0) {
        PAGE_STATE->active_page = list->page;
    }
    list->previous_cursor = list->cursor;
    list->previous_page = list->page;
    g_army_org_workspace[0x60A] = 1;
}

/* Use the low half of selection as the requested page for list_index. */
void func_000BA2C0(s32 list_index, s32 selection)
{
    restore_selection(list_index, (u16)selection);
}

/*
 * Normalize the menu in place. Reset cursor and scroll on empty page transitions and copy the
 * final page to both menu fields and workspace +0x182.
 */
void army_org_normalize_list_cursor(ListMenu *menu)
{
    if (menu->page == 0) {
        menu->page = 2;
    }
    if (menu->page == 4) {
        s32 count = ARMY_ORG_WORKSPACE->legion_count;
        if (count == 0) {
            menu->page = 3;
            menu->cur = 0;
            menu->top = 0;
        } else if (menu->cur >= count) {
            menu->cur = count - 1;
        }
    }
    /* An empty legion page can fall through to this second empty list check. */
    if (menu->page == 3) {
        ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
        s32 count = workspace->independent_squads;
        if (count == 0) {
            /* Only mode 2 redirects an empty squad list to an existing legion. */
            if (menu->mode == 2 && workspace->legion_count != 0) {
                menu->page = 4;
                menu->cur = 0;
                menu->top = 0;
                SELECTION.legion_slot = 0;
            } else {
                menu->page = 2;
                menu->cur = 0;
                menu->top = 0;
            }
        } else if (menu->cur >= count) {
            menu->cur = count - 1;
        }
    }
    /* Squads and legions stop at count minus one. Members include an extra leading row. */
    if (menu->page == 2) {
        ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
        if (menu->cur > workspace->free_members) {
            menu->cur = workspace->free_members;
        }
    }
    menu->hA = menu->h4 = PAGE_STATE->active_page = menu->page;
}

/* === Membership searches === */
/*
 * Return the first player squad with a leader and the requested low byte in any of its nine
 * cells, or 0xFF. Passing 0xFF can match an empty cell.
 */
s32 army_org_find_member_squad(s32 member)
{
    s32 squad_index;
    ArmyOrgSquad *squad;
    s32 result;
    s32 offset;
    s32 cell;
    s32 sentinel;
    u8 *base;

    squad_index = 0;
    base = g_army_org_workspace;
    sentinel = ARMY_ORG_EMPTY_SLOT;
    member &= 0xFF;
    offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads);
    do {
        squad = (ArmyOrgSquad *)(base + offset);
        /* leader is a formation index. A value of 0xFF excludes the entire squad. */
        if (squad->leader != sentinel) {
            cell = 0;
            result = squad_index & ARMY_ORG_EMPTY_SLOT;
            do {
                if (squad->members[cell] == member) {
                    return result;
                }
                cell++;
            } while (cell < ARMY_ORG_SQUAD_FORMATION_SLOTS);
        }
        squad_index++;
        offset += sizeof(ArmyOrgSquad);
    } while (squad_index < ARMY_ORG_PLAYER_SQUAD_LIMIT);
    return ARMY_ORG_EMPTY_SLOT;
}

/*
 * Return the first nonempty legion containing the low byte of squad, or 0xFF. Scan ten
 * records even though the visible list holds six IDs.
 */
s32 army_org_find_squad_legion(s32 squad)
{
    s32 legion_index;
    ArmyOrgLegion *legion;
    s32 result;
    s32 offset;
    s32 slot;
    u8 *base;

    legion_index = 0;
    base = g_army_org_workspace;
    squad &= 0xFF;
    offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, legions);
    do {
        legion = (ArmyOrgLegion *)(base + offset);
        /* A nonzero count enables the search across all five slots, including gaps. */
        if (legion->count != 0) {
            slot = 0;
            result = legion_index & ARMY_ORG_EMPTY_SLOT;
            do {
                if (legion->squads[slot] == squad) {
                    return result;
                }
                slot++;
            } while (slot < ARMY_ORG_LEGION_SQUAD_SLOTS);
        }
        legion_index++;
        offset += sizeof(ArmyOrgLegion);
    } while (legion_index < ARMY_ORG_ACTIVE_LEGION_LIMIT);
    return ARMY_ORG_EMPTY_SLOT;
}

/* === Roster numbers and display order === */
/*
 * Assign consecutive numbers starting at one from the current lists. Use the full lists for
 * these total counts. list_kind selects members (0), squads (1) or legions (2). Other values
 * leave the records alone.
 */
void army_org_renumber_from_list_order(u8 list_kind)
{
    s32 i;
    u8 number;
    switch (list_kind) {
    case 0:
        /* Skip list row zero and write the roster number to player byte +0x34. */
        for (i = 1, number = 1; i < ARMY_ORG_WORKSPACE->member_count; i++, number++) {
            g_player_character_records[(g_army_org_workspace + i)[0x1A2E]].field_34 = number;
        }
        break;
    case 1:
        for (i = 0, number = 1; i < ARMY_ORG_WORKSPACE->squad_count; i++, number++) {
            ARMY_ORG_WORKSPACE->squads[(g_army_org_workspace + i)[0x1A92]].number = number;
        }
        break;
    case 2:
        for (i = 0, number = 1; i < ARMY_ORG_WORKSPACE->legion_count; i++, number++) {
            ARMY_ORG_WORKSPACE->legions[(g_army_org_workspace + i)[0x1AB0]].number = number;
        }
        break;
    }
}

/* Build the free member list in roster order. Return its length including the leading zero. */
u16 army_org_build_free_member_list(void)
{
    s32 count;
    s32 i;
    g_army_org_workspace[0x1A2E] = 0;
    count = 1;
    for (i = 1; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        s32 id = g_character_roster_order[i];
        u8 *base;
        ArmyOrgWorkspace *member_view;
        /*
         * The counted prefix must supply usable IDs. Only zero and absent classes are skipped
         * here.
         */
        if (id == 0 || D_80193BD1[id][0] == 0) {
            continue;
        }
        base = g_army_org_workspace;
        /*
         * Biasing the base by id makes members[0] refer to this member. Bit 8 marks
         * assignment.
         */
        member_view = (ArmyOrgWorkspace *)(base + id * sizeof(ArmyOrgMember));
        if (!(member_view->members[0].flags & 8)) {
            (base + count)[0x1A2E] = id;
            count++;
        }
    }
    return count;
}

/* Build the member list including assigned characters. Count the leading zero as one row. */
u16 army_org_build_roster_member_list(void)
{
    s32 count;
    s32 i;
    g_army_org_workspace[0x1A2E] = 0;
    count = 1;
    for (i = 1; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        s32 id = g_character_roster_order[i];
        if (id != 0 && D_80193BD1[id][0] != 0) {
            (g_army_org_workspace + count)[0x1A2E] = id;
            count++;
        }
    }
    return count;
}

/* Return the first position of id in the counted member order, including row zero, or 0xFF. */
u8 army_org_find_member_order_index(u8 id)
{
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->member_count; i++) {
        if (g_character_roster_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}

/* Return the first position of id in the counted squad order, or 0xFF on a miss. */
u8 army_org_find_squad_order_index(u8 id)
{
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->squad_count; i++) {
        if (g_army_squad_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}

/* Return the first position of id in the counted legion order, or 0xFF on a miss. */
u8 army_org_find_legion_order_index(u8 id)
{
    s32 i;
    for (i = 0; i < ARMY_ORG_WORKSPACE->legion_count; i++) {
        if (g_army_legion_order[i] == id) {
            return i;
        }
    }
    return 0xFF;
}

/* === Squad and legion lists === */
/* Return the number of squads listed from the 30 order entries, excluding legion members. */
u16 army_org_build_independent_squad_list(void)
{
    s32 count = 0;
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        s32 squad_id = g_army_squad_order[i];
        u8 *base;
        ArmyOrgWorkspace *squad_view;
        if (squad_id == 0xFF) {
            continue;
        }
        base = g_army_org_workspace;
        squad_view = (ArmyOrgWorkspace *)(base + squad_id * sizeof(ArmyOrgSquad));
        /* Require a leader and a clear assignment bit. A lock alone does not hide a squad. */
        if (squad_view->squads[0].leader != 0xFF && !(squad_view->squads[0].flags & 8)) {
            (base + count)[0x1A92] = squad_id;
            count++;
        }
    }
    return count;
}

/* Write all ordered squads with a leader to +0x1A92 and return the number written. */
u16 army_org_build_squad_list(void)
{
    s32 count = 0;
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        s32 squad_id = g_army_squad_order[i];
        u8 *base;
        ArmyOrgWorkspace *squad_view;
        if (squad_id == 0xFF) {
            continue;
        }
        base = g_army_org_workspace;
        squad_view = (ArmyOrgWorkspace *)(base + squad_id * sizeof(ArmyOrgSquad));
        if (squad_view->squads[0].leader != 0xFF) {
            (base + count)[0x1A92] = squad_id;
            count++;
        }
    }
    return count;
}

/*
 * Copy nonempty legions from the first six order entries to +0x1AB0. No count or end marker
 * is written.
 */
void army_org_build_legion_list(void)
{
    s32 count = 0;
    s32 i;
    for (i = 0; i < 6; i++) {
        s32 legion_id = g_army_legion_order[i];
        u8 *base;
        ArmyOrgWorkspace *legion_view;
        if (legion_id == 0xFF) {
            continue;
        }
        base = g_army_org_workspace;
        legion_view = (ArmyOrgWorkspace *)(base + legion_id * sizeof(ArmyOrgLegion));
        if (legion_view->legions[0].count != 0) {
            (base + count)[0x1AB0] = legion_id;
            count++;
        }
    }
}

/* === Member order repair === */
/*
 * Rebuild positions 1 through 99 in place. Keep the first occurrence of each eligible ID,
 * then append missing populated rows in ID order. The final pass removes zero bytes only.
 */
void army_org_compact_member_order(void)
{
    u8 seen[100];
    s32 i;
    s32 write_index;
    bzero(seen, 100);
    write_index = 1;
    for (i = 1; i < 100; i++) {
        s32 id = g_character_roster_order[i];
        if ((id == 0) & (i != 0)) {
            continue;
        }
        if (id != 0xFF) {
            /* Preserving an old position requires a primary class of at least 2. */
            if (D_80193BD1[id][0] >= 2) {
                if (++seen[id] == 1) {
                    g_character_roster_order[write_index] = id;
                    write_index++;
                }
                continue;
            }
        }
        /* Leave a marker at the next write position without advancing it. */
        g_character_roster_order[write_index] = 0xFF;
    }
    {
        u8 *seen_entry = seen;
        /* The append pass also considers row zero and accepts primary class 1. */
        for (i = 0; i < 100; i++) {
            if (D_80193BD1[i][0] != 0 && *seen_entry == 0) {
                g_character_roster_order[write_index] = i;
                write_index++;
                (*seen_entry)++;
            }
            seen_entry++;
        }
    }
    /* Scan all 99 positions again. A 0xFF byte survives this test just like an ID. */
    for (write_index = 1, i = 1; i < 100; i++) {
        u8 id = g_character_roster_order[i];
        if (id != 0) {
            g_character_roster_order[write_index] = id;
            write_index++;
        }
    }
    /* Write a single trailing marker when space remains. */
    if (write_index < 100) {
        g_character_roster_order[write_index] = 0xFF;
    }
}
