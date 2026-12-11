#include "common/types.h"
typedef struct {
    u32 flags;
    u8 index, pad05[0x6B];
    s32 kind;
    u8 pad74[0x42];
    u16 counter;
} MapCounterUnit;

extern s32 D_801F0DE0;
extern u8 D_801F0E0A;
extern s32 map_unit_squad_has_item(void *, s32);
extern u8 stage_unit_increment_fatigue(u8 *);

s32 stage_unit_tick_fatigue(void *unit)
{
    MapCounterUnit *record = unit;
    u32 flags = record->flags;

    u32 step;
    s32 best = -1;
    s32 value;

    if (!(flags & 1)) return -1;
    if (flags & 0x20000) return -1;
    if (D_801F0DE0) return -1;
    if (!(flags & 0x40000) || record->index == 0x1E)
        return -1;
    step = 2;
    if (!(flags & 0x40))
        step = record->kind == 1 ? 3 : 2;
    if (map_unit_squad_has_item(record, 0x1A))
        step >>= 1;
    {
        s32 previous = record->counter;
        record->counter = step + previous;
    }
    if (record->counter > 180) {
        record->counter -= 180;
        value = stage_unit_increment_fatigue((u8 *)record);
        if (best < value)
            best = value;
    }
    if (D_801F0E0A < 6 || D_801F0E0A >= 18) {
        ++record->counter;
        if (record->counter > 180) {
            record->counter -= 180;
            value = stage_unit_increment_fatigue((u8 *)record);
            if (best < value)
                best = value;
        }
    }
    return best;
}
