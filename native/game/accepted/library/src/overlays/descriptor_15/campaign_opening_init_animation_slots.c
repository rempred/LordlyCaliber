/*
 * Bind opening animation records to transforms and drawable slots.
 * Each populated slot gets a draw callback, archive data and a mode.
 */
#include "game/descriptor_15_animation.h"

extern u8 *D_801B81B0;
extern s32 D_801B82B0[];
void *func_001D4700(s32 index);
void bzero(void *destination, s32 length);

void func_001D4C90(SkelCE *set, Descriptor15Transform *transforms,
                   Descriptor15Slot **slots, s32 kind)
{
    u32 index;

    for (index = 0; index < set->n; index++) {
        RecCE *record;
        u16 table_index;
        if (slots[index] == 0) {
            continue;
        }
        bzero(slots[index], sizeof(Descriptor15Slot));
        slots[index]->draw = func_001D4A68;
        record = &set->recs[index];
        if (record->h6 != 0) {
            slots[index]->transform = &transforms[index];
            slots[index]->resource = func_001D4700(record->h6);
            table_index = *(u16 *)(record->unk0 + 2);
            if (table_index != 0) {
                void **entries = (void **)D_801B81B0 + table_index;
                void *address = entries[0x818 / 4];
                slots[index]->segment = address;
            }
            table_index = *(u16 *)(record->unk0 + 0);
            if (table_index != 0) {
                void **entries = (void **)D_801B81B0 + table_index;
                void *address = entries[0x820 / 4];
                slots[index]->display_list = address;
            }
            slots[index]->index = *(u16 *)(record->unk0 + 2);
            {
                s32 value = D_801B82B0[kind];
                slots[index]->field0C = value;
            }
        }
    }
}
