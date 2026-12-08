#include "game/army_records.h"
void func_00129948(const void *unit) {
    const u8 *bytes = unit;
    SquadRecord *s = &g_squad_records[bytes[4]];
    s->flags |= 4;
}
