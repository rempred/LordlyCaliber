/*
 * Handle row movement, paging and scrolling in the campaign submenu.
 * Keep the selection in view and report the selected row or cancellation.
 */
#include "game/ovl_17_menus.h"
#include "game/sound_channel_services.h"

typedef struct {
    signed int first : 8;
    unsigned int visible : 8;
} __attribute__((packed)) PageRange;

typedef struct {
    s32 se[4];
} Sounds699;
extern Sounds699 D_8019C780;
extern SoundChannel D_800EB1F0;
extern u16 D_800E8100, D_800E8700, D_800E9BE4;
extern s8 D_8019C8FC, D_8019C8FD, D_8019C8FE;
extern u16 D_8019C8F6;

s32 func_0006a258(void)
{
    s32 result = -1;
    u16 input = D_800E8100;
    s32 sound = 0;

    if (input & 0x8000) {
        result = D_8019C8FC;
        sound = 3;
    } else if (input & 0x4000) {
        result = -2;
        sound = 2;
    } else {
        input = D_800E8700;
        if (input & 0x800) {
            s8 *cursor = &D_8019C8FC;
            sound = 1;
            if (--(*cursor) < 0) {
                (*cursor) = 0;
                sound = 0;
            }
            if ((*cursor) < D_8019C8FD) {
                D_8019C8FD = (*cursor);
            }
        } else if (input & 0x400) {
            s8 *cursor = &D_8019C8FC;
            sound = 1;
            if (++(*cursor) > D_8019C8F6 - 1) {
                (*cursor) = D_8019C8F6 - 1;
                sound = 0;
            }
            {
                s8 selected = *cursor;
                s8 first = D_8019C8FD;
                s8 visible = D_8019C8FE;
                if (selected - first >= visible) {
                    s8 following = selected + 1;
                    D_8019C8FD = following - visible;
                }
            }
        }
        if (D_8019C8F6 > D_8019C8FE) {
            if (!(D_800E9BE4 & 0xC00)) {
                if ((input & 1) && !(D_800E9BE4 & 2)) {
                    sound = D_8019C8FD;
                    D_8019C8FD = D_8019C8FE + sound;
                    if (D_8019C8FD > D_8019C8F6 - D_8019C8FE) {
                        D_8019C8FD = D_8019C8F6 - D_8019C8FE;
                    }
                    if (D_8019C8FC < D_8019C8FD) {
                        D_8019C8FC = D_8019C8FD;
                    }
                    sound = sound != D_8019C8FD;
                } else if ((input & 2) && !(D_800E9BE4 & 1)) {
                    PageRange *page = (PageRange *)&D_8019C8F0.first;
                    s8 rows;
                    sound = page->first;
                    rows = page->visible;
                    page->first = sound - rows;
                    if (page->first < 0) {
                        page->first = 0;
                    }
                    {
                        s8 first = page->first;
                        s32 selected = D_8019C8FC;
                        if (first + (s8)rows - 1 < selected) {
                            D_8019C8FC = first + rows - 1;
                        }
                        sound = sound != first;
                    }
                }
            }
            if (!(D_800E9BE4 & 0xC03)) {
                if ((input & 8) && !(D_800E9BE4 & 4)) {
                    s8 *cursor = &D_8019C8FD;
                    sound = 1;
                    if (--(*cursor) < 0) {
                        (*cursor) = 0;
                        sound = 0;
                    }
                    {
                        s8 selected = D_8019C8FC;
                        s8 first = *cursor;
                        s8 visible = D_8019C8FE;
                        if (selected > first + visible - 1) {
                            D_8019C8FC = first + visible - 1;
                        }
                    }
                } else if ((input & 4) && !(D_800E9BE4 & 8)) {
                    s8 *cursor = &D_8019C8FD;
                    sound = 1;
                    if (++(*cursor) > D_8019C8F6 - D_8019C8FE) {
                        (*cursor) = D_8019C8F6 - D_8019C8FE;
                        sound = 0;
                    }
                    if (D_8019C8FC < (*cursor)) {
                        D_8019C8FC = (*cursor);
                    }
                }
            }
        }
    }
    if (sound != 0) {
        Sounds699 sounds = D_8019C780;
        /* Retail reserves a 0x88-byte frame and saves s0 at sp+0x80. */
        u8 frame_padding[16];

        func_0003fb94(&D_800EB1F0, sounds.se[sound]);
    }
    return result;
}
