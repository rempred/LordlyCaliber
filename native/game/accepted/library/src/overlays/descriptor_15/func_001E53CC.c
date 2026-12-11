#include "game/descriptor_15_image_resources.h"

void *resource_free(void *pointer);
void bzero(void *, s32);

static inline void free_image(u8 *image)
{
    if (image) {
        if (image[0] == 'B' && image[1] == '5') {
            Descriptor10ResourceHeader *bank = (Descriptor10ResourceHeader *)image;
            u8 *next = *(u8 **)((u8 *)bank + 0x14);
            u32 index;
            for (index = 1; index < bank->flags; index++) {
                u8 *part = next;
                next = *(u8 **)(part + 0xC);
                resource_free(part);
            }
        }
        resource_free(image);
    }
}

void func_001E53CC(void)
{
    free_image((u8 *)D_801BA608.layers[0].image);
    free_image((u8 *)D_801BA608.layers[1].image);
    resource_free(D_801BA608.field74);
    resource_free(D_801BA608.field78);
    resource_free(D_801BA608.field7C);
    resource_free(D_801BA608.field68);
    resource_free(D_801BA608.objects);
    bzero(&D_801BA608, sizeof(D_801BA608));
}
