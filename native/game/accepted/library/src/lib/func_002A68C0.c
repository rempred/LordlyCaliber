#include "game/loader_scene.h"
#include "game/cutscene_panels.h"
#include "game/sound_channel.h"
void func_0003fb94(SoundChannel *channel, s32 id);
void func_00052284(Panel *panel);
extern SoundChannel D_800EB1F0;
extern u16 D_800E8100, D_800E8700;
extern u8 D_80238AA0[][0x29];
typedef struct { void *data; u8 value; u8 pad[3]; } Option;
extern Option D_80239064[];
extern u8 D_80193C12;
extern void *D_8018F51C;
void *resource_alloc(u32 size);
void bzero(void *memory, s32 size);

s32 func_002A68C0(Panel *panel, PanelSlot *slot)
{
    PanelContent *content = panel->content;
    s32 result = -1;
    u8 category = content->field5F4;
    s16 count = (-(category != 7) & 6) | 4;
    s8 wrap = count;
    u16 buttons;
    switch (content->field5F0) {
    case 6:
        if (panel->field18 != 0xFF) break;
        buttons = D_800E8100;
        if (buttons & 0x8000) {
            if (category == 7) {
                D_80193C12 = D_80239064[(s8)panel->field22].value;
                D_8018F51C = D_80239064[(s8)panel->field22].data;
            } else {
                u8 *totals = *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4);
                u8 *option;
                if (!totals) {
                    totals = resource_alloc(5);
                    *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4) = totals;
                    bzero(totals, 5);
                }
                option = D_80238AA0[content->field5F4 * 6 + (s8)panel->field22];
                totals[0] += option[0x24];
                totals[1] += option[0x25];
                totals[2] += option[0x26];
                totals[3] += option[0x27];
                totals[4] += option[0x28];
                D_8018F51C = option;
            }
            func_0003fb94(&D_800EB1F0, 3);
            result = 0;
            content->field5F0 = 3;
        } else if (buttons & 0x4000) {
            func_0003fb94(&D_800EB1F0, 1);
        } else if (D_800E8700 & 0x800) {
            func_0003fb94(&D_800EB1F0, 2);
            {
                s8 moved = --panel->field22;
                if (moved < 0) panel->field22 = wrap + moved;
            }
        } else if (D_800E8700 & 0x400) {
            func_0003fb94(&D_800EB1F0, 2);
            if ((s8)++panel->field22 >= count) panel->field22 -= wrap;
        }
        break;
    case 3:
        func_00052284(panel);
        content->field5F0++;
        break;
    }
    return result;
}
