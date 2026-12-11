#include "game/army_org_list_cursor.h"

void func_000c8f04(s16 *selection)
{
    ArmyOrgListCursor *cursor = (ArmyOrgListCursor *)selection;
    u16 previous = cursor->first_visible;
    u8 paged = 0;

    if (!(D_800E79B0 & 0xDF00)) {
        u16 buttons = D_800E8700;
        if (buttons & 8) {
            s16 next;
            if (previous != 0) {
                next = previous - 1;
            } else {
                next = 0;
            }
            cursor->first_visible = next;
        } else if (buttons & 4) {
            cursor->first_visible = previous + cursor->visible_count <= cursor->last_index
                ? previous + 1 : previous;
        } else if (buttons & 2) {
            cursor->first_visible = previous - cursor->visible_count < 0
                ? 0 : previous - cursor->visible_count;
            paged++;
        } else if (buttons & 1) {
            if (previous + cursor->visible_count <= cursor->last_index) {
                cursor->first_visible = previous + cursor->visible_count <= cursor->last_index - cursor->visible_count
                    ? previous + cursor->visible_count : cursor->last_index - cursor->visible_count + 1;
            }
            paged++;
        }
    }
    if (cursor->first_visible > cursor->position && cursor->position >= 0) {
        cursor->position = cursor->first_visible;
    } else if (cursor->position >= cursor->first_visible + cursor->visible_count) {
        cursor->position = cursor->first_visible + cursor->visible_count - 1;
    }
    if (cursor->first_visible != (s16)previous) {
        if (paged) {
            army_org_play_sound_effect(11);
        } else {
            army_org_play_sound_effect(2);
        }
    }
}
