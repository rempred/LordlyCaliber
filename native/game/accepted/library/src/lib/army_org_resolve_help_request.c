/*
 * Choose the help point set for the active roster page and selection mode.
 * Return 0xFFFF when the member or squad selection has no applicable request.
 */
#include "game/army_org_selection_list.h"

u16 func_000c53a8(ArmyOrgSelectionCursor *menu)
{
    ArmyOrgListWorkspace *state = (ArmyOrgListWorkspace *)g_army_org_workspace;
    s32 result = 0xFFFF;

    if (((u8 *)state)[0x99]) {
        result = -((s16)state->selection.member == ARMY_ORG_EMPTY_SLOT) | 5;
    } else {
        switch (menu->mode) {
        case 0:
            switch (*(u16 *)((u8 *)state + 0x182)) {
            case 2:
                goto selected_member;
            case 3:
                if (state->selection.squad < 0x80) {
                    result = 2;
                }
                break;
            case 4:
                result = 4;
                break;
            }
            break;
        case 2:
            switch (*(u16 *)((u8 *)state + 0x182)) {
            case 2:
                goto selected_member;
            case 3:
                result = 2;
                break;
            case 4: {
                ArmyOrgLegion *legion = &state->army.legions[state->selection.legion];
                u8 *slot = (u8 *)legion + state->selection.legion_slot;
                if (slot[ARMY_ORG_OFFSETOF(ArmyOrgLegion, squads)] < 0x80) {
                    result = 2;
                }
                break;
            }
            }
            break;
        }
    }
    goto finish;

selected_member:
    result = -((s16)state->selection.member == ARMY_ORG_EMPTY_SLOT);

finish:
    return (u16)result;
}

