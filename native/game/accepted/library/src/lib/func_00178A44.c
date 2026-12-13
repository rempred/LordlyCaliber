#include "game/scenario_177ed0.h"
#include "game/scenario_panel_rect.h"
#include "game/icon_coordinate.h"
#include "common/matrix_float.h"

typedef struct {
    u8 color[3], pad, copy[3], pad2;
    s8 dir[3];
    u8 unused[5];
} ReflectLight;
typedef struct {
    ReflectLight (*lights)[2];
    void *field04;
    u8 (*matrices)[64];
} ScenarioFrame;
typedef float FloatMatrix[4][4];
typedef struct { u8 count, red, green, blue, first; } ModelParts;
typedef struct { float scale[3], rotate[3], translate[3]; } ModelPose;
extern void func_00022428(void *, ReflectLight [2], float, float, float, float, float, float, float, float, float);
extern void func_000225d0(void *, float, float, float, float, float, float, float);
extern void func_000228d0(void *, u16 *, float, float, float, float, float);
extern void func_00022e90(FloatMatrix, float, float, float);
extern void guTranslateF(FloatMatrix, float, float, float), guScaleF(FloatMatrix, float, float, float);
extern void guMtxF2L(FloatMatrix, void *), guMtxCatF(FloatMatrix, FloatMatrix, FloatMatrix);
extern void func_0015DF10(u32);
extern u16 D_800C4BE4, D_800C4C48;
extern ScenarioFrame *g_active_frame_buffers;
extern u8 D_80219EE9, D_8021CADA, D_8021CADB, D_8021CAD9, D_80219EEA, D_80219EF2;
extern s32 D_80219EE0;
extern u8 D_80219C48[], D_80219BB8[], D_80219C38[], D_80219CD0[], D_801EB1D0[];
extern u8 D_80219E8C[][2], D_80219EEC[];
extern ModelParts D_80219EBC[];
extern ModelPose D_80219D90[];
extern const double D_8021C9E8, D_8021C9F0, D_8021C9F8, D_8021CA00, D_8021CA08, D_8021CA10, D_8021CA18;

#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define MATRIX g_active_frame_buffers->matrices[D_800C4BE4]
#define USE_MATRIX(op) PAIR(op, (u32)g_active_frame_buffers->matrices[D_800C4BE4++] - 0x80000000u)
#define SEGMENT() SYNC() PAIR(0xDB060008, (u32)D_80219EE4 - 0x80000000u) SYNC()
#define RGB(parts, alpha) (((u32)(parts)->red << 24) | ((parts)->green << 16) | ((parts)->blue << 8) | (u8)(u32)(alpha))

void func_00178A44(void) {
    FloatMatrix translate, rotate, scale, model;
    u16 normalize;
    float angle, tilt, opacity;
    s32 text_y, draw_index, selection, x;
    s32 pass;
    u8 first;
    ScenarioSlot177 *slot;
    ModelParts *parts;
    if (!D_80219EE4) {
        D_80219EE9++;
        return;
    }
    if (D_8021CA88[D_8021CADA].flags & 4) {
        pass = 0;
        first = D_8021CADA ^ 1;
    } else {
        pass = 1;
        first = D_8021CADA;
    }
    slot = &D_8021CA88[first];
    if (!(slot->flags & 7) && D_80219EE0 % 72 == 0) {
        float fraction = (168 - D_801F1060[slot->unit]) / 168.0f;
        if (fraction == D_8021C9E8) func_0015DF10(0x2D0);
        else if (fraction > 0.7f) func_0015DF10(0x2D1);
        else func_0015DF10(0x2D2);
    }
    func_000225d0(MATRIX, -160, 160, -120, 120, -1000, 1000, 1);
    USE_MATRIX(0xDA380007)
    PAIR(0xDE000000, (u32)D_80219C48)
    for (; pass < 2; pass++) {
        u8 *image;
        u16 *colors;
        if (pass == 0) {
            func_0017A488(D_8021CADB);
        } else {
            func_0017A488(D_8021CAD8);
        }
        if (slot->flags & 4) {
            if (pass == 0) {
                if (slot->frame == 0) {
                    opacity = 0;
                } else {
                    opacity = (26 - slot->frame) * 255 / 26;
                }
                image = D_8021CADC[first ^ 1];
                colors = D_8021CAF0[first ^ 1];
            } else {
                opacity = slot->frame < 26 ? (26 - slot->frame) * 255 / 26 : 255.0f;
                image = D_8021CADC[first];
                colors = D_8021CAF0[first];
            }
        } else {
            image = D_8021CADC[first];
            colors = D_8021CAF0[first];
            opacity = slot->frame / 26.0f * 255.0f;
        }
        PAIR(0xFA000000, 0xA0A0A000u | (u8)(u32)opacity)
        for (draw_index = 0; draw_index < 10; draw_index++) {
            PAIR(0xFD900000, (u32)(image + draw_index * 1024))
            PAIR(0xF5900000, 0x07080000)
            PAIR(0xE6000000, 0)
            PAIR(0xF3000000, 0x071FF100)
            SYNC()
            PAIR(0xF5801000, 0x80000)
            PAIR(0xF2000000, 0x1FC03C)
            PAIR(0xFD100000, (u32)(colors + ((draw_index * 512 + D_80219EEA * 32) % 1024)))
            PAIR(0xF5100100, 0x07080050)
            PAIR(0xE6000000, 0)
            PAIR(0xF3000000, 0x071FF100)
            SYNC()
            PAIR(0xF5101100, 0x01080050)
            PAIR(0xF2000000, 0x0107C03C)
            guTranslateF(translate, 0, 0.0 - draw_index * 16, 0);
            guScaleF(scale, 1, 1.2f, 1);
            guMtxCatF(translate, scale, translate);
            guMtxF2L(translate, MATRIX);
            USE_MATRIX(0xDA380003)
            PAIR(0x01004008, (u32)D_80219BB8)
            PAIR(0xDE000000, (u32)D_80219C38)
            SYNC()
        }
        slot = &D_8021CA88[first ^ 1];
    }
    D_80219EEA = (D_80219EEA + 1) & 31;
    if (D_8021CA88[D_8021CADA].flags & 4) {
        pass = 0;
        first = D_8021CADA ^ 1;
    } else {
        pass = 1;
        first = D_8021CADA;
    }
    slot = &D_8021CA88[first];
    SEGMENT()
    func_000228d0(MATRIX, &normalize, 33, 4.0f / 3.0f, 100, 5000, 1);
    PAIR(0xDB0E0000, normalize)
    USE_MATRIX(0xDA380007)
    func_00022428(MATRIX, g_active_frame_buffers->lights[D_800C4C48], 0, 30, 400, 0, 0, 0, 0, 1, 0);
    PAIR(0xDC08000A, (u32)&g_active_frame_buffers->lights[D_800C4C48][0])
    PAIR(0xDC08030A, (u32)&g_active_frame_buffers->lights[D_800C4C48++][1])
    USE_MATRIX(0xDA380005)
    for (; pass < 2; pass++) {
        parts = &D_80219EBC[slot->unit];
        func_0017A504(slot, &angle, &tilt);
        for (selection = 0; selection < 2; selection++) {
            for (draw_index = 0; draw_index < parts->count; draw_index++) {
                u8 first_part;
                s32 index, yaw;
                guTranslateF(model, 0, 0, 0);
                guTranslateF(translate, 0, 0, 0);
                guMtxCatF(translate, model, model);
                guTranslateF(translate, slot->x, slot->y, slot->depth);
                guScaleF(scale, slot->scale, slot->scale, slot->scale);
                func_00028900(rotate, -3, 0, 1, 0);
                guMtxCatF(scale, model, model);
                guMtxCatF(translate, model, model);
                guMtxCatF(rotate, model, model);
                if (slot->intensity != 160) {
                    func_00028900(rotate, (D_80219EE0 * 5) % 360, 0, 1, 0);
                    guMtxCatF(rotate, model, model);
                }
                func_00028900(rotate, tilt, 0, 0, 1);
                guMtxCatF(rotate, model, model);
                if (slot->intensity != 160) {
                    func_00028900(rotate, -((D_80219EE0 * 5) % 360), 0, 1, 0);
                    guMtxCatF(rotate, model, model);
                }
                func_00028900(rotate, angle, 0, 1, 0);
                guMtxCatF(rotate, model, model);
                index = slot->unit;
                guScaleF(scale, D_80219D90[index].scale[0], D_80219D90[index].scale[1], D_80219D90[index].scale[2]);
                func_00022e90(rotate, D_80219D90[index].rotate[0], D_80219D90[index].rotate[1], D_80219D90[index].rotate[2]);
                guTranslateF(translate, D_80219D90[index].translate[0], D_80219D90[index].translate[1], D_80219D90[index].translate[2]);
                guMtxCatF(translate, model, model);
                guMtxCatF(rotate, model, model);
                guMtxCatF(scale, model, model);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003)
                PAIR(0xDE000000, (u32)D_80219CD0)
                if (selection == 0) {
                    PAIR(0xD9FFFFFF, 0x220004)
                } else {
                    PAIR(0xD9FFFFFF, 0x220404)
                }
                if (slot->depth < D_8021C9F0) {
                    if (slot->intensity == 160) opacity = (D_8021CA00 - slot->depth / D_8021C9F8) * slot->intensity;
                    else opacity = slot->intensity * (D_8021CA18 - slot->depth / D_8021CA08 / D_8021CA10);
                } else {
                    opacity = slot->intensity;
                }
                PAIR(0xFA000000, RGB(parts, opacity))
                first_part = parts->first;
                index = draw_index + first_part;
                yaw = (int)angle % 360;
                if ((u32)(yaw - 1) < 180) index = D_80219E8C[index][0] + first_part;
                else index = D_80219E8C[index][1] + first_part;
                SEGMENT()
                PAIR(0xDE000000, D_8021E334[index])
            }
        }
        slot = &D_8021CA88[first ^ 1];
    }
    D_80219EE0++;
    D_80219EE0 = D_80219EE0 < 360 ? D_80219EE0 : 0;
    selection = func_0017A488(D_8021CAD9);
    parts = &D_80219EBC[selection];
    slot = &D_8021CA88[D_8021CADA];
    text_y = 190;
    x = 160 - D_80219EEC[selection];
    if (slot->flags & 4) {
        if (slot->frame >= 14) opacity = (slot->frame - 13) / 13.0f * 224.0f + 31.0f;
        else opacity = (13 - slot->frame) / 13.0f * 224.0f + 31.0f;
    } else opacity = slot->frame / 26.0f * 255.0f;
    SYNC()
    PAIR(0xD7000002, 0x80008000)
    PAIR(0xFCFF97FF, 0xFF2DFEFF)
    PAIR(0xE200001C, 0x504240)
    PAIR(0xFA000000, RGB(parts, opacity))
    PAIR(0xE3001201, 0)
    PAIR(0xE3000C00, 0)
    PAIR(0xFD900000, (u32)(D_8021CAE4 + selection * 0x438))
    PAIR(0xF5900000, 0x07000000)
    PAIR(0xE6000000, 0)
    PAIR(0xF3000000, 0x0721B0E4)
    SYNC()
    PAIR(0xF5801200, 0)
    PAIR(0xF2000000, 0x23C038)
    PANEL_RECT(x, text_y, x + 144, text_y + 15, 0, 0)
    if (func_0017A428() >= 2) {
        if (slot->flags & 4) {
            if (slot->frame >= 14) {
                D_80219EF2 = (26 - slot->frame) * 2;
            } else {
                D_80219EF2 = slot->frame * 2;
            }
            D_80219EF2 |= 0x80;
        } else {
            if (D_80219EF2 & 0x80) D_80219EF2 = 0;
            else if (D_80219EF2 & 0x40) D_80219EF2++;
            else D_80219EF2--;
            if (((D_80219EF2 & 63) == 0) | ((D_80219EF2 & 63) >= 5)) D_80219EF2 ^= 0x40;
        }
        PAIR(0xDE000000, (u32)D_801EB1D0)
        PAIR(0xE200001C, 0x504240)
        PAIR(0xFC119623, 0xFF2FFFFF)
        if (!(slot->flags & 4)) { PAIR(0xFA000000, (u32)opacity | 0xFFFFFF00u) }
        stage_map_draw_icon(70 - (D_80219EF2 & 63), text_y, 36);
        stage_map_draw_icon(238 + (D_80219EF2 & 63), text_y, 37);
    }
}
