#include "game/descriptor_15_draw_entry.h"

s32 func_001E9D48(Descriptor15DrawEntry *entry)
{
    func_001E3BA4(entry, entry->type != 3, entry->flags & 2, 0, 0, 0);
    return 1;
}
