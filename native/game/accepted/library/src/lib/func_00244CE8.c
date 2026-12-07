#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_slots.h"

extern void *resource_alloc(u32 size);

void func_00244CE8(s16 sourceIndex, s16 targetIndex, s16 count)
{
    Loader244Link *link = allocate_link();
    Loader244Slot *source = lookup_slot(sourceIndex);
    Loader244Slot *target = lookup_slot(targetIndex);
    s32 size;
    link->type = 2;
    link->target = target;
    link->values = &source->field14;
    link->count = count;
    size = ((source->field18 + 1) << 3) * (u32)(s32)count;
    target->positions = resource_alloc(size);
    memset_00023780(target->positions, size);
    target->count = 0;
}
