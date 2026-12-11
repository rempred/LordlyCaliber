#include "game/descriptor_15_tasks.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 *text;
    s16 x, y;
    u8 field08, alpha, kind, flags;
} Descriptor15DrawEntry;

extern u8 D_801B94C0[];

void func_001E1E78(Descriptor15Task *task)
{
    struct { u8 pad[8]; Descriptor15DrawEntry *entries; } *draw = (void *)((u8 *)task + 0x18);
    s16 index;
    if (task != 0) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B94C0);
        for (index = 0; index < 20; index++) {
            Descriptor15DrawEntry *entry = &draw->entries[index];
            if (entry->flags & 1) {
                COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | entry->alpha);
                if (entry->kind == 1) {
                    func_001E1A48(entry->text, entry->x, entry->y);
                } else if (entry->kind == 2) {
                    func_001E120C(entry->text, entry->x, entry->y);
                } else if (entry->kind != 0) {
                    func_001E1C50(entry->kind, entry->x, entry->y);
                }
            }
        }
    }
}
