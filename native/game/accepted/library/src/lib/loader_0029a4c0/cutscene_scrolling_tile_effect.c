/*
 * Run cutscene effect index 2 and scroll four texture tiles.
 * func_002A7D60 schedules the objects and sound cue. Its callback
 * moves each 16 by 32 rectangle diagonally.
 */
#include "game/effect_geometry_e05.h"
#include "game/sound_channel.h"
#include "common/types.h"
#include "game/loader_scene.h"

typedef float f32;

typedef struct {
    void *field00;
    u8 pad04[0x2C];
    u16 left, top;
    s16 right, bottom;
} SpriteRect;

typedef struct {
    u8 pad_00[0xA];
    u16 flags;
    s32 field_0C;
    u8 pad_10[0xC];
    f32 values_1C[3];
    u8 pad_28[0x30];
    SpriteRect **rects;
} SpriteObject;

extern f32 e09_byte_80220F68;
extern f32 e09_pointer_80220F6C;
extern f32 e09_u16_80220F70;
extern u8 D_80220EE0[];
extern SoundChannel D_800EB240;
extern s32 D_80239170[4];

void func_00262B68(void);
void func_00262830(short state);
void func_00262C64(short a, short b);
void *func_00269798(s32 id);
void *func_00269834(s32 id, void *callback);
void *func_0026abc8(s32 id);
void func_0025F058(void *a, void *b);
void func_0025F150(void *a, void *b);
void func_00208DC8(void *bank, s32 se);

s32 func_002A7D60(u16 message, u8 *context)
{
    f32 *input = (f32 *)context;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        /* A separate pointer keeps the second store ahead of the third load in KMC. */
        f32 *second = &input[1];
        input[0] = e09_byte_80220F68;
        *second = e09_pointer_80220F6C;
        input[2] = e09_u16_80220F70;
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        SpriteObject *object;
        u8 *values;
        object = (SpriteObject *)func_00269798(0x1AF);
        values = (u8 *)object->values_1C;
        object->flags |= 0x8000;
        func_0025F058(D_80220EE0, values);
        func_0025F150(values, context);
        object = (SpriteObject *)func_00269834(0x1B1, (void *)func_002A7F3C);
        values = (u8 *)object->values_1C;
        object->field_0C = -1000;
        object->flags |= 0x9000;
        func_0025F058(D_80220EE0, values);
        func_0025F150(values, context);
        func_00208DC8(&D_800EB240, 0x200);
        func_00262C64(0x11, 0x1001);
        break;
    }
    case 0x1001: {
        SpriteObject *object = (SpriteObject *)func_0026abc8(0x1AE);
        object->flags |= 0x8000;
        object->values_1C[0] = input[0];
        object->values_1C[1] = input[1];
        object->values_1C[2] = input[2];
        func_00262C64(3, 0x1002);
        break;
    }
    case 0x1002: {
        SpriteObject *object = (SpriteObject *)func_00269798(0x1B0);
        u8 *values = (u8 *)object->values_1C;
        object->flags |= 0x8000;
        func_0025F058(D_80220EE0, values);
        func_0025F150(values, context);
        func_00262C64(0x3C, 0x101);
        break;
    }
    }
    return 0;
}

void func_002A7F3C(u16 message, u8 *context)
{
    SpriteObject *sprite = (SpriteObject *)context;
    u32 index;

    switch (message) {
    case 0:
        for (index = 0; index < 4; index++) {
            SpriteRect *rect;
            sprite->rects[D_80239170[index]]->field00 = (void *)func_00263F40;
            rect = sprite->rects[D_80239170[index]];
            rect->left = 0;
            rect->top = 0;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 31;
        }
        break;
    case 1:
        break;
    case 2:
        for (index = 0; index < 4; index++) {
            SpriteRect *rect = sprite->rects[D_80239170[index]];
            rect->left -= 2;
            rect->top += 2;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 31;
        }
        break;
    }
}
