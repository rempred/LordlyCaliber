#include "game/stage_map_selection.h"
#include "game/army_records.h"
typedef struct {
    u8 unk0[4];
    u8 squad;
} MapUnit12;
void func_00129918(void *unit) {
    MapUnit12 *u = unit;
    SquadRecord *s = &g_squad_records[u->squad];
    s->flags &= ~4;
}
