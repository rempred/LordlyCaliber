#include "game/chapter_card.h"

extern CombatDrawCommand D_80186BD0[], D_80186D90[];
extern s16 D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C;
extern void func_0004b7c0(CombatDrawCommand **, const void *, u32, u32, u32, u32,
                          u32, u32, float, float, float, float);

void func_001346F0(void *image)
{
    CombatDrawCommand *cmd;
    u32 render, texture, list, filter;
    u32 *filter_word;

    render = 0xE2001E01;
    texture = 0xE3001201;
    cmd = gTitleCardDisplayListCursor;
    list = (u32)D_80186BD0;
    filter = 0x2000;

    cmd[0].first = 0xDE000000;
    cmd[0].second = list;
    cmd[1].first = render;
    cmd[1].second = 0;
    cmd[2].first = texture;
    /* KMC barrier: preserves display-list command scheduling. */
    do {
        filter_word = &cmd[2].second;
    } while (0);
    *filter_word = filter;

    gTitleCardDisplayListCursor = cmd + 1;
    gTitleCardDisplayListCursor = cmd + 2;
    gTitleCardDisplayListCursor = cmd + 3;
    func_0004b7c0(&g_display_list_cursor, image, 0, 2, 320, 240, 40, 40,
                  D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);

    cmd = g_display_list_cursor++;
    cmd->first = 0xDE000000;
    cmd->second = (u32)D_80186D90;
}
