#include "game/battle_roster_types.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_pose_record.h"

typedef unsigned char u8;
typedef signed short s16;
typedef struct SceneActor SceneActor;
typedef int (*DrawActor)(SceneActor *, u8, u8);
struct SceneActor {
    u8 channels[16], deltas[16], pad20[0xC0];
    DrawActor draw;
    int slot, sourceArt, ownerContext, record, delay, frame;
    u8 padFC[8];
    float scale[3], rotation[3], x, y, z;
    int field128, field12C;
    float field130;
    s16 state, previousState, animation, field13A;
    u8 opacity, alternate, field13E, facing, nextFacing, field141;
    u8 color[3], flags, selector, unitIndex;
};

typedef union { u32 words[16]; double alignment; } DrawMatrix;
typedef struct {
    u16 tag;
    union { u16 type; struct { u8 kind, format; } fields; } spec;
    u16 width, height;
} DrawImage;
typedef struct { u8 pad0[0x1C4]; BattleRosterRecord rows[0]; } Resident;
extern Resident *g_battle_scene_context;
/* The class scale shares a retail pool with the neighboring command switch table. */
extern const double D_80239300;
extern short D_80220E70, D_80220E72, D_80220E74;
extern DrawMatrix *D_801969B0;
extern CombatDrawVertex *D_80197178;
/* The ordinary and combat decoders write the same pose layout. The ordinary
 * declaration follows the KeyOut2A3 type used by func_002A3030. */
typedef struct {
    int a, b, c, d, e, f;
    float sx, sy;
    u8 index;
} KeyOut2A3;
typedef union {
    KeyOut2A3 ordinary;
    CombatPoseIndexedRecord combat;
} LayerPose;

extern int func_002A3030(int, int, u32, int, KeyOut2A3 *);
extern void *func_002A2718(int, u32 *, u8 *, int, u8);
extern int func_00205484(int, int, int, int, int, u32, CombatPoseIndexedRecord *);
extern u16 func_0020C448(void *);
extern u8 class_get_unit_size(int, int);
extern u32 func_00201E38(int, u32);
extern u32 func_00201E9C(int, u32);
extern void guScale(DrawMatrix *, float, float, float);

#define WIDTH(img) func_00201E9C((img)->spec.fields.format, (img)->width)
#define FIELD COMBAT_DRAW_FIELD
#define PAIR COMBAT_DRAW_PAIR

int func_0029EAFC(SceneActor *actor, u8 alpha, u8 useOpacity)
{
    LayerPose decoded;
    short rgb[3];
    int index, frame, sourceArt, sequence;
    short factor;
    int layerAlpha;
    DrawImage *image, *companion;
    int u0, u1, strip, row;
    int nextAccumulated, nextRow, nextRemaining;
    int xStart, xEnd;

    frame = actor->frame;
    sourceArt = actor->sourceArt;
    sequence = actor->field13A;
    if (useOpacity == 1) factor = alpha * actor->opacity / 255;
    else factor = alpha;

    /* Keep strip state local to the draw loop so KMC preserves its spill layout. */
    {
        int stride, remaining, top, flags, capacity, accumulated;
        u8 *pixels;
        for (index = 0; index < 0xFFFFFF; index++) {
            companion = 0;
            if (actor->alternate == 0) {
                if (!func_002A3030(sourceArt, frame, index, actor->selector, &decoded.ordinary)) return 0;
                pixels = func_002A2718(sourceArt, (u32 *)&decoded.ordinary.a, 0, actor->slot, actor->selector);
            } else {
                if (!func_00205484(sourceArt, actor->ownerContext, actor->selector,
                                   sequence, frame, index, &decoded.combat)) return 0;
                pixels = func_00206340(sourceArt, actor->ownerContext, &decoded.combat, sequence,
                                      actor->selector, func_0020C448(&g_battle_scene_context->rows[actor->unitIndex]), 0);
            }
            layerAlpha = factor;
            if (actor->channels[index] != 255) layerAlpha = layerAlpha * actor->channels[index] / 255;
            if (D_80220E70 != 255) {
                rgb[0] = actor->color[0];
                rgb[1] = actor->color[1];
                rgb[2] = actor->color[2];
                rgb[0] = rgb[0] * D_80220E70 / 255;
                rgb[1] = rgb[1] * D_80220E72 / 255;
                rgb[2] = rgb[2] * D_80220E74 / 255;
                PAIR(0xFA000000, FIELD(rgb[0],24,8) | FIELD(rgb[1],16,8) |
                     FIELD(rgb[2],8,8) | (layerAlpha & 255));
            } else {
                PAIR(0xFA000000, FIELD(actor->color[0],24,8) | FIELD(actor->color[1],16,8) |
                     FIELD(actor->color[2],8,8) | (layerAlpha & 255));
            }

            image = (DrawImage *)pixels;
            stride = func_00201E38(image->spec.fields.format, image->width);
            PAIR(0xE7000000, 0);
            if (image->spec.type == 2) {
                companion = (DrawImage *)((u8 *)(pixels + 8) + stride * image->height);
                capacity = 4096 / (int)(stride + func_00201E38(companion->spec.fields.format, companion->width));
            } else {
                capacity = 4096 / stride;
                PAIR(0xFC62FE03, 0x1F0CF3FD);
            }

            remaining = image->height;
            xStart = decoded.combat.record.field_04;
            top = -decoded.combat.record.field_08;
            xEnd = decoded.combat.record.field_0C + xStart;
            if (actor->alternate && class_get_unit_size((u8)actor->sourceArt, (u8)actor->ownerContext) == 2) {
                decoded.combat.record.field_18 *= D_80239300;
                decoded.combat.record.field_1C *= D_80239300;
            }
            flags = decoded.combat.record.field_14;
            if (flags & 1) {
                u0 = decoded.combat.record.field_0C - 1;
                u1 = 0;
            } else {
                u0 = 0;
                u1 = decoded.combat.record.field_0C - 1;
            }
            accumulated = 0;
            guScale(D_801969B0, decoded.combat.record.field_18, decoded.combat.record.field_1C, 1.0f);
            PAIR(0xDA380000, (u32)D_801969B0++);
            strip = capacity;
            if (remaining < strip) strip = remaining;
            row = 0;
            if (flags & 2) row = remaining - strip;
            for (;;) {
                if (!(flags & 2)) {
                    int y = top - accumulated;
                    int bottomY, nextY;
                    func_002103EC(D_80197178, (short)xStart, (short)y, (short)u0, (short)row);
                    func_002103EC(D_80197178 + 1, (short)(xEnd - 1), (short)y, (short)u1, (short)row);
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(D_80197178 + 2, (short)xStart, bottomY, (short)u0, (short)(row + strip - 1));
                    func_002103EC(D_80197178 + 3, (short)(xEnd - 1), bottomY, (short)u1, (short)(row + strip - 1));
                } else {
                    int y = top - accumulated;
                    int bottomY, nextY;

                    func_002103EC(D_80197178, (short)xStart, (short)y, (short)u0, (short)(row + strip - 1));
                    func_002103EC(D_80197178 + 1, (short)(xEnd - 1), (short)y, (short)u1, (short)(row + strip - 1));
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(D_80197178 + 2, (short)xStart, bottomY, (short)u0, (short)row);
                    func_002103EC(D_80197178 + 3, (short)(xEnd - 1), bottomY, (short)u1, (short)row);
                }

                PAIR(0x01004008, (u32)D_80197178);
                D_80197178 += 4;
                if (!companion) {
                    int width = WIDTH(image);
                    func_001FCB28(pixels + 8, image->spec.fields.kind, image->spec.fields.format,
                                  width, strip, 0, row, WIDTH(image) - 1, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                } else {
                    int width = WIDTH(companion);
                    int end = WIDTH(companion) - 1;
                    func_001FD56C(companion + 1, capacity * stride / 8, 0,
                                  companion->spec.fields.kind, companion->spec.fields.format,
                                  width, companion->height, 0, row, end, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                    PAIR(0xFD100000 | FIELD(WIDTH(image) - 1, 0, 12), (u32)(pixels + 8));
                    PAIR(0xF5100000 | FIELD((WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | FIELD(row * 4, 0, 12),
                         FIELD((WIDTH(image) - 1) * 4, 12, 12) | 0x07000000 | FIELD((row + strip - 1) * 4, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5100000 | FIELD((WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x01000000);
                    PAIR(0xF2000000 | FIELD(row * 4, 0, 12),
                         FIELD((WIDTH(image) - 1) * 4, 12, 12) | 0x01000000 | FIELD((row + strip - 1) * 4, 0, 12));
                }
                PAIR(0x06000602, 0x00000406);
                nextAccumulated = accumulated - 1;
                accumulated = nextAccumulated + strip;
                if (!(flags & 2)) {
                    nextRow = row - 1;
                    row = nextRow + strip;
                } else {
                    nextRow = row + 1;
                    row = nextRow - strip;
                    if (row < 0) row = 0;
                }
                nextRemaining = remaining + 1;
                remaining = nextRemaining - strip;
                if (remaining < 2) break;
                if (strip >= remaining) strip = remaining;
            }
            PAIR(0xE7000000, 0);
            PAIR(0xD8380002, 0x40);
        }
    }
    return 0;
}
