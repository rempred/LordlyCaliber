#include "game/map_unit.h"

extern int lc_movement_rule(unsigned int, unsigned int);

int func_00146094(const MapUnit *unit)
{
    return lc_movement_rule(unit->unit_kind, 1) && !(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER);
}
