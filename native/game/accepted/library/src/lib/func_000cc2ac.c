#include "game/army_org.h"
#include "game/army_org_list_cursor.h"

u16 func_000bc464(u16 category);

static inline void save_category_cursor(ArmyOrgListCursor *cursor)
{
    army_org_play_sound_effect(2);
    g_army_org_workspace[0x9A] = 1;
    (g_army_org_workspace + g_army_org_workspace[0x9D])[0x1DF6] = cursor->position;
    (g_army_org_workspace + g_army_org_workspace[0x9D])[0x1DEE] = cursor->first_visible;
}

void func_000cc2ac(s32 direction)
{
    ArmyOrgListCursor *cursor = (ArmyOrgListCursor *)(g_army_org_workspace + 0x1BDA);
    u8 *category_state;
    u8 *workspace;

    if (direction == -1) {
        save_category_cursor(cursor);
        do {
            u8 *source = g_army_org_workspace;
            u8 category = source[0x9D];
            if (category == 0) {
                category = 7;
            } else {
                category--;
            }
            source[0x9D] = category;
            workspace = g_army_org_workspace;
            category_state = workspace + workspace[0x9D];
        } while (!category_state[0x1E00]);
    } else if (direction == 1) {
        save_category_cursor(cursor);
        do {
            g_army_org_workspace[0x9D] = (g_army_org_workspace[0x9D] + 1) % 8;
            workspace = g_army_org_workspace;
            category_state = workspace + workspace[0x9D];
        } while (!category_state[0x1E00]);
    } else {
        return;
    }
    cursor->position = category_state[0x1DF6];
    cursor->first_visible = (workspace + workspace[0x9D])[0x1DEE];
    ARMY_ORG_WORKSPACE->field_1DED = func_000bc464((workspace + workspace[0x9D])[0x1E00] - 1);
    cursor->last_index = ARMY_ORG_WORKSPACE->field_1DED - 1;
}
