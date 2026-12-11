#include "game/army_org_selection_list.h"

void func_000b22e0(void)
{
    s32 list_index;

    for (list_index = 0; list_index < 2; list_index++) {
        ArmyOrgListWorkspace *state = (ArmyOrgListWorkspace *)g_army_org_workspace;
        ArmyOrgSelectionCursor *list = &state->selection.lists[list_index];
        if (list->active) {
            switch (list->page) {
            case 0:
            case 1:
                break;
            case 2:
                if (list->cursor >= state->army.free_members) {
                    list->cursor = state->army.free_members - 1;
                }
                list->member_cursor = list->cursor;
                state->selection.member = state->selection.member_indices[list->cursor];
                break;
            case 3:
                list->squad_cursor = list->cursor;
                state->selection.squad = state->selection.squad_indices[list->cursor];
                if (list->mode == 1) {
                    state->selection.member = state->army.squads[state->selection.squad]
                        .members[state->selection.formation_slot];
                }
                break;
            case 4:
                list->legion_cursor = list->cursor;
                state->selection.legion = state->selection.legion_indices[list->cursor];
                if (list->mode != 1) {
                    if (list->mode == 2) {
                        s32 squad = state->army.legions[state->selection.legion]
                            .squads[state->selection.legion_slot];
                        if (squad == ARMY_ORG_EMPTY_SLOT) {
                            state->selection.squad = 0x80
                                + state->selection.legion * ARMY_ORG_LEGION_SQUAD_SLOTS
                                + state->selection.legion_slot;
                        } else {
                            state->selection.squad = squad;
                        }
                    }
                } else {
                    s32 squad = state->army.legions[state->selection.legion]
                            .squads[state->selection.legion_slot];
                    if (squad == ARMY_ORG_EMPTY_SLOT) {
                        state->selection.member = squad;
                    } else {
                        state->selection.member = state->army.squads[squad]
                            .members[state->selection.formation_slot];
                    }
                }
                break;
            }
        }
    }
}
