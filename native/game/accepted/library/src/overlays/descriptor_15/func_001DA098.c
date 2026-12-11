#include "game/descriptor_15_image_state.h"
#include "common/types.h"

#include "game/descriptor_15_animation.h"

void bzero(void *buffer, int bytes);
void *resource_free(void *pointer);
void func_001CF9C0(void);

void func_001DA098(void)
{
    Descriptor15Resources *list;
    Descriptor15Slot **slot;
    u32 index;

    bzero(D_801B8488, 0x70800);
    list = &D_801B8490->resources;
    slot = list->slots;
    for (index = 0; index < list->set->n; index++) {
        if (slot[index] != 0) {
            resource_free(slot[index]);
            slot[index] = 0;
        }
    }
    resource_free(list->set);
    resource_free(D_801B8490);
    D_801B8490 = 0;
    resource_free(D_801B848C->images[0]);
    D_801B848C->images[0] = 0;
    resource_free(D_801B848C->images[1]);
    D_801B848C->images[1] = 0;
    func_001CF9C0();
}
