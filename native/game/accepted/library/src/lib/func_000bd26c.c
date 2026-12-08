#include "game/army_org.h"

extern int func_0016B088(u8, u8, u8, u8, u8);

int func_000bd26c(int arg0)
{
    u8 values[5];
    int index;
    u8 *output;
    ArmyOrgLegion *entry;
    u8 *lookup;
    u8 item;
    int sentinel;

    index = 0;
    sentinel = 0xFF;
    output = values;
    arg0 &= 0xFFFF;
    entry = &(*(ArmyOrgWorkspace **)0x80196AF8)->legions[arg0];
    do {
        item = entry->squads[index];
        if (item != sentinel) {
            lookup = g_army_org_workspace;
            lookup += item * (s32)sizeof(ArmyOrgSquad);
            *output = ((ArmyOrgWorkspace *)lookup)->squads[0].field_1D;
        } else {
            *output = 0;
        }
        index++;
        output++;
    } while (index < 5);

    return func_0016B088(values[0], values[1], values[2], values[3],
                         values[4]) & 0xFF;
}
