#include "game/ovl01_sprite.h"

void *resource_free(void *);

void func_000708f0(SpriteTable *table)
{
    u32 entry, frame;

    if (table) {
        for (entry = 0; entry < table->count; entry++) {
            for (frame = 0; frame < table->entries[entry].count; frame++) {
                resource_free(table->entries[entry].frames[frame]);
            }
        }
        resource_free(table);
    }
}
