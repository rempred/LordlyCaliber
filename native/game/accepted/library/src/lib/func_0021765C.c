#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"
#include "game/battle_image_record.h"

extern u8 *g_battle_scene_context;
extern u8 D_800E9C0E;
extern u8 D_801E5AC0[];
#define SETUP_DISPLAY_LIST (D_801E5AC0 + 0x30)
extern void *func_001F0A9C(s32);
extern s32 func_00201E08(s32, s32, s32);
extern s32 func_0020BF6C(void);
extern void func_00216A38(void);
#define SELECTED (g_battle_scene_context[0x6073])
#define PHASE (*(u32 *)(g_battle_scene_context + 0x1B0))
#define PALETTE_SIZE(img) func_00201E08((img)->siz, (img)->w, (img)->h)
#define LOAD_PALETTE(img, size, tile) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)(img) + ((size) + 8))); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, tile); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_0021765C(void)
{
    u32 state = (g_battle_scene_context + g_battle_scene_context[0x6072])[0x606E];
    if (((state >= 3) & (state != 9)) && state != 11) {
        BattleImageRecord *symbols = func_001F0A9C(0x3215D6);
        BattleImageRecord *border = func_001F0A9C(0x321B1C);
        BattleImageRecord *caption = func_001F0A9C(0x321288);
        s32 slot;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)SETUP_DISPLAY_LIST);
        for (slot = 0; slot < 3; slot++) {
            u32 intensity = SELECTED == slot ? 255 : 128;
            s32 slot_offset;
            COMBAT_DRAW_PAIR(0xFA000000, intensity << 24 | intensity << 16 | intensity << 8 | 255);
            LOAD_PALETTE(border, PALETTE_SIZE(border), 0x0703C000);
            slot_offset = slot * 18;
            func_001F8DDC((Size1F *)border, 0, 0, 18, 22, 133 + slot_offset, 109);
            LOAD_PALETTE(symbols, PALETTE_SIZE(symbols), 0x073FC000);
            if (func_0020BF6C()) {
                func_001F8DDC((Size1F *)symbols, slot == 0 ? 48 : slot * 16, 0, 16, 16, 134 + slot * 18, 111);
            } else {
                func_001F8DDC((Size1F *)symbols, slot * 16, 0, 16, 16, 134 + slot * 18, 111);
            }
            if (PHASE < slot + 1) {
                func_001F8DDC((Size1F *)symbols, 64, 0, 16, 16, 134 + (u32)slot * 18, 111);
            }
        }
        if (D_800E9C0E) {
            s32 y = 132;
            s32 size = PALETTE_SIZE(caption);
            s32 x;
            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
            LOAD_PALETTE(caption, size, 0x0703C000);
            x = 142 + SELECTED * 18 - caption->w / 2;
            if (func_0020BF6C()) {
                func_001F8DDC((Size1F *)caption, 0, SELECTED ? SELECTED * 13 : 39,
                              caption->w, 13, x, y);
            } else {
                func_001F8DDC((Size1F *)caption, 0, SELECTED * 13, caption->w, 13, x, y);
            }
        }
    }
    func_00216A38();
}
