#include "game/panel_constructor.h"

typedef struct { u8 field00[4]; s16 flag; } PanelOption;
extern PanelOption D_801CE900[];
extern u8 D_801939CC;
int event_flag_test(s16 flag);
void func_001F22A8(Panel *panel, s32 selection);
void *resource_alloc(u32 bytes);
void memset_00023780(void *memory, s32 size);

static inline PanelOption *enabled_option(s32 index)
{
    if (event_flag_test(D_801CE900[index].flag) && ((D_801939CC >> index) & 1))
        return &D_801CE900[index];
    return 0;
}

Panel *func_001F23CC(int kind, int x0, int y0, int x1, int y1)
{
    unsigned int index;
    int count = 0;
    int left;
    Panel *panel;

    for (index = 0; index < 6; index++)
        count += enabled_option(index) != 0;
    /* The separate left edge preserves the constructor argument schedule. */
    do { left = 99; } while (0);
    panel = func_00051eb0(kind | 0x1000, 8, func_001F22A8, x0, y0, x1, y1,
                          left, (240 - count * 14) / 2, 220, (240 - count * 14) / 2 + count * 14 + 10);
    panel->content = resource_alloc(sizeof(PanelContent));
    memset_00023780(panel->content, sizeof(PanelContent));
    panel->field22 = 0;
    return panel;
}
