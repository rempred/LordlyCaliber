/* Primary resident event-VM service12 only. Native menu callers also use
 * IDs528..530 in the original bit accessor; its global entry stays unchanged.
 * These wrappers are linked into the permanently mapped save runtime.
 */
#include "native-services.h"
enum { NATIVE_FLAGS = 256, CUSTOM_FLAGS = 512 };
extern unsigned char lc_custom_story_flags[CUSTOM_FLAGS / 8];

int lc_event_story_flag_get(int raw_id)
{
    int id = (short)raw_id;
    unsigned int index;
    int invert = id < 0;
    if (invert) id = -id;
    if (id < NATIVE_FLAGS)
        return ((int (*)(int))lc_native_services[LC_NSVC_STORY_FLAG_GET])((short)raw_id);
    index = (unsigned int)id - NATIVE_FLAGS;
    if (index >= CUSTOM_FLAGS) return 0;
    return ((lc_custom_story_flags[index >> 3] >> (index & 7)) & 1) ^ invert;
}

void lc_event_story_flag_set(int id, int unused, int value)
{
    unsigned int index, mask;
    if ((unsigned int)id < NATIVE_FLAGS) {
        ((void (*)(int, int, int))lc_native_services[LC_NSVC_STORY_FLAG_SET])(id, unused, value);
        return;
    }
    index = (unsigned int)id - NATIVE_FLAGS;
    if (index >= CUSTOM_FLAGS) return;
    mask = 1U << (index & 7);
    lc_custom_story_flags[index >> 3] = (unsigned char)
        ((lc_custom_story_flags[index >> 3] & ~mask) | (value == 1 ? mask : 0));
}
