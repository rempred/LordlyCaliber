#include "game/battle_scene_units.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_pose_record.h"

typedef unsigned char u8;
typedef struct DrawImage {
    u16 tag;
    union {
        u16 value;
        struct { u8 kind, format; } bytes;
    } type;
    u16 width, height;
} DrawImage;
typedef union DrawMatrix {
    u32 words[16];
    double alignment;
} DrawMatrix;

extern short D_80220E70, D_80220E72, D_80220E74;
extern int D_801CEAB0;
extern DrawMatrix *D_801969B0;
extern CombatDrawVertex *D_80197178;
extern CombatDrawCommand D_801CEB10[], D_801CEB20[];
extern void guTranslate(DrawMatrix *, float, float, float);
extern void guScale(DrawMatrix *, float, float, float);
extern u32 func_00201E38(int, u32);
extern u32 func_00201E9C(int, u32);
extern u8 func_00205794(void);
extern void *func_00206888(int, CombatPoseIndexedRecord *, u32, u8 *);
#define PAIR COMBAT_DRAW_PAIR
#define FIELD COMBAT_DRAW_FIELD
#define VERTEX_CURSOR D_80197178

void func_001FDEC8(u8 *unit, u8 *tint)
{
    CombatPoseIndexedRecord decoded;
    int index;
    Func001F0E64Record *pose;
    int poseId;
    int red, green, blue, alpha;
    CombatDrawCommand *state;
    int stride, top, flags, capacity, accumulated;
    u8 *image;
    DrawImage *header, *companion;
    int left, right, leftU, rightU;
    int strip, row;
    int remaining;
    int nextAccumulated, nextNormalRow, nextRow, nextRemaining;

    pose = &((BattleSceneUnit *)unit)->pose;
    poseId = (short)pose->field_0A;
    state = 0;
    red = D_80220E70;
    green = D_80220E72;
    blue = D_80220E74;
    alpha = 255;
    if (tint) {
        red = red * tint[0] / 255;
        green = green * tint[1] / 255;
        blue = blue * tint[2] / 255;
        alpha = alpha * tint[3] / 255;
    }
    {
        CombatDrawCommand *cmd;
        BattleSceneUnit *record = (BattleSceneUnit *)unit;
        int x, y;
        float translateX, translateY;
        cmd = g_display_list_cursor;
        cmd->first = 0xE7000000;
        cmd->second = 0;
        g_display_list_cursor = cmd + 1;
        x = record->position[0];
        y = record->position[1];
        translateX = x + (short)record->pose.field_0C;
        translateY = y + (short)record->pose.field_0E;
        guTranslate(D_801969B0, translateX, translateY,
                    record->position[2] + (short)record->pose.field_10);
    }
    PAIR(0xDA380000, (u32)D_801969B0++);
    for (index = 0; ; index++) {
        if (!func_00205608(pose->field_00, poseId, index, &decoded.record)) {
            break;
        }
        companion = 0;
        image = func_00206888(pose->field_00, &decoded, ((BattleSceneUnit *)unit)->variant, 0);
        if (!image) {
            /* Retail spins when the pose has no image. */
            for (;;) {}
        }
        if (image[2] == 4) {
            if (D_801CEAB0 == 47 || D_801CEAB0 == 48) {
                red = green = blue = 0;
            }
            if (func_00205794() & 1) {
                red = 255;
                green = 200;
                blue = 130;
                if (tint) {
                    red = tint[0] * red / 255;
                    green = tint[1] * green / 255;
                    blue = tint[2] * blue / 255;
                    alpha = alpha * tint[3] / 255;
                }
            }
        }
        header = (DrawImage *)image;
        stride = func_00201E38(header->type.bytes.format, header->width);
        if (header->type.value == 2) {
            companion = (DrawImage *)((image + 8) + stride * header->height);
            capacity = 4096 / (int)(stride + func_00201E38(companion->type.bytes.format, companion->width));
            if (state != D_801CEB10) {
                state = D_801CEB10;
                PAIR(0xDE000000, (u32)state);
            }
        } else {
            capacity = 4096 / stride;
            if (state != D_801CEB20) {
                state = D_801CEB20;
                PAIR(0xDE000000, (u32)state);
            }
        }
        alpha = alpha * pose->field_12[index] / 255;
        PAIR(0xFA000000, FIELD(red, 24, 8) | FIELD(green, 16, 8) | FIELD(blue, 8, 8) | (alpha & 255));
        remaining = header->height;
        left = decoded.record.field_04;
        top = -decoded.record.field_08;
        right = decoded.record.field_0C + left;
        flags = decoded.record.field_14;
        if (flags & 1) {
            leftU = decoded.record.field_0C - 1;
            rightU = 0;
        } else {
            leftU = 0;
            rightU = decoded.record.field_0C - 1;
        }
        accumulated = 0;
        guScale(D_801969B0, decoded.record.field_18, decoded.record.field_1C, 1.0f);
        PAIR(0xDA380000, (u32)D_801969B0++);
        strip = capacity;
        if (remaining < strip) strip = remaining;
        if (!(flags & 2)) row = 0;
        else row = remaining - strip;
        do {
            if (!(flags & 2)) {
                int y = top - accumulated;
                int bottomY, nextY;
                func_002103EC(VERTEX_CURSOR, (short)left, (short)y, (short)leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 1, (short)(right - 1), (short)y, (short)rightU, (short)row);
                nextY = y + 1;
                bottomY = (short)(nextY - strip);

                func_002103EC(VERTEX_CURSOR + 2, (short)left, bottomY, (short)leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 3, (short)(right - 1), bottomY, (short)rightU, (short)(row + strip - 1));
            } else {
                int y = top - accumulated;
                int bottomY, nextY;

                func_002103EC(VERTEX_CURSOR, (short)left, (short)y, (short)leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 1, (short)(right - 1), (short)y, (short)rightU, (short)(row + strip - 1));
                nextY = y + 1;
                bottomY = (short)(nextY - strip);

                func_002103EC(VERTEX_CURSOR + 2, (short)left, bottomY, (short)leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 3, (short)(right - 1), bottomY, (short)rightU, (short)row);
            }

            PAIR(0x01004008, (u32)VERTEX_CURSOR);
            VERTEX_CURSOR += 4;

            if (!companion) {
                func_001FCB28(image + 8, header->type.bytes.kind, header->type.bytes.format,
                              func_00201E9C(header->type.bytes.format, header->width), strip, 0, row,
                              header->width - 1, row + strip - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                PAIR(0xFD100000 | FIELD(func_00201E9C(header->type.bytes.format, header->width) - 1, 0, 12),
                     (u32)(image + 8));
                PAIR(0xF5100000 | FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | FIELD((u32)row << 2, 0, 12),
                     0x07000000 | FIELD((u32)(header->width - 1) << 2, 12, 12) | FIELD((u32)(row + strip - 1) << 2, 0, 12));
                PAIR(0xE7000000, 0);
                PAIR(0xF5100000 | FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                PAIR(0xF2000000 | FIELD((u32)row << 2, 0, 12),
                     FIELD((u32)(header->width - 1) << 2, 12, 12) | FIELD((u32)(row + strip - 1) << 2, 0, 12));

                func_001FD56C(companion + 1, (capacity * stride) / 8, 1, companion->type.bytes.kind,
                              companion->type.bytes.format, func_00201E9C(companion->type.bytes.format, companion->width),
                              companion->height, 0, row, companion->width - 1, row + strip - 1,
                              0, 0, 0, 0, 0, 0, 0);
            }
            PAIR(0x06000602, 0x00000406);
            /* Consecutive strips share one texture row. */
            nextAccumulated = accumulated - 1;
            accumulated = nextAccumulated + strip;
            if (!(flags & 2)) {
                nextNormalRow = row - 1;
                row = nextNormalRow + strip;
            } else {
                nextRow = row + 1;
                nextRow -= strip;
                row = nextRow < 0 ? 0 : nextRow;
            }
            nextRemaining = remaining + 1;
            remaining = nextRemaining - strip;
            if (remaining < 2) {
                break;
            }
            if (strip >= remaining) {
                strip = remaining;
            }
        } while (1);
        PAIR(0xD8380002, 0x40);
    }
    PAIR(0xD8380002, 0x40);
}
