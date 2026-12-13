#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "game/map_unit.h"

typedef float f32;

#define UNIT_FIELD(type, offset) (*(type *)((u8 *)unit + (offset)))
/* Selector byte at +0x33 and four-byte pointer entries share this bank.
 * Their observed addressing assigns no entry capacity. */
extern u8 g_scenario_resource_containers[];
extern u16 D_801F36D8[];

s32 map_unit_find_nearest_reachable_target(MapUnit *unit)
{
    /* Keep the actual bank address calculation before the single list-base
       load. KMC schedules these genuine single-set inputs differently from
       the loop's walking pointer. */
    u32 selector = g_scenario_resource_containers[0x33];
    s32 field24 = UNIT_FIELD(s32, 0x24);
    u8 **entry = (u8 **)(g_scenario_resource_containers + selector * 4);
    s32 *list = UNIT_FIELD(s32 *, 0xA8);
    u8 *lookup = *entry;
    u32 byte20 = unit->field_20;

    f32 minimum;
    s32 best;
    s32 position;
    s32 index;

    if (field24 != byte20) {
        u32 offset = ((u32)field24 - 1) * 12;
        f32 dx = *(f32 *)((u32)unit + offset + 0x28) - unit->pos[0];
        f32 dz = *(f32 *)((u32)unit + offset + 0x30) - unit->pos[2];

        minimum = dx * dx + dz * dz;
    } else {
        minimum = 4050.0f;
    }

    best = -1;
    position = 0;

    /* The returned list position also indexes its actual candidate. A separate
       explicit walking pointer adds a move at the common loop entry in KMC. */
    for (index = list[position]; index != -1; index = list[position]) {
        MapUnit *target = g_map_unit_ptrs[index];

        if ((unit->flags & 0x204) == 4 && UNIT_FIELD(s32, 0x80) == index) {
            if (unit->field_20 == UNIT_FIELD(s32, 0x24)) {
                best = position;
                break;
            }
            goto next_record;
        }
        if ((target->flags & 0x31) == 0x31) {
            u32 column = lookup[target->map_cell];
            u16 *row = D_801F36D8 + ((u32)unit->unit_kind << 5);
            u16 value = row[column];

            if (value != 0xFFFF) {
                f32 dx = unit->pos[0] - target->pos[0];
                f32 dz = unit->pos[2] - target->pos[2];
                f32 distance = dx * dx + dz * dz;

                if (distance <= minimum) {
                    minimum = distance;
                    best = position;
                }
            }
        }
next_record:

        position++;
    }
    return best;
}
