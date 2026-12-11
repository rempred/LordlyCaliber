#include "game/army_org_legion_projection.h"

void func_000b3830(float *x, float *y, s32 legion_index, s32 slot_index)
{
    LegionSlotOrder order = D_801EFAFC;
    s32 count = ARMY_ORG_WORKSPACE->independent_squads;
    s32 start = count ? ((count + 2) / 3) * 3 + 3 : 3;
    s32 legion = ARMY_ORG_WORKSPACE->legion_count - legion_index - 1;
    s32 slot;
    s32 position;

    if (legion < 0) {
        legion = 0;
    }
    slot = order.position[slot_index];
    if (slot == 0) {
        position = start + legion * 6 + 2;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + 36.0f + row_x + 0.5f;
            *y = row_y - column_y - 10.0f + 0.5f - 72.0f;
        }
    } else {
        s32 base_position;
        s32 adjusted;
        base_position = start + legion * 6;
        if (slot < 3) {
            base_position--;
        }
        adjusted = (slot & 1) ? base_position + 1 : base_position - 1;
        position = adjusted + slot;
        {
            float column = position / 3;
            float row = position % 3;
            float column_x, row_x, row_y, column_y;
            column_x = column * 72.0f;
            row_x = row * 30.0f;
            row_y = row * 50.0f;
            column_y = column * 20.0f;
            *x = column_x + row_x + 0.5f;
            *y = row_y - column_y + 0.5f - 72.0f;
        }
    }
}

