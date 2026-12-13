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
extern u8 g_func_0015DF10_match[];
extern u8 D_8020F390[];
extern s32 D_80239170[4];

void D_8020DFB8(void);
void D_8020DC80(short state);
void D_8020E0B4(s32 a, s32 b);
u8 *D_80214BE8(s32 id);
u8 *D_80214C84(s32 id, void (*fn)(u16, u8 *));
u8 *D_80216018(s32 id);
void D_8020A4A8(u8 *a, u8 *b);
void D_8020A5A0(u8 *a, u8 *b);
void D_801C5938(void *bank, s32 se);

s32 func_002A7D60(u16 message, u8 *context)
{
    f32 *input = (f32 *)context;

    switch (message) {
    case 0x101:
        D_8020DFB8();
        break;
    case 0x100: {
        /* A separate pointer keeps the second store ahead of the third load in KMC. */
        f32 *second = &input[1];
        input[0] = e09_byte_80220F68;
        *second = e09_pointer_80220F6C;
        input[2] = e09_u16_80220F70;
        D_8020DC80(0x1000);
        break;
    }
    case 0x1000: {
        SpriteObject *object;
        u8 *values;
        object = (SpriteObject *)D_80214BE8(0x1AF);
        values = (u8 *)object->values_1C;
        object->flags |= 0x8000;
        D_8020A4A8(D_80220EE0, values);
        D_8020A5A0(values, context);
        object = (SpriteObject *)D_80214C84(0x1B1, func_002A7F3C);
        values = (u8 *)object->values_1C;
        object->field_0C = -1000;
        object->flags |= 0x9000;
        D_8020A4A8(D_80220EE0, values);
        D_8020A5A0(values, context);
        D_801C5938(g_func_0015DF10_match, 0x200);
        D_8020E0B4(0x11, 0x1001);
        break;
    }
    case 0x1001: {
        SpriteObject *object = (SpriteObject *)D_80216018(0x1AE);
        object->flags |= 0x8000;
        object->values_1C[0] = input[0];
        object->values_1C[1] = input[1];
        object->values_1C[2] = input[2];
        D_8020E0B4(3, 0x1002);
        break;
    }
    case 0x1002: {
        SpriteObject *object = (SpriteObject *)D_80214BE8(0x1B0);
        u8 *values = (u8 *)object->values_1C;
        object->flags |= 0x8000;
        D_8020A4A8(D_80220EE0, values);
        D_8020A5A0(values, context);
        D_8020E0B4(0x3C, 0x101);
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
            sprite->rects[D_80239170[index]]->field00 = D_8020F390;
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
