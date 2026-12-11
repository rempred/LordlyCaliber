#include "game/army_records.h"
void map_unit_set_squad_deployed_flag(const void *unit) {
    const u8 *bytes = unit;
    SquadRecord *s = &g_squad_records[bytes[4]];
    s->flags |= 4;
}
