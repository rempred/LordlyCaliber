#include "game/combat_types.h"

extern void *func_800712C4(void *);
extern unsigned char *D_801CFCC0;
extern unsigned char *g_battle_class_status_immunity_table;

void battle_free_lookup_tables(void)
{
    func_800712C4(D_801CFCC0);
    D_801CFCC0 = 0;
    func_800712C4(g_battle_class_status_immunity_table);
    g_battle_class_status_immunity_table = 0;
}
