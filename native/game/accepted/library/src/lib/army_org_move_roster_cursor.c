/*
 * Move the roster cursor among free members, independent squads and legions.
 * Update the scroll position, formation cell and legion slot.
 */
#include "game/army_org_selection_list.h"

extern u8 *army_org_find_window(s32 id);
extern const u8 data_000dc3e8[];

typedef struct {
    u8 pad_000[0x186];
    s16 first_visible;
} MemberGrid;

typedef struct {
    s8 values[5][4];
} Directions;

typedef struct {
    u8 values[5];
} FallbackSlots;

typedef struct {
    u8 pad_00[0xC8];
    Directions directions;
    FallbackSlots fallback;
} LegionNavigation;

#define MEMBER_GRID ((MemberGrid *)g_army_org_workspace)
#define SELECTION (((ArmyOrgListWorkspace *)g_army_org_workspace)->selection)
#define ARMY (*ARMY_ORG_WORKSPACE)
#define FORMATION SELECTION.formation_slot
#define SLOT SELECTION.legion_slot
#define EMPTY_LEGION_SLOT (ARMY.legions[SELECTION.legion_indices[list->cursor]].squads[SLOT] == ARMY_ORG_EMPTY_SLOT)
#define SET_PAGE(value) (list->page = (value), list->field_04 = (value))

void func_000B0BFC(s32 index, s32 direction)
{
    ArmyOrgSelectionCursor *list;
    u16 empty;
    s32 last;
    u16 slot;
    u16 formation;
    ArmyOrgSelection *selection;
    const LegionNavigation *navigation;
    Directions directions;
    FallbackSlots fallback;
    s32 move;

    if (army_org_find_window(1)) {
        return;
    }
    list = &SELECTION.lists[index];
    switch (list->field_04) {
    case 0:
        switch (direction) {
        case 1:
            list->cursor = MEMBER_GRID->first_visible;
            SET_PAGE(2);
            break;
        case 3:
            if (list->active & 0x80) {
                list->cursor = MEMBER_GRID->first_visible;
                SET_PAGE(1);
            }
            break;
        }
        break;
    case 1:
        switch (direction) {
        case 1:
            if (ARMY.free_members >= 7) {
                list->cursor = MEMBER_GRID->first_visible + 6;
            } else {
                list->cursor = MEMBER_GRID->first_visible;
            }
            SET_PAGE(2);
            break;
        case 2:
            list->cursor = MEMBER_GRID->first_visible + 6;
            SET_PAGE(0);
            break;
        }
        break;
    case 2:
        switch (direction) {
        case 0:
            if (list->cursor % 6) {
                list->cursor--;
            } else if ((list->active & 0x40) && list->cursor == MEMBER_GRID->first_visible) {
                SET_PAGE(0);
                list->cursor = 0;
            } else if (list->active & 0x80) {
                SET_PAGE(1);
                list->cursor = 0;
            }
            break;
        case 1:
            if (list->cursor < ARMY.free_members - 1 && list->cursor % 6 != 5) {
                list->cursor++;
            }
            break;
        case 2:
            if (list->cursor >= 6) {
                list->cursor -= 6;
                if (list->cursor < list->field_0E) {
                    list->field_0E -= 6;
                }
            } else if ((list->active & 4) && ARMY.independent_squads > 0) {
                if ((ARMY.independent_squads - 1) % 3 < list->cursor / 2) {
                    FORMATION = 6;
                    list->cursor = ARMY.independent_squads - 1;
                } else {
                    FORMATION = list->cursor & 1 ? 6 : 0;
                    list->cursor = (ARMY.independent_squads - 1) / 3 * 3 + list->cursor / 2;
                }
                list->field_0E = 0;
                SET_PAGE(3);
            } else if ((list->active & 8) && ARMY.legion_count > 0) {
                SLOT = list->cursor % 6 & 6;
                if (SLOT / 2 < list->cursor / 2) {
                    FORMATION = 6;
                } else {
                    FORMATION = list->cursor & 1 ? 6 : 0;
                }
                list->cursor = list->field_0E = ARMY.legion_count - 1;
                if (ARMY.legions[list->cursor].squads[SLOT] == ARMY_ORG_EMPTY_SLOT) {
                    FORMATION = 4;
                }
                SET_PAGE(4);
            }
            break;
        case 3:
            if (list->cursor + 6 < ARMY.free_members) {
                list->cursor += 6;
            } else if ((ARMY.free_members - 1) / 6 != list->cursor / 6) {
                list->cursor = ARMY.free_members - 1;
            }
            if (list->field_0E + 23 < list->cursor) {
                list->field_0E += 6;
            }
            break;
        }
        break;
    case 3:
        switch (list->mode) {
        case 0:
        case 2:
            switch (direction) {
            case 0:
                if (list->cursor % 3) {
                    list->cursor--;
                }
                break;
            case 1:
                if (list->cursor % 3 != 2 && list->cursor < ARMY.independent_squads - 1) {
                    list->cursor++;
                }
                break;
            case 3:
                if (list->cursor / 3 < (ARMY.independent_squads - 1) / 3) {
                    list->cursor = list->cursor + 3 < ARMY.independent_squads ? list->cursor + 3 : ARMY.independent_squads - 1;
                    if (list->field_0E < list->cursor) {
                        list->field_0E += 3;
                    }
                } else if ((list->active & 2) && ARMY.free_members > 0) {
                    if (list->cursor % 3 * 2 >= ARMY.free_members) {
                        list->cursor = ARMY.free_members - 1;
                    } else {
                        list->cursor = list->cursor % 3 * 2;
                    }
                    list->field_0E = 0;
                    SET_PAGE(2);
                }
                break;
            case 2:
                if (list->cursor >= 3) {
                    list->cursor -= 3;
                    if (list->cursor < list->field_0E) {
                        list->field_0E -= 3;
                    }
                } else if ((list->active & 8) && ARMY.legion_count > 0) {
                    SLOT = list->cursor % 3 * 2;
                    list->cursor = list->field_0E = ARMY.legion_count - 1;
                    SET_PAGE(4);
                }
                break;
            }
            break;
        case 1:
            switch (direction) {
            case 0:
                if (FORMATION >= 3) {
                    FORMATION -= 3;
                } else if (list->cursor % 3) {
                    FORMATION += 6;
                    list->cursor--;
                }
                break;
            case 1:
                if (FORMATION < 6) {
                    FORMATION += 3;
                } else if (list->cursor % 3 != 2 && list->cursor < ARMY.independent_squads - 1) {
                    FORMATION -= 6;
                    list->cursor++;
                }
                break;
            case 2:
                if (FORMATION % 3 != 2) {
                    FORMATION++;
                } else if (list->cursor >= 3) {
                    list->cursor -= 3;
                    if (list->cursor < list->field_0E) {
                        list->field_0E -= 3;
                    }
                    FORMATION -= 2;
                } else if ((list->active & 8) && ARMY.legion_count > 0) {
                    FORMATION -= 2;
                    SLOT = list->cursor % 3 * 2;
                    list->cursor = list->field_0E = ARMY.legion_count - 1;
                    if (EMPTY_LEGION_SLOT) {
                        FORMATION = 4;
                    }
                    SET_PAGE(4);
                }
                break;
            case 3:
                if (FORMATION % 3) {
                    FORMATION--;
                } else if (list->cursor / 3 < (ARMY.independent_squads - 1) / 3) {
                    list->cursor = list->cursor + 3 < ARMY.independent_squads ? list->cursor + 3 : ARMY.independent_squads - 1;
                    if (list->field_0E < list->cursor) {
                        list->field_0E += 3;
                    }
                    FORMATION += 2;
                } else if ((list->active & 2) && ARMY.free_members > 0) {
                    if (ARMY.free_members - 1 < list->cursor % 3 * 2 + (FORMATION / 3 == 2 ? 1 : 0)) {
                        list->cursor = ARMY.free_members - 1;
                    } else {
                        list->cursor = list->cursor % 3 * 2 + (FORMATION / 3 == 2 ? 1 : 0);
                    }
                    list->field_0E = 0;
                    SET_PAGE(2);
                }
                break;
            }
            break;
        }
        break;
    case 4:
        switch (list->mode) {
        case 0:
            switch (direction) {
            case 3:
                if (list->cursor + 1 < ARMY.legion_count) {
                    list->cursor++;
                    list->field_0E++;
                } else if ((list->active & 4) && ARMY.independent_squads > 0) {
                    list->field_0E = 0;
                    list->cursor = 0;
                    SET_PAGE(3);
                } else if ((list->active & 2) && ARMY.free_members > 0) {
                    list->field_0E = 0;
                    list->cursor = 0;
                    SET_PAGE(2);
                }
                break;
            case 2:
                if (list->cursor) {
                    list->cursor--;
                    list->field_0E++;
                }
                break;
            }
            break;
        case 1:
            empty = EMPTY_LEGION_SLOT;
            switch (direction) {
            case 0:
                if (!empty && FORMATION >= 3) {
                    FORMATION -= 3;
                    return;
                }
                if (SLOT == 0) {
                    return;
                }
                if (empty) {
                    FORMATION = 1;
                }
                if (SLOT >= 3) {
                    FORMATION += 6;
                    SLOT -= 2;
                } else {
                    FORMATION = SLOT == 1 ? 8 : 6;
                    SLOT = 0;
                }
                return;
            case 1:
                if (!empty && FORMATION < 6) {
                    FORMATION += 3;
                    return;
                }
                if (SLOT >= 3) {
                    return;
                }
                if (empty) {
                    FORMATION = 7;
                }
                if (SLOT == 0) {
                    if (FORMATION == 8) {
                        FORMATION = 0;
                        SLOT++;
                    } else {
                        FORMATION = 2;
                        SLOT = 2;
                    }
                } else {
                    FORMATION -= 6;
                    SLOT += 2;
                }
                break;
            case 2:
                if (!empty) {
                    if (FORMATION % 3 != 2) {
                        FORMATION++;
                        return;
                    }
                } else {
                    FORMATION = 5;
                }
                switch (SLOT) {
                case 0:
                    if (list->cursor) {
                        FORMATION -= 2;
                        list->cursor--;
                    }
                    break;
                case 1:
                case 3:
                    if (list->cursor) {
                        FORMATION -= 2;
                        SLOT++;
                        list->cursor--;
                    }
                    break;
                case 2:
                case 4:
                    slot = SLOT;
                    formation = FORMATION;
                    slot--;
                    formation -= 2;
                    selection = &SELECTION;
update_slots:
                    selection->formation_slot = formation;
                    selection->legion_slot = slot;
                    break;
                }
                break;
            case 3:
                if (!empty) {
                    if (FORMATION % 3) {
                        FORMATION--;
                        return;
                    }
                } else {
                    FORMATION = 3;
                }
                switch (SLOT) {
                case 1:
                case 3:
                    slot = SLOT;
                    formation = FORMATION;
                    slot++;
                    formation += 2;
                    selection = &SELECTION;
                    goto update_slots;
                case 0:
                    if (list->cursor + 1 < ARMY.legion_count) {
                        FORMATION += 2;
                        list->cursor++;
                    } else if ((list->active & 4) && ARMY.independent_squads > 0) {
                        list->cursor = 0;
                        list->field_0E = 0;
                        FORMATION += 2;
                        SET_PAGE(3);
                    } else if ((list->active & 2) && ARMY.free_members > 0) {
                        last = ARMY.free_members - 1;
                        if (FORMATION / 6 < last) {
                            last = FORMATION / 6;
                        }
                        list->cursor = last;
                        list->field_0E = 0;
                        SET_PAGE(2);
                    }
                    break;
                case 2:
                case 4:
                    if (list->cursor + 1 < ARMY.legion_count) {
                        FORMATION += 2;
                        SLOT--;
                        list->cursor++;
                    } else if ((list->active & 4) && ARMY.independent_squads > 0) {
                        if (ARMY.independent_squads - 1 < SLOT / 2) {
                            FORMATION = 8;
                            list->cursor = ARMY.independent_squads - 1;
                        } else {
                            list->cursor = SLOT / 2;
                            FORMATION += 2;
                        }
                        list->field_0E = 0;
                        SET_PAGE(3);
                    } else if ((list->active & 2) && ARMY.free_members > 0) {
                        if (ARMY.free_members - 1 < SLOT + FORMATION / 6) {
                            list->cursor = ARMY.free_members - 1;
                        } else {
                            list->cursor = SLOT + FORMATION / 6;
                        }
                        list->field_0E = 0;
                        SET_PAGE(2);
                    }
                    break;
                }
                break;
            default:
                return;
            }
            if (EMPTY_LEGION_SLOT) {
                FORMATION = 4;
            }
            break;
        case 2:
            navigation = (const LegionNavigation *)data_000dc3e8;
            directions = navigation->directions;
            fallback = navigation->fallback;
            move = directions.values[SLOT][direction];
            if (move == 100) {
                break;
            }
            if (move / 10 != 0) {
                if (move < 0) {
                    if (list->cursor) {
                        list->cursor--;
                        list->field_0E--;
                        SLOT = fallback.values[SLOT];
                    }
                } else if (list->cursor + 1 < ARMY.legion_count) {
                    list->cursor++;
                    list->field_0E++;
                    SLOT = fallback.values[SLOT];
                } else if ((list->active & 4) && ARMY.independent_squads > 0) {
                    s32 squad;
                    squad = ARMY.independent_squads - 1;
                    if (SLOT / 2 < squad) {
                        squad = SLOT / 2;
                    }
                    list->cursor = squad;
                    SET_PAGE(3);
                    list->field_0E = (u16)squad / 3 * 3;
                } else if ((list->active & 2) && ARMY.free_members > 0) {
                    last = ARMY.free_members - 1;
                    if (SLOT < last) {
                        last = SLOT;
                    }
                    list->cursor = last;
                    list->field_0E = 0;
                    SET_PAGE(2);
                }
            } else {
                SLOT = move;
            }
            break;
        }
        break;
    }
}
