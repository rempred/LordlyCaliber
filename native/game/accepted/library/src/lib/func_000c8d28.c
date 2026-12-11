#include "game/army_org_list_cursor.h"

u16 func_000c8d28(s16 *selection)
{
    ArmyOrgListCursor *cursor = (ArmyOrgListCursor *)selection;
    u16 pressed = D_800E8100;
    u16 previous = cursor->position;
    u16 action = 0;

    if (pressed & 0x1000) {
        action = 3;
    } else if (pressed & 0x8000) {
        action = 1;
    } else if (pressed & 0x4000) {
        army_org_play_sound_effect(1);
        action = 2;
    } else if (D_800E8700 & 0x0800) {
        s16 next;
        if (previous != 0) {
            next = previous - 1;
        } else {
            next = 0;
        }
        cursor->position = next;
    } else if (D_800E8700 & 0x0400) {
        s16 advance = (s16)previous < cursor->last_index;
        cursor->position = advance + previous;
    }

    if (cursor->position < cursor->first_visible && cursor->position >= 0) {
        cursor->first_visible = cursor->position;
    } else if (cursor->position >= cursor->first_visible + cursor->visible_count) {
        cursor->first_visible++;
    }
    if (cursor->position != (s16)previous) {
        army_org_play_sound_effect(2);
    }
    return action;
}
