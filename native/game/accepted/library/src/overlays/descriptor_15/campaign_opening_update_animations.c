/*
 * Advance the opening animation list and retire expired entries.
 * Evaluate curves and compose linked transforms within the frame range.
 */
#include "game/descriptor_15_animation_pool.h"
#include "game/descriptor_15_animation_calls.h"

void func_001D52E8(void)
{
    /* KMC reserves this space below the saved registers. */
    u8 frame_padding[24];
    Descriptor15AnimationList *list;
    Descriptor15Resources *resources;
    s32 count;
    Descriptor15Animation *animation;
    s32 index;

    (void)frame_padding;
    index = 0;
    list = DESCRIPTOR15_ANIMATIONS;
    count = list->count;
    if (count > 0) {
        do {
            animation = list->items[index];
            if (animation->resources.frame == *(s32 *)animation->resources.set + 5) {
                release_animation(animation);
            }
            list = DESCRIPTOR15_ANIMATIONS;
            count = list->count;
        } while (++index < count);
    }
    index = 0;
    list = DESCRIPTOR15_ANIMATIONS;
    count = list->count;
    if (count > 0) {
        do {
            animation = list->items[index];
            resources = &animation->resources;
            if (*(s32 *)resources->set >= resources->frame) {
                func_001CFE68(resources->frame, (CurveInput *)resources->set, resources->transforms);
                campaign_compose_linked_transforms(animation, resources->set, (MtxCE *)resources->transforms);
            }
            resources->frame++;
            list = DESCRIPTOR15_ANIMATIONS;
            count = list->count;
        } while (++index < count);
    }
}
