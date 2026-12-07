#include "game/cold_boot_loader_79730.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB240;

extern u16 D_800E8100, D_800E8700;

s32 func_0007d0a0(LoaderSelection *list)
{
    u32 previous = (u16)list->selection;
    u16 next;
    s32 action = 0;

    if (D_800E8100 & 0x1000) {
        action = 3;
    } else if (D_800E8100 & 0x8000) {
        action = 1;
    } else if (D_800E8100 & 0x4000) {
        func_0003fb94(&D_800EB240, 1);
        action = 2;
    } else if (D_800E8700 & 0x800) {
        next = previous ? previous - 1 : 0;
        goto update_selection;
    } else if (D_800E8700 & 0x400) {
        next = ((s16)previous < list->last) + previous;
update_selection:
        list->selection = next;
    }

    if (list->selection < list->first && list->selection >= 0) {
        list->first = list->selection;
    } else if (list->selection >= list->first + list->visible) {
        list->first++;
    }
    if (list->selection != (s16)previous) {
        func_0003fb94(&D_800EB240, 2);
    }
    return action;
}
