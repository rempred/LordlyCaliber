#include "game/descriptor_15_animation.h"
#include "common/bcopy.h"

void *func_001CEBE0(s32 archive, s32 index, s32 *size);
void bzero(void *destination, s32 length);
void *resource_free(void *allocation);

void func_001D9D8C(SkelCE *set, Descriptor15Transform *transforms,
                   Descriptor15Slot **slots)
{
    u32 index;
    u32 resource_count = 0;
    s32 size;

    for (index = 0; index < set->n; index++) {
        RecCE *record;
        if (slots[index] != 0) {
            bzero(slots[index], sizeof(Descriptor15Slot));
            slots[index]->draw = func_001D99DC;
            record = &set->recs[index];
            if (record->h6 != 0) {
                void *source;
                slots[index]->transform = &transforms[index];
                source = func_001CEBE0(0x32CA42, record->h6, &size);
                slots[index]->resource = (void *)(0x80026C00u + resource_count * 0x960);
                memcpy(source, slots[index]->resource, size);
                resource_free(source);
                slots[index]->index = *(u16 *)(record->unk0 + 2);
                slots[index]->field0C = *(u16 *)(record->unk0 + 4);
                slots[index]->left = 0;
                slots[index]->right = slots[index]->left + 31;
                slots[index]->top = 0;
                slots[index]->bottom = slots[index]->top + 31;
                resource_count++;
            }
        }
    }
}
