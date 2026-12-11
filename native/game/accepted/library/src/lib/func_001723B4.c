#include "game/scenario_loader_171ea0.h"
#include "game/scenario_loader_draw.h"
#undef PANEL_RECT
#include "game/scenario_panel_rect.h"

typedef struct { u8 prefix[0x60]; void *label; } LabelState;
extern LabelState *D_8021AA70;
s32 func_0005148c(void *record);

static inline u32 label_width(u32 measured, u8 minimum)
{
    if ((u8)measured < minimum) {
        return minimum;
    }
    return measured;
}

void func_001723B4(Panel *panel, s32 index)
{
    s16 *slot = (s16 *)((u32)index * 2 + (u32)panel);
    s32 left, y;
    u32 width;
    u32 text_width;

    if (slot[12]) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000523b4(slot[12]);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
        COMBAT_DRAW_PAIR(0xFA000000, 0xffffff00 | ((u8 *)slot)[0x19]);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        text_width = func_0005148c(D_8021AA70->label);
        width = label_width((u8)text_width, 77);
        left = 144 - (width >> 1);
        y = 146;
        func_001520E0(D_801F36C0 + 0x520, D_801F0B90 + 0x3e28, 32, 45, 10);
        func_00151F40(left, y, 118);
        PANEL_RECT(left + 16, y + 3, left + ((u16)width + 16), y + 24, 0, 24);
        {
            s32 span = (u16)width + 16;
            func_00151F40(left + span, y, 119);
        }
        if ((u8)text_width < 77) {
            left = 160 - ((u8)text_width >> 1);
        } else {
            left += 16;
        }
        func_0004ef34(D_8021AA70->label, left, y + 6);
    }
}
