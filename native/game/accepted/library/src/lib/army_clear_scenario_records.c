#include "game/army_records.h"

extern u8 g_scenario_character_records[][0x34];
extern u16 D_801953F4[];
extern void bzero(void *p, s32 n);
/* Clear transient character rows, special-slot values and related deployment entries. */
void army_clear_scenario_records(void) {
    s16 index;
    for (index = 1; index < 99; index++) {
        bzero(g_scenario_character_records[index], 0x34);
    }
    for (index = 0; index < 120; index++) {
        D_801953F4[index] = 0;
    }
    for (index = 30; index < 50; index++) {
        bzero(&g_squad_records[index], sizeof(SquadRecord));
    }
    for (index = 0; index < 10; index++) {
        if (g_legion_records[index].flags & 0x80) {
            bzero(&g_legion_records[index], sizeof(LegionRecord));
        }
    }
}
