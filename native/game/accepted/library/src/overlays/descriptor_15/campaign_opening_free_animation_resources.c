/*
 * Release opening animations and the shared resources they use.
 * Clear the cached sets, archive and script in Descriptor15AnimationList.
 */
#include "game/descriptor_15_animation_pool.h"

void func_001D508C(void)
{
    /* KMC reserves this space below the saved registers. */
    u8 frame_padding[16];
    s32 index;
    s32 set_index;
    Descriptor15CachedSet *set;

    (void)frame_padding;
    resource_free(DESCRIPTOR15_ANIMATIONS->field824);
    DESCRIPTOR15_ANIMATIONS->field824 = 0;
    resource_free(DESCRIPTOR15_ANIMATIONS->field828);
    DESCRIPTOR15_ANIMATIONS->field828 = 0;
    resource_free(DESCRIPTOR15_ANIMATIONS->field81C);
    DESCRIPTOR15_ANIMATIONS->field81C = 0;
    resource_free(DESCRIPTOR15_ANIMATIONS->field820);
    DESCRIPTOR15_ANIMATIONS->field820 = 0;

    index = 0;
    if (DESCRIPTOR15_ANIMATIONS->count > 0) {
        do {
            Descriptor15Animation *animation = DESCRIPTOR15_ANIMATIONS->items[index];
            if (animation != 0) {
                release_animation(animation);
            }
        } while (++index < DESCRIPTOR15_ANIMATIONS->count);
    }

    resource_free(DESCRIPTOR15_ANIMATIONS->field818);
    DESCRIPTOR15_ANIMATIONS->field818 = 0;
    for (set_index = 0; set_index < 7; set_index++) {
        set = &DESCRIPTOR15_ANIMATIONS->sets[set_index];
        if (set->set != 0) {
            resource_free(set->set);
            set->set = 0;
        }
    }
    resource_free(DESCRIPTOR15_ANIMATIONS->sets);
    DESCRIPTOR15_ANIMATIONS->sets = 0;
    resource_free(DESCRIPTOR15_ANIMATIONS->field82C);
    DESCRIPTOR15_ANIMATIONS->field82C = 0;
}
