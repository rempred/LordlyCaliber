/*
 * Find opening sprites by selector and equipment element separately.
 * Load an empty pool entry when either lookup misses.
 */
#include "game/descriptor_15_sprite.h"
#include "game/equipment_data.h"

static inline Descriptor15Sprite *find_selector(s32 selector)
{
    s32 id = 0x25;
    Descriptor15Sprite *sprite;
    u32 i;
    Descriptor15Sprite *match;
    for (i = 0, sprite = D_801BA6F8; i < 10; i++, sprite++) {
        if (sprite->id == id && sprite->selector == selector) {
            match = sprite;
            goto finished;
        }
    }
    match = 0;
finished:
    return match;
}

static inline Descriptor15Sprite *find_element(s32 equipment)
{
    s32 id = 0x25;
    s32 element = (u8)equipment_get_element((u16)equipment);
    Descriptor15Sprite *sprite;
    u32 i;
    for (i = 0, sprite = D_801BA6F8; i < 10; i++, sprite++) {
        if (sprite->id == id && sprite->element == element)
            goto found;
    }
    sprite = 0;
found:
    return sprite;
}

void func_001D5AA8(void *first, void *second, void *fourth, void *selectors, void *equipment, s32 count)
{
    Descriptor15Sprite *found[2][10];
    u32 i;
    Descriptor15Sprite *record;
    int remaining, repeat;

    for (i = 0; i < count; i++) {
        found[0][i] = find_selector(((s32 *)selectors)[i]);
        found[1][i] = find_element(((s32 *)equipment)[i]);
        if (found[0][i] == 0 || found[1][i] == 0) {
            record = D_801BA6F8;
            remaining = 9;
            do {
                if (record->id == 0)
                    goto found_slot;
                record++;
                repeat = remaining;
                remaining--;
            } while (repeat);
found_slot:
            /* Retail waits here if all ten records were occupied. */
            do {
            } while (remaining < 0);
            record = func_001D5894(record, ((s32 *)first)[i], ((s32 *)second)[i], ((s32 *)selectors)[i], ((s32 *)fourth)[i], ((s32 *)equipment)[i]);
            if (found[0][i] == 0)
                found[0][i] = record;
            if (found[1][i] == 0)
                found[1][i] = record;
        }
    }
}
