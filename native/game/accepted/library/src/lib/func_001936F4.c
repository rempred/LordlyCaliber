#include "game/scenario_18f100_panels.h"
#include "game/scenario_loader_draw.h"
#include "game/scenario_item_views.h"
#include "game/scenario_source_record.h"

extern s32 D_80214F4C, D_8021B2E8, D_8021B2E4, D_8021B300[2];
extern u8 D_8021B1FC, D_8021B309, D_8021B2E0, D_801F365B, D_8021B308, D_80187020;
extern u8 *D_801F3614;
extern float D_8021B2F0, D_8021B2F4, D_8021B2F8, D_8021B2FC;
extern s32 func_00194858(s32 frame, u8 reverse), func_0019498C(s32 frame, u8 reverse);
extern void func_0015239C(u32 palette);
extern void func_000E4DC8(u32 resource, s32 group, s32 index);
extern void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);

static __inline__ float frame_offset(float start, float end, s32 progress, float count)
{
    return ((end - start) * progress) / count;
}

typedef struct {
    u8 pad[0xC8];
    u8 *image, *palette;
} CursorImages;

static __inline__ void draw_corners(s32 x, s32 y, s32 cursor_inset)
{
    s32 left, right, top, bottom;
    s32 span, outer, inner;
    span = cursor_inset - 15;
    outer = cursor_inset - 20;
    inner = cursor_inset - 5;
    left = x - cursor_inset;
    right = x - span;
    top = y + outer;
    bottom = y + inner;
    func_0004cb6c(left, top, right, bottom, 16, 0, 0);
    top = y - cursor_inset;
    bottom = y - span;
    func_0004cb6c(left, top, right, bottom, 16, 16, 0);
    left = x + outer;
    right = x + inner;
    func_0004cb6c(left, top, right, bottom, 0, 16, 0);
    top = y + outer;
    bottom = y + inner;
    func_0004cb6c(left, top, right, bottom, 0, 0, 0);
}

#define SCREEN_PIXEL(n) ((s16)((u32)(n) << screen_shift) > 0 ? (s16)((u32)(n) << screen_shift) : 0)

#define CURSOR_PRODUCT(pos, step) (((s16)(pos) * (s16)(step)) >> 7)
#define POSITIVE_PART(v) ((v) > 0 ? (v) : 0)
#define NEGATIVE_PART(v) ((v) < 0 ? (v) : 0)
#define CURSOR_CLIP(pos, step) \
    ((s16)(step) < 0 ? POSITIVE_PART(CURSOR_PRODUCT(pos, step)) : NEGATIVE_PART(CURSOR_PRODUCT(pos, step)))

#define SCREEN_BITS(pixel, shift) ((u32)(pixel) << (shift))
#define CLIPPED_S(left, shift, step) \
    ((s16)SCREEN_BITS(left, shift) < 0 ? CURSOR_CLIP(SCREEN_BITS(left, shift), step) : 0)
#define CLIPPED_T(top, shift, step) \
    ((s32)SCREEN_BITS(top, shift) < 0 ? CURSOR_CLIP(SCREEN_BITS(top, shift), step) : 0)

static __inline__ void draw_cursor(s32 x, s32 y, s32 bounce, u8 facing, s32 screen_shift)
{
    s32 step_shift, offset;
    CursorImages *images;

    step_shift = 10;
    if (D_80187020) step_shift = 9;
    offset = bounce + 3;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    images = (CursorImages *)D_8018FDC0;
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(images->palette + 0x80));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(images->image + 0xAC0));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000140);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0702F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x140);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C02C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = D_800E9BA0++;
        CombatDrawCommand *origin;
        u32 high, low;
        high = (0xE4000000 | COMBAT_DRAW_FIELD(SCREEN_PIXEL(x + offset + 16), 12, 12))
             | COMBAT_DRAW_FIELD(SCREEN_PIXEL(y + 12), 0, 12);
        low = XY_WORD(SCREEN_PIXEL(x + offset), SCREEN_PIXEL(y));
        rect->first = high;
        rect->second = low;
        origin = D_800E9BA0++;
        origin->first = 0xE1000000;
        origin->second = COMBAT_DRAW_FIELD(((16 - facing * 16) << 5)
                            - CLIPPED_S(x + offset, screen_shift, 1u << step_shift), 16, 16)
                       | COMBAT_DRAW_FIELD(0 - CLIPPED_T(y, screen_shift, 1u << step_shift), 0, 16);
    }
    COMBAT_DRAW_PAIR(0xF1000000, ((u32)(u16)(1u << step_shift) << 16) | (u16)(1u << step_shift));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static __inline__ s32 adjust_x(s32 x, s32 y, float start, float end)
{
    if (start >= 120.0f) {
        float factor = (y - start) / (end - start);
        return x - (s32)(factor * 26.0f);
    } else {
        float factor = (y - end) / (start - end);
        return x - (s32)(factor * 26.0f);
    }
}

static __inline__ s32 visible_facing(s32 lower_half, u8 state)
{
    return lower_half & -(state != 6);
}

void func_001936F4(Panel *panel, s32 page)
{
    s32 side, trail, frame, x, y, screen_shift;
    s32 cursor_inset;
    u8 facing, record, slot;

    if (!PANEL_ALPHA(panel, page)) return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    ++D_80214F4C;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);

    if (D_8021B1FC == 5) {
        for (side = 0; side < 2; ++side) {
            if (!side) {
                record = D_8021B2E0;
                slot = D_8021B2E8 < D_8021B309 ? D_8021B2E8 : D_8021B2E4;
            } else {
                record = D_801F365B;
                slot = (D_8021B2E8 >= D_8021B309 ? D_8021B2E8 : D_8021B2E4) - D_8021B309;
            }
            if (!g_func_001957D0_source_records[record].field_0D[slot]) continue;
            for (trail = 2; trail >= 0; --trail) {
                frame = D_8021B300[side] - trail;
                if (frame < 0 || ((frame >= 32 - trail) & (trail != 0))) continue;
                x = func_00194858(frame, side);
                y = func_0019498C(frame, side);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | ((255 - (trail << 6)) & 255));
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                func_0015239C((u32)D_801F3614);
                COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F3614
                    + (g_func_001957D0_source_records[record].field_0D[slot] * 256 + 256)));
                COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5480400, 0);
                COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_00151F40(x, y, 0x1B);
            }
        }
    }
    for (side = 1; side >= 0; --side) {
        if (side) {
            if (D_8021B2E8 < 0) continue;
            if (D_8021B2E8 < D_8021B309) {
                x = 214; y = 22; slot = D_8021B2E8;
            } else {
                x = 24; y = 162; slot = D_8021B2E8 - D_8021B309;
            }
            cursor_inset = 6;
            if (slot < 3) { x = (x + slot * 18) + 22; y += 14; }
            else if (slot < 7) { x = (x + (slot - 3) * 18) + 14; y += 32; }
            else { x = (x + (slot - 7) * 18) + 22; y += 50; }
            func_000E4DC8(0x0218E9B4, 0, 0x1A);
            draw_corners(x, y, cursor_inset);
        } else {
            if (D_8021B1FC == 6) {
                x = D_8021B2F0 + 8.0f + ((D_8021B2F8 - D_8021B2F0) * D_8021B300[0]) / 8.0f;
                y = D_8021B2F4 + 4.0f + ((D_8021B2FC - D_8021B2F4) * D_8021B300[0]) / 8.0f;
                x = adjust_x(x, y, D_8021B2F4, D_8021B2FC);
                goto no_grid_slot;
            } else if (D_8021B1FC == 5) {
                if (D_8021B2E4 < D_8021B309) { x = 188; y = 22; slot = D_8021B2E4; }
                else { x = 24; y = 162; slot = D_8021B2E4 - D_8021B309; }
            } else {
                s32 interpolation_frames = side ? 8 : 3;
                y = D_8021B2F4 + 4.0f + frame_offset(D_8021B2F4, D_8021B2FC, D_8021B308, (float)interpolation_frames);
                x = D_8021B2F0 + 8.0f - (y < 120 ? 26.0f : 0.0f)
                    + frame_offset(D_8021B2F0, D_8021B2F8, D_8021B308, (float)interpolation_frames);
no_grid_slot:
                slot = 255;
            }
            cursor_inset = D_80214F4C < 4 ? D_80214F4C : 7 - D_80214F4C;
            if (slot != 255) {
                if (slot < 3) { x = (x + slot * 18) + 20; y += 8; }
                else if (slot < 7) { x = (x + (slot - 3) * 18) + 12; y += 26; }
                else { x = (x + (slot - 7) * 18) + 20; y += 44; }
            }
            {
                s32 lower_half = y >= 120;
                facing = lower_half;
                if (D_8021B308 == 255) facing = visible_facing(lower_half, D_8021B1FC);
            }
            screen_shift = (D_80187020 ? 3 : 0) | 2;
            draw_cursor(x, y, cursor_inset, facing, screen_shift);
        }
    }
}
