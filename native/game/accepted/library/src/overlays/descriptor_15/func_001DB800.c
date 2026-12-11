#include "common/types.h"
#include "game/sound_channel_services.h"

extern void *D_801BA550;
extern u8 *D_801BA554;
extern s32 *D_801BA55C;
extern u16 D_800E8700, D_800E8100;
extern SoundChannel g_func_0015DF10_match, g_func_0015DF10_default, g_bgm_sound_channel;
void func_0003fd74(SoundChannel *channel, s32 duration);

typedef struct {
    s32 playing, active, selected, top, count, visible;
} ListState;

#define STATE ((ListState *)D_801BA550)

static inline void mark_changed(void)
{
    *D_801BA554 = 0;
    if (!STATE->active) func_0003fb94(&g_func_0015DF10_default, 2);
}

s32 func_001DB800(void)
{
    *D_801BA554 = 1;
    if (STATE->playing < -1) STATE->playing++;

    if (D_800E8700 & 0x400) {
        if (STATE->selected + 1 < STATE->count) {
            STATE->selected++;
            mark_changed();
            if (STATE->selected >= STATE->top + STATE->visible) STATE->top++;
        }
    } else if (D_800E8700 & 0x800) {
        if (STATE->selected != 0) {
            STATE->selected--;
            mark_changed();
            if (STATE->selected < STATE->top) STATE->top = STATE->selected;
        }
    } else if (D_800E8700 & 4) {
        if (STATE->visible < STATE->count - STATE->top) {
            STATE->top++;
            mark_changed();
        }
    } else if (D_800E8700 & 1) {
        if (STATE->top + STATE->visible < STATE->count) {
            if (STATE->top == STATE->selected) STATE->selected = STATE->top + STATE->visible;
            STATE->top = STATE->selected;
            mark_changed();
            if (STATE->selected >= STATE->count - STATE->visible) {
                STATE->selected = STATE->count - STATE->visible;
                STATE->top = STATE->selected;
            }
        }
    } else if (D_800E8700 & 2) {
        if (STATE->top != 0) {
            if (STATE->top + STATE->visible == STATE->selected + 1) STATE->selected -= STATE->visible;
            STATE->top = STATE->selected - STATE->visible + 1;
            mark_changed();
            if (STATE->selected < STATE->visible) {
                STATE->selected = STATE->visible;
                STATE->top = 0;
            }
        }
    } else if (D_800E8700 & 8) {
        if (STATE->top != 0) {
            STATE->top--;
            mark_changed();
        }
    }

    if (!STATE->active) {
        if (STATE->playing == -1 && (D_800E8100 & 0x8000)) {
            func_0003fb94(&g_func_0015DF10_match, 0);
            func_0003fb94(&g_bgm_sound_channel, D_801BA55C[STATE->selected]);
            STATE->active = 1;
            STATE->playing = STATE->selected;
        }
    } else if (D_800E8100 & 0xC000) {
        func_0003fb94(&g_func_0015DF10_match, 1);
        func_0003fd74(&g_bgm_sound_channel, 5);
        STATE->active = 0;
        STATE->playing = -6;
    }
    if (STATE->top >= STATE->count) {
        STATE->top = STATE->count ? STATE->count - 1 : 0;
    }
    {
        s32 top = STATE->top;
        if (STATE->selected < top) {
            STATE->selected = top;
        } else if (STATE->selected >= top + STATE->visible) {
            STATE->selected = top + STATE->visible - 1;
        }
    }
    return 0;
}
