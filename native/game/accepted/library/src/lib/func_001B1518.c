#include "game/scenario_1a9290.h"
#include "game/scenario_item_effect.h"
#include "game/scenario_loader_draw.h"

extern u8 D_80213648[], *D_80214EAC, *D_80214A6C;
extern u8 D_80210320[];
extern ScenarioItemEffect D_80214ECE[];

#define PAIR COMBAT_DRAW_PAIR
#define CLIP4(v) (((u32)(v) * 4) & (u32)(~(s32)(s16)((u32)(v) * 4) >> 31) & 0xFFC)

#define START_LABEL_RECT(commands, texture, wrapped_x, x, y) { \
    g_display_list_cursor = (commands) + 1; \
    (commands)[0].first = 0xE7000000; \
    (commands)[0].second = 0; \
    g_display_list_cursor = (commands) + 2; \
    (commands)[1].first = (CLIP4(x + 16) << 12) | ((CLIP4(y + 7) | 0xE4000000) & 0xFF000FFFU); \
    wrapped_x = (s16)((u32)x << 2); \
    (commands)[1].second = (CLIP4(x) << 12) | CLIP4(y); \
    texture = (commands) + 2; \
    g_display_list_cursor = (commands) + 3; \
    texture->first = 0xE1000000; \
}

void func_001B1518(void)
{
    u16 item;
    s32 x, y;
    /* Eight local bytes belong to the observed 0x50-byte frame. */
    u32 frame_storage[2];
    ScenarioItemEffect *effect;
    s32 i;
    u8 texture_frame;
    u8 rows;
    if (!D_80214F68) return;
    effect = D_80214EC0;
    if (effect->enabled) {
        PAIR(0xDE000000, (u32)D_80213648);
        PAIR(0xE200001C, 0x00504240);
        PAIR(0xFC119623, 0xFF2FFFFF);
        PAIR(0xE3000C00, 0);
        item = effect->item;
        if ((u32)(item - 6) < 2U) func_00152448((u32)(D_80214EAC + 96));
        else func_00152448((u32)D_80214EAC);
        rows = func_00045440(item) == 2 ? 5 : 1;
        for (i = 0; i < rows; i++) {
            effect = &D_80214EC0[i * 2];
            if (effect->value != 0x7FFF) {
                x = (u16)effect->x;
                y = (u16)effect->y;
                texture_frame = effect->frame;
                PAIR(0xFA000000, 0xFFFFFF00 | ((u8 *)effect)[9]);
                PAIR(0xFD500000, (u32)(D_80214A6C + texture_frame * 512));
                PAIR(0xF5500000, 0x07080200);
                PAIR(0xE6000000, 0);
                PAIR(0xF3000000, 0x070FF400);
                PAIR(0xE7000000, 0);
                PAIR(0xF5400400, 0x00080200);
                PAIR(0xF2000000, 0x0007C07C);
                func_00151F40((s16)x, (s16)y, 0x4F);
            }
        }
    }
    effect = D_80214ECE;
    if (effect->enabled) {
        item = effect->item;
        if (item < 4U) {
            rows = func_00045440(item) == 2 ? 5 : 1;
            for (i = 0; i < rows; i++) {
                effect = &D_80214ECE[i * 2];
                if (effect->value != 0x7FFF) {
                    x = (u16)effect->x;
                    y = (u16)effect->y;
                    PAIR(0xE7000000, 0);
                    PAIR(0xFA000000, 0xFFFFFF00 | ((u8 *)effect)[9]);
                    func_0015394C();
                    func_00152448((u32)D_80210320);
                    func_00151318((s16)x - 1, (s16)y - 1, effect->value, 0);
                    func_00152448((u32)(D_80210320 - 32));
                    func_00151318((s16)x, (s16)y, effect->value, 0);
                }
            }
        } else if (item >= 9U) {
            x = (u16)D_80214ECE[0].x;
            y = (u16)D_80214ECE[0].y;
            PAIR(0xE7000000, 0);
            PAIR(0xFA000000, 0xFFFFFF00 | (u8)D_80214ECE[0].intensity);
            if (D_80214ECE[0].value > 0) {
                func_001520E0(D_80214EAC + 32, D_80214A6C + 0x800, 16, 77, 1);
                {
                    u32 texture_s, texture_t;
                    CombatDrawCommand *g = g_display_list_cursor;
                    CombatDrawCommand *texture;
                    s32 wrapped_x, scaled;
                    u32 origin;
                    START_LABEL_RECT(g, texture, wrapped_x, x, y);
                    texture_s = 0;
                    texture_t = (item - 9) * 224;
                    if (wrapped_x < 0) {
                        scaled = wrapped_x * 8;
                        if (scaled > 0) scaled = 0;
                        scaled = texture_s - scaled;
                        origin = (u32)scaled << 16;
                    } else {
                        origin = (u32)(u16)texture_s << 16;
                    }
                    if ((s16)y < 0) {
                        s32 clamped, mask;
                        clamped = (s32)((u32)y << 18) >> 13;
                        mask = clamped <= 0;
                        mask = -mask;
                        clamped &= mask;
                        clamped = texture_t - clamped;
                        texture->second = origin | (u16)clamped;
                    } else {
                        texture->second = origin | (u16)texture_t;
                    }
                    PAIR(0xF1000000, 0x04000400);
                    PAIR(0xE7000000, 0);
                }
                func_00151F40((s16)x, (s16)y + 7, 0x59);
            } else if (D_80214ECE[0].value < 0) {
                func_001520E0(D_80214EAC + 64, D_80214A6C + 0xA68, 32, 13, 1);
                {
                    u32 texture_s, texture_t;
                    s32 label_y, shifted_y;
                    CombatDrawCommand *g = g_display_list_cursor;
                    CombatDrawCommand *texture;
                    s32 wrapped_x, scaled;
                    u32 origin;
                    START_LABEL_RECT(g, texture, wrapped_x, x, y);
                    texture_s = (item - 18) * 512;
                    texture_t = 0;
                    if (wrapped_x < 0) {
                        scaled = wrapped_x * 8;
                        if (scaled > 0) scaled = 0;
                        scaled = texture_s - scaled;
                        origin = (u32)scaled << 16;
                    } else {
                        origin = (u32)(u16)texture_s << 16;
                    }
                    texture->second = origin;
                    shifted_y = (s32)((u32)y << 16);
                    label_y = shifted_y >> 16;
                    if (shifted_y < 0) {
                        s32 clamped, mask;
                        clamped = (s32)((u32)y << 18) >> 13;
                        mask = clamped <= 0;
                        mask = -mask;
                        clamped &= mask;
                        clamped = texture_t - clamped;
                        texture->second = origin | (u16)clamped;
                    }
                    PAIR(0xF1000000, 0x04000400);
                    PAIR(0xE7000000, 0);
                    func_00151F40((s16)x, label_y + 7, 0x5A);
                }
            }
        }
    }
}
