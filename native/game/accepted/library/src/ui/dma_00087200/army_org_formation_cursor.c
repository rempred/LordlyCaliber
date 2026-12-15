/*
 * Army organization moves a cursor over one formation or two draft squads
 * and their four holding slots. ArmyOrgSelection stores the active squad
 * at 0x18C and cell at 0x19A. SquadMenu adds the previous cell at 0x19C,
 * the edit phase at 0x9A, mode at 0x182 and blocked marker at 0x10B8.
 *
 * The formation preview consults this marker before simulating an edit.
 * Check army_org_check_formation_action separately when changing placement
 * rules. It supplies messages on confirmation. Paired moves use the same
 * army_org_validate_member_move result for the marker and confirmation.
 */
#include "game/army_org.h"
#include "game/army_org_legion_projection.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/character_record.h"

extern u8 D_80190F81;
extern const s16 D_801EF7C0[][2];

u8 func_000c1578(u16 squad, u16 slot);
u8 army_org_validate_member_move(void);
u8 class_get_unit_size(int primary, int secondary);
u8 class_get_leadership(int primary, int secondary);
u8 army_org_selected_slot_has_neighbor(u8 member);
u8 army_org_previous_slot_has_neighbor(u8 member);
u8 army_org_selected_slot_has_large_neighbor(u8 member);
u8 army_org_squad_contains_member(u8 squad, u8 member, u8 slot);
s32 army_org_is_protected_member(u8 member);
s32 army_org_is_character_available(void *record);
u8 army_org_count_legion_squads(u8 legion);
s32 army_org_find_squad_legion(s32 squad);
s32 army_org_read_menu_direction(void);
void army_org_update_cursor_bob(s32 x, s32 y, s32 enabled);
void army_org_project_independent_squad(float *x, float *y, s32 index);

typedef struct {
    u8 reserved_00[0x9A];
    u8 field_9A;
    u8 reserved_9B[0xA2 - 0x9B];
    u8 field_A2;
    u8 reserved_A3[0x182 - 0xA3];
    u16 mode;
    u8 reserved_184[0x19C - 0x184];
    u16 previous_slot;
    u8 reserved_19E[0x5F8 - 0x19E];
    float x, y;
    u8 reserved_600[0x10B8 - 0x600];
    u8 marker, field_10B9;
    u8 reserved_10BA[0x10C6 - 0x10BA];
    u16 field_10C6;
    u8 reserved_10C8[0x1BD4 - 0x10C8];
    s32 menu_id;
} SquadMenu;

#define MENU ((SquadMenu *)g_army_org_workspace)
#define LIST(base) ((ArmyOrgSelection *)(base))
#define SELECTION LIST(g_army_org_workspace)
#define ACTIVE_SLOT SELECTION->formation_slot
#define ACTIVE_SQUAD SELECTION->squad
#define SELECTED_MEMBER SELECTION->member
#define MODE MENU->mode
#define MENU_ID MENU->menu_id

/* === Blocked positions === */
/*
 * Return 1 for an empty source in phase 0 or an invalid destination in
 * phase 1 of a paired move. Other phases return 0 without writing marker.
 */
s32 army_org_is_member_move_cursor_blocked(void) {
    SquadMenu *menu = MENU;
    if (menu->field_9A == 0 && func_000c1578(LIST(menu)->squad, LIST(menu)->formation_slot) == ARMY_ORG_EMPTY_SLOT) {
        return 1;
    }
    if (MENU->field_9A != 1) {
        return 0;
    }
    return army_org_validate_member_move() != 0;
}

/*
 * Return 1 when the active squad has exactly as many soldier cells as
 * the legion has other squads. Removing one would reduce capacity below
 * the current count. The local soldiers variable counts linked squads.
 */
static inline s32 last_soldier(void)
{
    s32 soldiers = army_org_count_legion_squads((u8)army_org_find_squad_legion((u8)ACTIVE_SQUAD));
    s32 remaining = soldiers - 1;
    return remaining == army_org_count_squad_soldier_slots(ACTIVE_SQUAD);
}

/*
 * Return nonzero to mark the current cell of squad unavailable. Modes
 * 1 and 2 check swaps and placement, 6 checks leader selection and 0
 * checks removal. This predicate leaves the formation unchanged.
 */
static u8 func_000c7d6c(u8 squad)
{
    SquadMenu *menu = MENU;
    s32 unavailable = 0;
    /* Shifting the workspace base by squad rows makes squads[0] the supplied squad. */
    ArmyOrgWorkspace *rows = (ArmyOrgWorkspace *)((u8 *)menu + squad * sizeof(ArmyOrgSquad));
    u8 leader = rows->squads[0].members[rows->squads[0].leader];
    u8 member = rows->squads[0].members[LIST(menu)->formation_slot];
    u8 previous = rows->squads[0].members[menu->previous_slot];
    u16 mode = menu->mode;
    CharacterRecord *record;
    u8 primary, secondary, size, previous_size, total;
    s16 selected;

    if (mode == 1 || mode == 2) {
        previous_size = 0;
        /*
         * During the second pick, previous_size describes the target occupant
         * that would move back. IDs at least 100 use character row zero here.
         */
        if (menu->field_9A == 1) {
            record = &g_player_character_records[0].record;
            if (member < PLAYER_CHARACTER_TABLE_COUNT) {
                record = &g_player_character_records[member].record;
            }
            previous_size = class_get_unit_size(record->primary_class_id, record->secondary_class_id);
        }
        /* The entrant comes from the selection, independently of the target occupant. */
        selected = (s16)SELECTED_MEMBER;
        record = &g_player_character_records[0].record;
        if (selected < PLAYER_CHARACTER_TABLE_COUNT) {
            record = &g_player_character_records[selected].record;
        }
        primary = record->primary_class_id;
        secondary = record->secondary_class_id;
        size = class_get_unit_size(primary, secondary);
        mode = MODE;
        /* The initial swap pick must contain a member. */
        if (mode == 1 && ((MENU->field_9A == 0) & (member == ARMY_ORG_EMPTY_SLOT))) {
            return ++unavailable;
        }
        /* ID zero requests soldiers. D_80190F81 is the reserve count. */
        if ((s16)SELECTED_MEMBER == 0 && !D_80190F81 && MODE == 2) {
            return ++unavailable;
        }
        /*
         * Keep a size 2 entrant clear of other occupants and any entrant
         * clear of other size 2 units. Ignore its own ID in both scans.
         */
        if (size == 2 && army_org_selected_slot_has_neighbor((u8)SELECTED_MEMBER)) {
            return ++unavailable;
        }
        if (army_org_selected_slot_has_large_neighbor((u8)SELECTED_MEMBER)) {
            return ++unavailable;
        }
        /* A displaced large unit also needs space around the old cell after the swap. */
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 1 && ((MENU->field_9A == 1) & (previous_size == 2)) && army_org_previous_slot_has_neighbor(previous)) {
            return ++unavailable;
        }
        /* Mode 2 checks for a duplicate anywhere in the nine cells. */
        if (MODE == 2 && army_org_squad_contains_member(squad, (u8)SELECTED_MEMBER, (u8)ACTIVE_SLOT)) {
            return ++unavailable;
        }
        /* This pair of workspace values requires leadership even away from the leader cell. */
        if (MODE == 2 && MENU->field_10C6 == 1 && MENU->field_10B9 == 5 && !class_get_leadership(primary, secondary)) {
            return ++unavailable;
        }
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 2 && (u8)army_org_is_protected_member(member)) {
            return ++unavailable;
        }
        /*
         * A replacement leader needs nonzero leadership. If the old occupant
         * is a character, also test the entrant for class, HP and petrification.
         */
        if (member != ARMY_ORG_EMPTY_SLOT && MODE == 2
                && ARMY_ORG_WORKSPACE->squads[squad].leader == ACTIVE_SLOT && !class_get_leadership(primary, secondary)) {
            return ++unavailable;
        }
        if (member < ARMY_ORG_SOLDIER_MEMBER_START && MODE == 2
                && ARMY_ORG_WORKSPACE->squads[ACTIVE_SQUAD].leader == ACTIVE_SLOT && !(u8)army_org_is_character_available(record)) {
            return ++unavailable;
        }
        /* Menu 9 requires leadership 2 for a replacement commander. */
        if (MENU_ID == 9 && MODE == 2 && (u8)army_org_is_legion_commander_squad((u8)ACTIVE_SQUAD)
                && ACTIVE_SLOT == ARMY_ORG_WORKSPACE->squads[squad].leader && class_get_leadership(primary, secondary) != 2) {
            return ++unavailable;
        }
        /* At capacity this blocks a commander soldier cell even for entrant ID zero. */
        if (MENU_ID == 9 && MODE == 2 && ((member != ARMY_ORG_EMPTY_SLOT) & (member >= ARMY_ORG_SOLDIER_MEMBER_START))
                && (u8)army_org_is_legion_commander_squad((u8)ACTIVE_SQUAD) && last_soldier()) {
            return ++unavailable;
        }
        mode = MODE;
        if (mode != 1) {
            /*
             * Projected cost is old total plus entrant weight less the
             * occupied target weight. A size 2 unit costs two and all others
             * cost one. Six fails even when the grid has empty cells.
             */
            total = army_org_get_squad_slot_cost(ACTIVE_SQUAD);
            total += size == 2 ? 2 : 1;
            if (member != ARMY_ORG_EMPTY_SLOT || MODE == 1) {
                /* The subtraction uses the occupant ID directly, including soldier IDs. */
                total -= class_get_unit_size(g_player_character_records[member].record.primary_class_id,
                                             g_player_character_records[member].record.secondary_class_id) == 2 ? 2 : 1;
            }
            unavailable += total >= 6;
        }
    } else if (mode == 6) {
        /* Leader selection also checks the old leader and requires an occupied cell. */
        if ((u8)army_org_is_protected_member(leader) || member == ARMY_ORG_EMPTY_SLOT || (ARMY_ORG_WORKSPACE->members[member].flags & 0x80)) {
            unavailable = 1;
        }
    } else if (mode == 0) {
        /* Removal tests the secondary class here, including the range 0x51 to 0x53. */
        u8 member_class = g_player_character_records[member].record.secondary_class_id;
        if (MENU_ID == 9) {
            if (member >= ARMY_ORG_SOLDIER_MEMBER_START) {
                if ((u8)army_org_is_legion_commander_squad((u8)LIST(menu)->squad) && last_soldier()) {
                    unavailable = 1;
                    goto done;
                }
            }
        }
        /* Lock bit 0x10 always blocks. Bit 0x80 blocks only when bit 0x02 is clear. */
        if (member == ARMY_ORG_EMPTY_SLOT || (ARMY_ORG_WORKSPACE->members[member].flags & 0x10)
                || (ARMY_ORG_WORKSPACE->members[member].flags & 0x82) == 0x80 || (u32)(member_class - 0x51) < 3) {
            unavailable++;
        }
    }
done:
    return unavailable;
}

/* === Marker updates === */
/*
 * Reset byte 0xA2 and store a boolean at 0x10B8. Squad values from
 * 0x80 up force the blocked state without a formation lookup.
 */
static inline void update_squad_marker(u8 squad)
{
    MENU->field_A2 = 0;
    if (squad >= 0x80) {
        MENU->marker = 1;
    } else {
        MENU->marker = func_000c7d6c(squad) != 0;
    }
}

/* Refresh the single squad marker for the supplied squad and active cell. */
void army_org_update_squad_slot_marker(u8 squad)
{
    update_squad_marker(squad);
}

/* Write the paired marker. Phase 0 tests occupancy and phase 1 validates the move. */
void army_org_update_member_move_marker(void) {
    SquadMenu *menu = MENU;
    u8 marker;
    if (menu->field_9A == 0 && func_000c1578(LIST(menu)->squad, LIST(menu)->formation_slot) == ARMY_ORG_EMPTY_SLOT) {
        marker = 1;
    } else if (MENU->field_9A != 1) {
        marker = 0;
    } else {
        marker = army_org_validate_member_move() != 0;
    }
    MENU->marker = marker;
}

/* === Two formations and four holding slots === */
/*
 * Move from the supplied draft squad and the active slot. Crossing a grid
 * boundary may update both indices. Play effect 2 only for a changed slot,
 * then update the marker and cursor coordinates even without input.
 */
void army_org_move_paired_formation_cursor(s32 squad)
{
    u16 previous = ACTIVE_SLOT;
    s32 direction = army_org_read_menu_direction();
    s32 x, y;
    u16 slot;

    if (direction >= 0) {
        /* Direction codes 0 and 1 change rows. Codes 2 and 3 change columns. */
        switch (direction) {
        case 0:
            if (ACTIVE_SLOT >= 9) {
                /*
                 * Holding 9 and 10 return to draft 30, 11 and 12 to draft 31.
                 * Odd slots land at cell 8 and even slots at cell 6.
                 */
                squad = ACTIVE_SQUAD = ACTIVE_SLOT < 11 ? 30 : 31;
                ACTIVE_SLOT = (ACTIVE_SLOT & 1) ? 8 : 6;
            } else if (ACTIVE_SLOT >= 3) {
                ACTIVE_SLOT -= 3;
            }
            break;
        case 1:
            if (ACTIVE_SLOT < 6) {
                ACTIVE_SLOT += 3;
            } else if (ACTIVE_SLOT < 9) {
                /*
                 * Cell 6 enters the even holding slot for this draft. Cells
                 * 7 and 8 share the odd slot, so the return route skips 7.
                 */
                if (squad == 30) {
                    s32 next = 10;
                    if (ACTIVE_SLOT >= 7) {
                        next = 9;
                    }
                    ACTIVE_SLOT = next;
                } else {
                    s32 next = 12;
                    if (ACTIVE_SLOT >= 7) {
                        next = 11;
                    }
                    ACTIVE_SLOT = next;
                }
            }
            break;
        case 2:
            /* Direction 2 decreases a holding index but increases a grid column. */
            if (ACTIVE_SLOT >= 9) {
                if (ACTIVE_SLOT >= 10) {
                    ACTIVE_SLOT--;
                }
            } else if ((u16)(ACTIVE_SLOT % 3) != direction) {
                ACTIVE_SLOT++;
            } else if (squad == 31) {
                /* Cross from column 2 of draft 31 to column 0 of draft 30 in the same row. */
                ACTIVE_SLOT -= 2;
                ACTIVE_SQUAD = squad = 30;
            }
            break;
        case 3:
            if (ACTIVE_SLOT >= 9) {
                if (ACTIVE_SLOT < 12) {
                    ACTIVE_SLOT++;
                }
            } else if ((u16)(ACTIVE_SLOT % 3) != 0) {
                ACTIVE_SLOT--;
            } else if (squad == 30) {
                /* Direction 3 crosses back from column 0 of draft 30 to column 2 of draft 31. */
                ACTIVE_SLOT += 2;
                ACTIVE_SQUAD = squad = 31;
            }
            break;
        }
        if (ACTIVE_SLOT != previous) {
            army_org_play_sound_effect(2);
        }
    }

    slot = ACTIVE_SLOT;
    if (slot < 9) {
        /* Both grids reuse the cell offsets with different screen origins. */
        const s16 *offset = D_801EF7C0[slot];
        if (squad == 30) {
            x = offset[0] + 116;
            y = offset[1] + 92;
        } else {
            x = offset[0] + 188;
            y = offset[1] + 72;
        }
    } else {
        /* Each successive holding slot shifts 36 pixels right and 10 up. */
        x = 116 + (slot - 9) * 36;
        y = 167 - (slot - 9) * 10;
    }
    {
        /* The local allowed holds the marker value. Here 1 means the cursor is blocked. */
        u8 allowed;
        if (MENU->field_9A == 0 && func_000c1578(ACTIVE_SQUAD, ACTIVE_SLOT) == ARMY_ORG_EMPTY_SLOT) {
            allowed = 1;
        } else if (MENU->field_9A != 1) {
            allowed = 0;
        } else {
            allowed = army_org_validate_member_move() != 0;
        }
        MENU->marker = allowed;
    }
    army_org_update_cursor_bob(x, y, 1);
}

/* === Single formation cursor === */
/*
 * Use the low byte of squad to refresh the marker in phase 1, in menu 11,
 * or for a mode 1 swap in menu 9. Otherwise clear it without a slot check.
 */
void army_org_refresh_formation_menu_marker(u16 squad) {
    u8 squad_index = (u8)squad;
    SquadMenu *menu = MENU;
    if (menu->field_9A == 1) {
        update_squad_marker(squad_index);
    } else if (menu->menu_id == 11 || (menu->menu_id == 9 && menu->mode == 1)) {
        update_squad_marker(squad_index);
    } else {
        MENU->marker = 0;
    }
}

/*
 * Position the single grid cursor for squad and apply the same marker
 * conditions as army_org_refresh_formation_menu_marker.
 */
static void func_000c890c(s32 squad)
{
    float anchor_x, anchor_y;
    s32 x, y;
    const s16 *offset = D_801EF7C0[ACTIVE_SLOT];

    /* Draft 30 has a fixed origin. Other formations use a projected list anchor. */
    if (squad == 30) {
        x = offset[0] + 84;
        y = offset[1] + 68;
    } else {
        /* Page 3 projects a squad directly. Other pages also need its legion slot. */
        if (SELECTION->lists[0].page == 3) {
            army_org_project_independent_squad(&anchor_x, &anchor_y, SELECTION->lists[0].cursor);
        } else {
            army_org_project_roster_legion_slot(&anchor_x, &anchor_y, SELECTION->lists[0].cursor,
                         SELECTION->legion_slot);
        }
        /* The constant offsets combine to (136, 60) before the cell offset is added. */
        x = MENU->x + 160.0f - anchor_x - 24.0f + offset[0];
        y = MENU->y + 120.0f - anchor_y - 40.0f - 20.0f + offset[1];
    }
    if (MENU->field_9A == 1) {
        update_squad_marker((u8)squad);
    } else if (MENU_ID == 11
            || (MENU_ID == 9 && MODE == 1)) {
        update_squad_marker((u8)squad);
    } else {
        MENU->marker = 0;
    }
    /* KMC keeps the screen coordinates in saved registers across this block. */
    do {
        army_org_update_cursor_bob(x, y, 1);
    } while (0);
}

/*
 * Move one cell within the three by three grid of the squad passed as
 * selection. Stop at the edges, play effect 2 on change and always
 * refresh the cursor position.
 */
void army_org_move_formation_cursor(s32 selection) {
    u16 previous = ACTIVE_SLOT;
    s32 direction = army_org_read_menu_direction();
    if (direction >= 0) {
        switch (direction) {
            case 0:
                if (ACTIVE_SLOT >= 3) {
                    ACTIVE_SLOT -= 3;
                }
                break;
            case 1:
                if (ACTIVE_SLOT < 6) {
                    ACTIVE_SLOT += 3;
                }
                break;
            case 2:
                /* Direction 2 is also the final column index. The remainder prevents row wrap. */
                if ((u16)(ACTIVE_SLOT % 3) != direction) {
                    ACTIVE_SLOT++;
                }
                break;
            case 3:
                if ((u16)(ACTIVE_SLOT % 3) != 0) {
                    ACTIVE_SLOT--;
                }
                break;
        }
        if (previous != ACTIVE_SLOT) {
            army_org_play_sound_effect(2);
        }
    }
    func_000c890c(selection);
}
