/*
 * Run the shared actor and battle cutscene update in func_002A0680.
 * Draw pose parts, advance ActorMotion records and position dialogue
 * windows from projected actors.
 */
#include "common/types.h"
#include "game/dialogue_inserts.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/boot_euler_matrix.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_pose_record.h"
#include "game/cutscene_dialogue_handlers.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_view.h"
#include "game/loader_2447a0_texture.h"
#include "game/loader_scene.h"
#include "game/ovl04_window.h"
#include "game/ovl04_window_records.h"
#include "game/resource_dispatcher.h"
#include "game/scene_projection.h"

typedef double f64;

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

typedef struct {
    u16 tag;
    union { u16 type; struct { u8 kind, format; } fields; } spec;
    u16 width, height;
} DrawImage;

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

typedef struct LoaderSpriteEntry {
    u8 channels[16], deltas[16];
    void *callback;
    int x, y, slot, sourceArt, record, delay, frame;
    short field40, sequence, field44, field46, field48;
    u8 layer, field4B, selector;
} SpriteEntry;

typedef union {
    TextureHeader texture;
    struct { u16 tag, type; } words;
} SpriteImage;

typedef struct {
    u8 pad_000[0x12C];
    f32 field_12C;
} ActorFloatView;

typedef struct { u8 value, padding[0xA7]; } Cell;

typedef struct Vec3f { f32 x, y, z; } Vec3f;

typedef struct DialogueTrackingEntry {
    u8 pad00[2];
    s16 windowId;
} DialogueTrackingEntry;

typedef struct {
    u8 pad_000[0xE4];
    s32 slot;
    s32 source;
    s32 pad_0EC;
    s32 sequence;
    s32 sequence_timer;
    s32 sequence_flags;
    u8 pad_0FC[0x20];
    f32 x;
    f32 y;
    f32 z;
    u8 pad_128[0x0C];
    s16 state;
    u8 pad_136[2];
    s16 animation;
    u8 pad_13A[3];
    s8 active;
    u8 pad_13E;
    u8 facing;
    s8 next_facing;
    u8 pad_141[5];
    u8 variant;
} Func002A08C0Actor;

struct PoseActor;

typedef struct BodyActor BodyActor;

typedef struct {
    float delta_x;
    float field_04;
    float delta_z;
    s16 steps;
    u8 paused;
    u8 reserved_0F;
} ActorMotion;

typedef struct {
    u8 pad00[0x11C];
    float x, y, z;
    u8 pad128[0x1D];
    u8 flags, selector, unitIndex;
} ProximityActor;

typedef struct {
    s16 separation;
    u8 field2, otherSlot;
} Proximity;

typedef struct {
    double pi, fullTurn, aspect, centerX;
} ProjectionConstants;

typedef float Matrix[4][4];

typedef struct {
    s32 unk00;
    s32 key2;
    s32 unk08;
    s32 key1;
    s16 kind;
    s16 idx;
} Sort29C;

/* The class scale shares a retail pool with the neighboring command switch table. */
extern const double D_80239300;
extern short D_80220E70;
extern short D_80220E72;
extern short D_80220E74;
extern CombatDrawVertex *D_80197178;
extern u16 D_800E9C0C;
extern u8 D_8019EE40[];
extern s8 D_80196A58[];
extern Cell D_800E8352[];
extern Cell D_800E8354[];
extern Cell D_800E8355[];
extern Cell D_800E835A[];
extern Cell D_800E835B[];
extern Cell D_800E835C[];
extern Cell D_800E835D[];
extern u8 D_8018FC19;
extern Vec3f D_80239240;
extern s8 D_801CFC70;
extern const double D_80239308;
extern const double D_80239310;
extern const double D_80239318;
extern const double D_80239320;
extern const double D_80239328;
extern int D_80197B14;
extern s16 *D_8022A97C;
extern const ProjectionConstants D_80239330;
extern const double D_80239350;

extern int func_002A3030(int, int, u32, int, KeyOut2A3 *);
extern void *func_002A2718(int, u32 *, u8 *, int, u8);
extern int func_00205484(int, int, int, int, int, u32, CombatPoseIndexedRecord *);
extern u16 battle_actor_find_weapon(void *);
extern u8 class_get_unit_size(int, int);
extern void guScale(void *matrix, float x, float y, float z);
void *resource_dma_read(void *dst, u32 handle);
void *resource_free(void *pointer);
void cutscene_restore_dialogue_tick_step(void);
void bzero(void *buffer, s32 count);
void *cutscene_find_character_by_class(s32 id);
s8 *cutscene_actor_format_name(s32 slot);
s8 *cutscene_format_leader_name(void);
void *resource_alloc(u32 size);
void cutscene_script_timer_tick(void);
int func_00284288(void);
void func_0029C404(void);
void func_002B151C(void);
void func_002B38D0(void);
void func_002AF5F4(void);
void func_002B4FB4(void);
void func_002B6410(void);
void func_002B529C(void);
void func_002AB53C(void);
void func_0029A6B4(void);
void func_0029C790(void);
void func_002071F4(void);
void cutscene_camera_update_transform(void);
void cutscene_update_roster_motion(void);
void cutscene_actor_update_paths(void);
int func_002a3fa0(void);
void cutscene_release_descriptor_12_if_active(void);
u8 func_0029E218(struct PoseActor *actor);
void *func_0002CD70(void *destination, int value, unsigned int count);
extern float func_001FF7EC(s16, s16);
extern int __builtin_abs(int value);
extern float func_002B1F78(float, float);
extern void func_00020d40(Matrix, float, float, float, float, float, float, float, float, float);
extern void guMtxCatF(Matrix, Matrix, Matrix);
extern void func_002a3310(float, float, float, void *, void *);
extern void guMtxL2F(Matrix, void *);
extern float __builtin_sqrtf(float value);

static void func_002A0390(void);
static void cutscene_actor_update_all(void);
static void func_002A0EF0(void);
int func_002A13EC(int source, int animation, int facing, int suppress_match);

f32 func_0029EAB0(f32 a) {
    for (;;) {
        if (a < 0.0f) {
            a += 360.0f;
        } else if (a >= 360.0f) {
            a -= 360.0f;
        } else {
            break;
        }
    }
    return a;
}

#define PAIR COMBAT_DRAW_PAIR
#define ACTOR_WIDTH(img) func_00201E9C((img)->spec.fields.format, (img)->width)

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
                                      actor->selector, battle_actor_find_weapon(&g_battle_scene_context->roster[actor->unitIndex]), 0);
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
                PAIR(0xFA000000, COMBAT_DRAW_FIELD(rgb[0], 24, 8) | COMBAT_DRAW_FIELD(rgb[1], 16, 8) |
                     COMBAT_DRAW_FIELD(rgb[2], 8, 8) | (layerAlpha & 255));
            } else {
                PAIR(0xFA000000, COMBAT_DRAW_FIELD(actor->color[0], 24, 8) |
                     COMBAT_DRAW_FIELD(actor->color[1], 16, 8) |
                     COMBAT_DRAW_FIELD(actor->color[2], 8, 8) | (layerAlpha & 255));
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
                    int width = ACTOR_WIDTH(image);
                    func_001FCB28(pixels + 8, image->spec.fields.kind, image->spec.fields.format,
                                  width, strip, 0, row, ACTOR_WIDTH(image) - 1, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                } else {
                    int width = ACTOR_WIDTH(companion);
                    int end = ACTOR_WIDTH(companion) - 1;
                    func_001FD56C(companion + 1, capacity * stride / 8, 0,
                                  companion->spec.fields.kind, companion->spec.fields.format,
                                  width, companion->height, 0, row, end, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                    PAIR(0xFD100000 | COMBAT_DRAW_FIELD(ACTOR_WIDTH(image) - 1, 0, 12), (u32)(pixels + 8));
                    PAIR(0xF5100000 | COMBAT_DRAW_FIELD((ACTOR_WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                         COMBAT_DRAW_FIELD((ACTOR_WIDTH(image) - 1) * 4, 12, 12) | 0x07000000 |
                         COMBAT_DRAW_FIELD((row + strip - 1) * 4, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5100000 | COMBAT_DRAW_FIELD((ACTOR_WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x01000000);
                    PAIR(0xF2000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                         COMBAT_DRAW_FIELD((ACTOR_WIDTH(image) - 1) * 4, 12, 12) | 0x01000000 |
                         COMBAT_DRAW_FIELD((row + strip - 1) * 4, 0, 12));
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

#undef ACTOR_WIDTH
#define SPRITE_WIDTH(img) func_00201E9C((img)->texture.format, (img)->texture.width)

int func_0029F5E8(SpriteEntry *entry, u8 alpha, u8 slot)
{
    KeyOut2A3 decoded;
    int index;
    SpriteEntry *actor = entry;
    int frame, sourceArt;
    SpriteImage *image, *companion;
    int u0, u1, strip, row;
    int nextAccumulated, nextRow, nextRemaining;
    int xStart, xEnd;

    frame = actor->frame;
    sourceArt = actor->sourceArt;
    /* Keep strip state local to the draw loop so KMC preserves its spill layout. */
    {
        int stride, remaining, top, flags, capacity, accumulated;
        u8 *pixels;
        for (index = 0; index < 0xFFFFFF; index++) {
            companion = 0;
            if (!func_002A3030(sourceArt, frame, index, actor->selector, &decoded)) {
                return 0;
            }
            pixels = func_002A2718(sourceArt, (u32 *)&decoded.a, 0, actor->slot, actor->selector);
            image = (SpriteImage *)pixels;
            stride = func_00201E38(image->texture.format, image->texture.width);
            PAIR(0xE7000000, 0);
            if (image->words.type == 2) {
                companion = (SpriteImage *)((pixels + sizeof(*image)) + stride * image->texture.height);
                capacity = 4096 / (int)(stride + func_00201E38(companion->texture.format, companion->texture.width));
            } else {
                capacity = 4096 / stride;
                PAIR(0xFC62FE03, 0x1F0CF3FD);
            }

            {
                u8 *color = g_cutscene_scene_manager->field_1BB4[slot];
                u16 intensity, opacity;
                u16 product = alpha * actor->channels[index];
                intensity = product;
                opacity = (u32)intensity / 255u;
                intensity = opacity;
                if (color) {
                    intensity = color[4];
                }
                if (color) {
                    int red, green, blue;
                    u32 packed;
                    red = (int)intensity * D_80220E70 / 255;
                    green = (int)intensity * D_80220E72 / 255;
                    blue = (int)intensity * D_80220E74 / 255;
                    packed = COMBAT_DRAW_FIELD(red, 24, 8) |
                             COMBAT_DRAW_FIELD(green, 16, 8) |
                             COMBAT_DRAW_FIELD(blue, 8, 8) | (opacity & 255);
                    PAIR(0xFA000000, packed);
                } else {
                    CombatDrawCommand *command = g_display_list_cursor;
                    u32 red, green, blue;
                    /* The KMC barrier preserves the command and color load order. */
                    do { command->first = 0xFA000000; } while (0);
                    red = (u8)D_80220E70;
                    /* The KMC barrier preserves the command and color load order. */
                    do { g_display_list_cursor = command + 1; } while (0);
                    green = (u8)D_80220E72;
                    blue = (u8)D_80220E74;
                    command->second = (((red << 24) | (green << 16)) | (blue << 8)) | (u8)intensity;
                }
            }
            remaining = image->texture.height;
            xStart = decoded.b;
            top = -decoded.c;
            xEnd = decoded.d + xStart;
            flags = decoded.f;
            if (flags & 1) {
                u0 = decoded.d - 1;
                u1 = 0;
            } else {
                u0 = 0;
                u1 = decoded.d - 1;
            }
            accumulated = 0;
            guScale(D_801969B0, decoded.sx, decoded.sy, 1.0f);
            PAIR(0xDA380000, (u32)D_801969B0++);
            strip = capacity;
            if (remaining < strip) strip = remaining;
            if (!(flags & 2)) row = 0;
            else row = remaining - strip;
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
                    int width = SPRITE_WIDTH(image);
                    func_001FCB28(pixels + 8, image->texture.type, image->texture.format,
                                  width, strip, 0, row, SPRITE_WIDTH(image) - 1, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                } else {
                    int width = SPRITE_WIDTH(companion);
                    int end = SPRITE_WIDTH(companion) - 1;
                    func_001FD56C(companion + 1, capacity * stride / 8, 0,
                                  companion->texture.type, companion->texture.format,
                                  width, companion->texture.height, 0, row, end, row + strip - 1,
                                  0, 0, 0, 0, 0, 0, 0);
                    PAIR(0xFD100000 | COMBAT_DRAW_FIELD(SPRITE_WIDTH(image) - 1, 0, 12), (u32)(pixels + 8));
                    PAIR(0xF5100000 | COMBAT_DRAW_FIELD((SPRITE_WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                         COMBAT_DRAW_FIELD((SPRITE_WIDTH(image) - 1) * 4, 12, 12) | 0x07000000 |
                         COMBAT_DRAW_FIELD((row + strip - 1) * 4, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5100000 | COMBAT_DRAW_FIELD((SPRITE_WIDTH(image) * 2 + 7) >> 3, 9, 9), 0x01000000);
                    PAIR(0xF2000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                         COMBAT_DRAW_FIELD((SPRITE_WIDTH(image) - 1) * 4, 12, 12) | 0x01000000 |
                         COMBAT_DRAW_FIELD((row + strip - 1) * 4, 0, 12));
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

#undef SPRITE_WIDTH
#undef PAIR

s32 func_0029FF74(s32 slot) {
    SceneActor *actor = g_cutscene_scene_manager->actors[slot];
    s32 class_id;
    if (actor == 0) {
        return -1;
    }
    if (actor->unitIndex == 0xFF) {
        u16 result = 0;
        u16 *table = resource_dma_read(0, 0x01A8E7AE);
        s16 index = 0;
        if (table[0] != 0xFFFF) {
            s32 source_index = actor->sourceArt - 1;
            while (1) {
                if (source_index == index) {
                    result = table[table[source_index] + actor->selector];
                    break;
                }
                index++;
                if (table[index] == 0xFFFF) {
                    break;
                }
            }
        }
        resource_free(table);
        return (s16)result;
    }
    class_id = *(s32 *)(actor->unitIndex * sizeof(BattleRosterRecord) + (u8 *)g_battle_scene_context + 0x20C);
    if (class_id == 0) {
        return -1;
    }
    return (s16)class_id;
}

void func_002A0088(s32 id, s32 value, s32 x, s32 y, s32 flag, s32 slot, u8 bits,
                   s32 value96, s32 mode, s32 packed)
{
    s32 cell;
    u8 **primary = &D_8018F500;
    s16 index;
    s16 *entry;
    cell = 0;
    cutscene_restore_dialogue_tick_step();
    bzero(D_8019EE40, 8);
    *primary = cutscene_find_character_by_class(0x51);
    if (!*primary) {
        *primary = cutscene_find_character_by_class(0x52);
        if (!*primary) *primary = cutscene_find_character_by_class(0x53);
    }
    if (D_8018FC19 == 2) {
        void *object = cutscene_actor_format_name(slot);
        u8 **secondary = &D_8018F504;
        *secondary = object;
        if (!*secondary) *secondary = D_8018F500;
    }
    D_8018F508 = D_80196A58;
    D_8018F50C = cutscene_format_leader_name();
    if (mode == 0) {
        cell = (u8)(y * 16 + x);
    }
    index = func_000f9ff8(id, value96, value, cell, flag);
    if (bits & 1) D_800E8352[index].value |= 0x20;
    if (bits & 2) D_800E8352[index].value |= 0x08;
    if (mode == 1) {
        D_800E8354[index].value = (u8)x >> 8;
        D_800E8355[index].value = (u8)x;
        D_800E835C[index].value = y >> 8;
        D_800E835D[index].value = y;
        D_800E8352[index].value |= 0x40;
    }
    D_800E835A[index].value = packed >> 8;
    D_800E835B[index].value = packed;
    resource_free((&g_cutscene_scene_manager->field_0168[28])[slot]);
    entry = resource_alloc(6);
    (&g_cutscene_scene_manager->field_0168[28])[slot] = entry;
    entry[0] = index;
    entry[1] = id;
    entry[2] = mode != 1 ? y : 0;
    func_002A0390();
}

/* Window query entry in dialogue overlay 4. */
s32 cutscene_dialogue_query_window(s32 operand)
{
    return (u8)func_000fa314((u8)operand);
}

/* Window resume entry in dialogue overlay 4. */
void cutscene_dialogue_resume_window(s32 operand)
{
    func_000fa460((u8)operand);
}

static void func_002A0390(void) {
    s32 projected_x;
    Vec3f p;
    f32 out[2];
    s16 i;
    p = D_80239240;
    for (i = 0; i < 0x1C; i++) {
        s16 *o = (s16 *)(&g_cutscene_scene_manager->field_0168[28])[i];
        u32 y;
        if (o != 0 && (y = (u32)g_cutscene_scene_manager->actors[i]) != 0) {
            s16 n = o[0];
            if (!(g_state_slot_records[n].unk8A & 0x40) && (g_state_slot_records[n].flags & 0x8000)) {
                func_0029CD64(&p, out, (void *)(y + 0xA0));
                projected_x = out[0];
                if (out[1] < (s16)(o[2] * 14 + 0x31)) {
                    y = (s32)out[1] - 0x14;
                } else {
                    y = (s32)out[1] - 0x2D;
                }
                {
                    u8 xh = (u32)projected_x >> 8;
                    u8 yh = y >> 8;
                    g_state_slot_records[n].unk8C = xh;
                    g_state_slot_records[n].unk8D = projected_x;
                    g_state_slot_records[n].unk94 = yh;
                    g_state_slot_records[n].unk95 = y;
                }
            }
        }
    }
}

/* Retail callers supply a full word. This field retains its low halfword. */
void func_002A053C(int value)
{
    D_800E9C0C = (u16)value;
}

/* Window close entry in dialogue overlay 4. */
void cutscene_dialogue_close_window(s32 operand)
{
    s16 index = 0;

    do {
        DialogueTrackingEntry *entry = (DialogueTrackingEntry *)(&g_cutscene_scene_manager->field_0168[28])[index];

        if (entry != 0 && entry->windowId == operand) {
            resource_free((u8 *)entry);
            (&g_cutscene_scene_manager->field_0168[28])[index] = 0;
            break;
        }
        ++index;
    } while (index < 28);

    func_000fa4f4((u8)operand);
}

unsigned char func_002A05DC(int index)
{
    return D_8019EE40[index];
}

void cutscene_actor_free(int slot)
{
    int end;
    int index;

    if (slot == -1) {
        slot = 0;
        end = 28;
    } else {
        end = slot + 1;
    }
    index = slot;

    for (; index < end; index++) {
        if (g_cutscene_scene_manager->actors[index] != 0) {
            resource_free(g_cutscene_scene_manager->actors[index]);
            g_cutscene_scene_manager->actors[index] = 0;
        }
    }
}

void func_002A0680(void)
{
    int mode;
    if (g_cutscene_scene_manager->field_1CB1 != 0) {
        cutscene_script_timer_tick();
        func_00284288();
        return;
    }

    func_0029C404();
    mode = D_8018FC19;
    if (mode == 0) {
        func_002B151C();
        func_002B38D0();
        func_002AF5F4();
        func_002B4FB4();
        func_002B6410();
        func_002B529C();
        mode = D_8018FC19;
    }
    if (mode == 2) {
        func_002AB53C();
    }

    cutscene_script_timer_tick();
    func_0029A6B4();
    func_002A0EF0();
    func_0029C790();
    cutscene_actor_update_all();

    mode = D_8018FC19;
    if (mode == 2) {
        cutscene_update_battle_fade();
        func_002071F4();
        cutscene_camera_update_transform();
        cutscene_update_roster_motion();
    }

    func_00284288();
    func_002A0390();
    cutscene_actor_update_paths();
    func_002a3fa0();

    if (D_801CFC70 == 0) {
        D_801CFC70 = 10;
    }
    if (D_801CFC70 >= 10) {
        D_801CFC70++;
        if (D_801CFC70 >= 41) {
            cutscene_release_descriptor_12_if_active();
            D_801CFC70 = -1;
        }
    }
}

static void cutscene_actor_update_all(void)
{
    s16 index;

    if (g_cutscene_scene_manager->field_1CB1 != 0) {
        return;
    }

    for (index = 0; index < 28; index++) {
        void *actor = g_cutscene_scene_manager->actors[index];

        if (actor != 0) {
            func_0029E218(actor);
        }
    }

    for (index = 0; index < 30; index++) {
        void *sprite = g_cutscene_scene_manager->edge_records[index];

        if (sprite != 0) {
            func_0029E7E0(sprite);
        }
    }
}

s32 func_002A08C0(s32 slot, s32 source, s32 animation, s32 facing,
                  f32 x, f32 y, f32 z, s32 variant, s32 commandWord)
{
    Func002A08C0Actor *actor;
    s32 actor_source = source;
    s32 actor_animation = animation;
    s32 actor_facing = facing;
    s32 none = -1;
    f32 actor_y;
    f32 actor_x;
    f32 actor_z;

    actor_y = y;
    actor_x = x;
    actor_z = z;
    if (slot != none) {
        actor = (Func002A08C0Actor *)g_cutscene_scene_manager->actors[slot];
        if (actor_source == none) {
            actor_source = actor->source;
        }
        if (actor_animation == none) {
            actor_animation = actor->animation;
        }
        if (actor_facing == none) {
            actor_facing = actor->facing;
        }
        if (variant == none) {
            variant = actor->variant;
        }

        if ((s16)func_002A13EC(actor_source, actor_animation, actor_facing, 0) != none) {
            actor->source = actor_source;
            actor->slot = slot;
            actor->animation = actor_animation;
            actor->state = func_002A13EC(actor->source, (s16)actor_animation,
                                         actor_facing, 0);
            actor->facing = actor_facing;
            actor->next_facing = actor_facing;
            actor->sequence = none;
            actor->sequence_timer = 0;
            actor->sequence_flags = 0;
            actor->variant = variant;
            actor->active = 0;

            if (((actor_x != -1.0f) || (actor_y != -1.0f)) ||
                (actor_y != -1.0f)) {
                actor->x = actor_x;
                actor->y = actor_y;
                actor->z = actor_z;
            }

            func_0002CD70(actor, 0xFF, 0x10);
            func_0029E218((struct PoseActor *)actor);
        }
    }
    return slot;
}

s16 func_002A0A68(BodyActor *actor, float current_x, float current_z, float target_x, float target_z)
{
    s16 reached;
    f64 current_double;
    f64 target_double;
    f64 tolerance;

    reached = 0;
    current_double = (f64)current_x;
    target_double = (f64)target_x;
    tolerance = D_80239308;
    if (current_double < target_double + tolerance &&
        target_double - tolerance < current_double) {
        /* This KMC barrier preserves coordinate store scheduling ahead of tolerance reload. */
        do {
            actor->x = target_x;
        } while (0);
        reached = 1;
        tolerance = D_80239310;
    }
    target_double = (f64)target_z;
    current_double = (f64)current_z;
    if (current_double < target_double + tolerance &&
        target_double - tolerance < current_double) {
        actor->z = target_z;
        reached += 2;
    }
    return reached;
}

void cutscene_start_actor_motion(s32 slot, float start_x, float start_z, float target_x,
                                 float target_z, s32 duration, s32 scaled_duration)
{
    float distance_squared;
    float current_x;
    float current_z;
    float distance;
    float duration_float;
    s32 step_count;
    s32 scene_state;
    s32 x_is_default;
    s32 z_is_default;
    ProximityActor *actor;
    ActorMotion *motion;
    s16 reached;

    actor = (ProximityActor *)g_cutscene_scene_manager->actors[slot];
    if (actor == 0) {
        return;
    }
    x_is_default = start_x == -1.0f;
    z_is_default = start_z == -1.0f;
    if (x_is_default & z_is_default) {
        current_x = actor->x;
        current_z = actor->z;
    } else {
        current_x = start_x;
        current_z = start_z;
        actor->x = current_x;
        actor->z = current_z;
    }

    if (duration == 1) {
        scene_state = D_8018FC19;
        actor->x = target_x;
        actor->z = target_z;
        if (scene_state != 2) {
            return;
        }
        if ((actor->flags & 1) == 0) {
            return;
        }
        actor->y = func_001FF7EC(
            (s16)(s32)actor->x,
            (s16)(s32)target_z);
        return;
    }

    {
        double current_double;
        double target_double;
        double tolerance;

        reached = 0;
        current_double = (double)current_x;
        target_double = (double)target_x;
        tolerance = D_80239318;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            /* This KMC barrier prevents tolerance load hoisting ahead of actor->x store. */
            do {
                actor->x = target_x;
            } while (0);
            reached = 1;
            tolerance = D_80239320;
        }
        target_double = (double)target_z;
        current_double = (double)current_z;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            actor->z = target_z;
            reached += 2;
        }
    }

    if ((s16)reached == 3) {
        return;
    }
    motion = (ActorMotion *)g_cutscene_scene_manager->motions[slot];
    if (motion == 0) {
        motion = resource_alloc(sizeof(ActorMotion));
        g_cutscene_scene_manager->motions[slot] = motion;
    }

    if (scaled_duration != 0) {
        distance_squared = (target_x - current_x) * (target_x - current_x)
                         + (target_z - current_z) * (target_z - current_z);
        if (distance_squared != 0.0f) {
            distance = __builtin_sqrtf(distance_squared);

            distance_squared = (float)((D_80239328 / (double)scaled_duration)
                                     * (double)distance);
            step_count = (s32)distance_squared;
            motion->steps = (s16)step_count;
            motion->delta_x = (target_x - current_x) / (float)(s16)step_count;
            motion->delta_z = (target_z - current_z) / (float)(s16)step_count;
        } else {
            motion->delta_x = 0.0f;
            motion->delta_z = 0.0f;
            motion->steps = 1;
            return;
        }
    } else {
        duration_float = (float)duration;
        motion->steps = (s16)duration;
        motion->delta_x = (target_x - current_x) / duration_float;
        motion->delta_z = (target_z - current_z) / duration_float;
    }
    motion->paused = 0;
}

s16 func_002A0E2C(ProximityActor *actor)
{
    s16 i;
    for (i = 0; (unsigned short)i < 28; i++) {
        ProximityActor *other = (ProximityActor *)g_cutscene_scene_manager->actors[i];
        if (!other) continue;
        if (other == actor) continue;
        if (other->unitIndex == actor->unitIndex) continue;
        if ((&g_cutscene_scene_manager->actors[28])[i]) continue;
        {
            float dx = other->x - actor->x;
            float dz = other->z - actor->z;
            int closeX = __builtin_abs((int)dx) < 20;
            int closeZ = __builtin_abs((int)dz) < 20;
            if (closeZ & closeX) return i;
        }
    }
    return -1;
}

static inline int iabs(int value)
{
    return value >= 0 ? value : -value;
}

static inline s16 find_neighbor(ProximityActor *actor)
{
    s16 i;
    for (i = 0; (unsigned short)i < 28; i++) {
        ProximityActor *other = (ProximityActor *)g_cutscene_scene_manager->actors[i];
        if (!other) continue;
        if (other == actor) continue;
        if (other->unitIndex == actor->unitIndex) continue;
        if ((&g_cutscene_scene_manager->actors[28])[i]) continue;
        {
            float dx = other->x - actor->x;
            float dz = other->z - actor->z;
            int closeX = iabs((int)dx) < 20;
            int closeZ = iabs((int)dz) < 20;
            if (closeZ & closeX) return i;
        }
    }
    return -1;
}

static void func_002A0EF0(void)
{
    s16 slot = 0;
    const int combatMode = 2;
    for (; (unsigned short)slot < 28; slot++) {
        ActorMotion *motion = (ActorMotion *)g_cutscene_scene_manager->motions[slot];
        ProximityActor *actor;
        if (!motion) continue;
        actor = (ProximityActor *)g_cutscene_scene_manager->actors[slot];
        if (D_8018FC19 == combatMode && (D_80197B14 & 8)) {
            s16 neighbor = find_neighbor(actor);
            if (neighbor != -1 && !(&g_cutscene_scene_manager->actors[28])[neighbor]) {
                Proximity *pair = resource_alloc(sizeof(*pair));
                (&g_cutscene_scene_manager->actors[28])[neighbor] = pair;
                pair->otherSlot = slot;
            }
        }
        if (!motion->paused) {
            actor->x += motion->delta_x;
            actor->z += motion->delta_z;
            if (D_8018FC19 == combatMode && (actor->flags & 1)) {
                actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
            } else if (D_8018FC19 == 0 && (actor->flags & 1)) {
                actor->y = func_002B1F78(actor->x, actor->z);
            }
            motion->steps--;
        }
        if (!motion->steps) {
            resource_free(motion);
            g_cutscene_scene_manager->motions[slot] = 0;
        }
        if (D_8018FC19 == combatMode && (actor->flags & 1)) {
            actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
        }
    }
    for (slot = 0; (unsigned short)slot < 28; slot++) {
        int offset;
        CutsceneSceneManager *scene = g_cutscene_scene_manager;
        Proximity *pair;
        /* This KMC barrier preserves register allocation for slot, combatMode, and offset. */
        do {
            offset = (int)slot * sizeof(scene->actors[0]);
            pair = *(Proximity **)(scene->actors + 28 + slot);
        } while (0);
        if (pair) {
            ProximityActor *actor, *other;
            int otherSlot;
            /* This KMC barrier preserves register allocation for pair and actor pointers. */
            do {
                otherSlot = pair->otherSlot;
                actor = scene->actors[slot];
                other = (ProximityActor *)scene->actors[otherSlot];
            } while (0);

            if ((actor == 0) | (other == 0)) goto clear_pair;
            {
                float dz, distanceZ;
                float dx, distanceX;
                int nearX, nearZ;
                dz = actor->z - other->z;
                dx = actor->x - other->x;
                distanceZ = iabs((int)dz);
                distanceX = iabs((int)dx);
                nearZ = distanceZ < 20.0f;
                nearX = distanceX < 20.0f;
                if (nearZ & nearX) {
                    pair->separation = (20 - (s16)__builtin_sqrtf(distanceX * distanceX
                                                                + distanceZ * distanceZ)) / 2;
                    if (actor->z - other->z < 0.0f) pair->separation = -pair->separation;
                    continue;
                }
            }
clear_pair:
            resource_free(pair);
            *(Proximity **)((u8 *)&g_cutscene_scene_manager->actors[28] + offset) = 0;
        }
    }
}

void cutscene_actor_set_motion_paused(s32 slot, u8 paused) {
    if (g_cutscene_scene_manager->motions[slot] != 0) {
        ((ActorMotion *)g_cutscene_scene_manager->motions[slot])->paused = paused;
    }
}

void cutscene_actor_clear_motion(s32 slot) {
    resource_free(g_cutscene_scene_manager->motions[slot]);
    g_cutscene_scene_manager->motions[slot] = 0;
}

s32 cutscene_actor_get_motion_remaining(s32 slot) {
    if (g_cutscene_scene_manager->motions[slot] == 0) {
        return 0;
    }
    return ((ActorMotion *)g_cutscene_scene_manager->motions[slot])->steps;
}

int func_002A13EC(int source, int animation, int facing, int suppress_match)
{
    s16 *base;
    s16 *table;
    int index;
    int next;
    int end_marker;
    s16 slot;
    int state_key;

    source = (int)((u32)source - 1);
    base = D_8022A97C;
    table = base + base[(s16)((u32)source * 2)];
    index = 0;
    if (*table == -1) {
        goto fail;
    }

    state_key = (u32)animation * 10 + (u32)facing;
    end_marker = -1;
loop:
    slot = (s16)index;
    if (state_key != table[slot]) {
        goto advance;
    }
    if (suppress_match != 0) {
        goto fail;
    }
    return slot;

advance:
    next = (u32)index + 1;
    index = next;
    if (table[(s16)next] != end_marker) {
        goto loop;
    }

fail:
    return -1;
}

void cutscene_camera_project_point_fixed(SceneVec3f *point, float *screen, void *fixedModel, CamF63 *camera)
{
    Matrix model, view;
    SceneVec3f cameraPoint;
    float angle, projection, sineDepth;

    guMtxL2F(model, fixedModel);
    angle = camera->fov;
    func_00020d40(view, camera->eye[0], camera->eye[1], camera->eye[2],
                  camera->at[0], camera->at[1], camera->at[2],
                  camera->up[0], camera->up[1], camera->up[2]);
    guMtxCatF(model, view, view);
    func_002a3310(point->x, point->y, point->z, &cameraPoint, view);
    projection = (double)angle * D_80239330.pi / D_80239330.fullTurn;
    sineDepth = cameraPoint.z * sinf(projection);
    projection = sineDepth / func_00020bf0(projection);
    if (projection != 0.0f) {
        screen[0] = D_80239330.centerX - (cameraPoint.x * 160.0f) / (projection * D_80239330.aspect);
        screen[1] = 120.0f - (cameraPoint.y * 120.0f) / projection;
    } else {
        screen[0] = cameraPoint.x;
        screen[1] = cameraPoint.y;
    }
}

void func_002A1610(s32 slot, f32 unused1, f32 value, f32 unused3) {
    s16 index;
    s32 end;
    s16 start;
    if (slot == -1) {
        start = 0;
        end = 28;
    } else {
        start = slot;
        end = slot;
        end++;
    }
    for (index = start; index < (s16)end; index++) {
        if (g_cutscene_scene_manager->actors[index] != 0) {
            ((ActorFloatView *)g_cutscene_scene_manager->actors[index])->field_12C = value;
        }
    }
}

void cutscene_actor_set_scale(s32 slot, s32 value)
{
    s16 start, end, index, component;
    if (slot == -1) {
        start = 0;
        end = 28;
    } else {
        start = slot;
        end = slot + 1;
    }
    for (index = start; index < end; index++) {
        u8 *actor = (u8 *)g_cutscene_scene_manager->actors[index];
        if (actor) {
            for (component = 0; component < 3; component++)
                ((float *)(actor + 0x104))[component] = (float)value / D_80239350;
        }
    }
}

void cutscene_actor_set_alpha(s32 i, s32 v)
{
  s16 k;
  s16 end;
  unsigned short start;
  if (i == (-1))
  {
    start = 0;
    end = 28;
  }
  else
  {
    start = i;
    end = i - -1;
  }
  for (k = start; k < end; k++)
  {
    if (g_cutscene_scene_manager->actors[k] != ((void *) 0))
    {
      *((u8 *) (((u8 *) g_cutscene_scene_manager->actors[k]) + 0x13C)) = (u8)v;
    }
  }
}

s32 func_002A17E0(const void *left, const void *right) {
    const Sort29C *a = left;
    const Sort29C *b = right;
    if (a->key1 < b->key1) {
        return -1;
    }
    if (a->key1 > b->key1) {
        return 1;
    }
    if (a->key2 < b->key2) {
        return 1;
    }
    if (a->key2 > b->key2) {
        return -1;
    }
    return a - b;
}
