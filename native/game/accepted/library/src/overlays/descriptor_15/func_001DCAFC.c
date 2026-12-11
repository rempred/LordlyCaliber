#include "game/descriptor_15_image_scene.h"

#include "game/descriptor_15_archive.h"

u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void memset_00023780(void *destination, s32 bytes);
u32 func_001CE0C4(s32 size, u32 width);
s32 func_001DC638(Descriptor15Slot *slot);
s32 func_001DCA34(s32 index);

void func_001DCAFC(SkelCE *set, Descriptor15Transform *transforms, Descriptor15Slot **slots)
{
    s32 index;
    Descriptor15Archive *archive = resource_alloc(resource_read_header_size(0x39FAFC));

    resource_dma_read(archive, 0x39FAFC);
    D_801B8BE0 = archive;
    for (index = 0; index < set->n; index++) {
        RecCE *record;
        if (slots[index] == 0) {
            continue;
        }
        memset_00023780(slots[index], sizeof(Descriptor15Slot));
        slots[index]->draw = func_001DC638;
        record = &set->recs[index];
        if (record->h6 == 0) {
            continue;
        }
        slots[index]->transform = &transforms[index];
        slots[index]->resource = func_001DBF70(record->h6);
        slots[index]->index = *(u16 *)(record->unk0 + 2);
        slots[index]->field0C = *(u16 *)(record->unk0 + 4);
        if ((u32)index - 13 < 9 || (u32)index - 22 < 9) {
            slots[index]->left = ((u32)index - func_001DCA34(index)) * 16;
            {
                s32 edge = index + 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (edge - origin) * 16 - 1;
            }
        } else if ((u32)index - 31 < 9 || (u32)index - 40 < 9) {
            slots[index]->left = (func_001DCA34(index) - index) * 16;
            {
                s32 edge = index - 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (origin - edge) * 16 - 1;
            }
        } else if ((u32)index - 85 < 18 || (u32)index - 104 < 18 ||
                   (u32)index - 158 < 18 || (u32)index - 176 < 18) {
            slots[index]->left = (func_001DCA34(index) - index) * 8;
            {
                s32 edge = index - 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (origin - edge) * 8 - 1;
            }
        } else if ((u32)index - 49 < 18 || (u32)index - 67 < 18 ||
                   (u32)index - 122 < 18 || (u32)index - 140 < 18) {
            slots[index]->left = ((u32)index - func_001DCA34(index)) * 8;
            {
                s32 edge = index + 1;
                s32 origin = func_001DCA34(index);
                slots[index]->right = (edge - origin) * 8 - 1;
            }
        } else if (index < 13) {
            SizeCE *image = D_801B8BDC->images[*(u16 *)(record->unk0 + 2)];
            slots[index]->left = 0;
            slots[index]->right = func_001CE0C4(image->unk0[3], image->w) - 1;
        } else {
            slots[index]->left = 0;
            slots[index]->right = 0;
        }
        slots[index]->top = index;
        slots[index]->bottom = 0;
        if ((u32)index - 158 < 18) {
            slots[index]->index = D_801B8BDC->color;
        }
        {
            Descriptor15ImageScene *scene = D_801B8BDC;
            Descriptor15Slot *slot = slots[index];
            scene->slots[scene->last_slot++] = slot;
        }
    }
    resource_free(D_801B8BE0);
    D_801B8BE0 = 0;
}
