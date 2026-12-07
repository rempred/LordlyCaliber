#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_slots.h"

void func_00244BB0(s16 sourceIndex, s16 targetIndex)
{
    Loader244Link *link = allocate_link();
    Loader244Slot *source = lookup_slot(sourceIndex);
    link->type = 1;
    link->target = lookup_slot(targetIndex);
    link->values = &source->field14;
}
