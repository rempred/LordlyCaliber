#ifndef OB64_DESCRIPTOR_15_ANIMATION_POOL_H
#define OB64_DESCRIPTOR_15_ANIMATION_POOL_H

#include "game/descriptor_15_animation.h"

typedef struct {
    s32 key;
    SkelCE *set;
} Descriptor15CachedSet;

typedef struct {
    u8 prefix[0x798];
    Descriptor15Animation *items[30];
    s32 count;
    Descriptor15CachedSet *sets;
    void *field818, *field81C, *field820, *field824, *field828, *field82C;
} Descriptor15AnimationList;

extern u8 *D_801B81B0;
void *resource_free(void *allocation);

#define DESCRIPTOR15_ANIMATIONS ((Descriptor15AnimationList *)D_801B81B0)

static inline void remove_animation_from_list(Descriptor15Animation *animation)
{
    u32 index;

    for (index = 0; index < (u32)DESCRIPTOR15_ANIMATIONS->count; index++) {
        if (DESCRIPTOR15_ANIMATIONS->items[index] == animation) {
            for (; index < (u32)DESCRIPTOR15_ANIMATIONS->count - 1; index++) {
                DESCRIPTOR15_ANIMATIONS->items[index] =
                    DESCRIPTOR15_ANIMATIONS->items[index + 1];
            }
            DESCRIPTOR15_ANIMATIONS->items[--DESCRIPTOR15_ANIMATIONS->count] = 0;
            return;
        }
    }
}

static inline void release_animation(Descriptor15Animation *animation)
{
    Descriptor15Resources *resources = &animation->resources;
    Descriptor15Slot **slots = resources->slots;
    Descriptor15Slot **slot;
    u32 index = 0;

    if (resources->set->n != 0) {
        slot = slots;
        do {
            if (*slot != 0) {
                resource_free((*slot)->resource);
                (*slot)->resource = 0;
                resource_free(*slot);
                *slot = 0;
            }
            slot++;
        } while (++index < resources->set->n);
    }
    resource_free(resources->allocation);
    resources->allocation = 0;
    resource_free(animation);
    remove_animation_from_list(animation);
}

#endif
