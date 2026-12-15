/*
 * Provide the six entries of the cutscene effect table D_80239110.
 * Coordinate timed sprite sequences, child tasks, sound cues and
 * scrolling texture rectangles.
 */
#include "common/types.h"
#include "game/effect_geometry_e05_internal.h"
#include "game/loader_scene.h"
#include "game/sound_channel.h"

static s32 D_80239130[2];
static u16 D_80239140[6];
static u16 D_8023914C[6];
static s32 D_80239158[2];
static s32 D_80239160[2];

typedef float f32;

typedef struct {
    s32 (*field00)(E05OuterObject263F40 *);
    u8 pad04[0x2C];
    u16 left, top;
    s16 right, bottom;
    u16 phase;
} SpriteRect;

typedef struct {
    u8 pad00[0xA];
    u16 flags;
    s32 field_0C;
    s32 field_10;
    u8 pad14[8];
    f32 x, y, z;
} SpriteObject;

typedef struct {
    u8 pad00[0x58];
    SpriteRect **rects;
} SpriteList;

/* The position stores use scalar lvalues to retain KMC's shared load order. */
typedef struct {
    f32 x, y, z;
    s32 ready;
    u8 field_10[0x40];
    SpriteObject *first, *second;
} SpritePairState;

typedef struct {
    f32 x, y, z;
    SpriteObject *object;
    s32 ready;
} SpriteState74C0;

typedef struct {
    f32 x, y, z;
    s32 ready;
    SpriteObject *object;
} SpriteState767C;

typedef struct {
    f32 x, y, z;
    void *firstHandle, *secondHandle;
} SpriteHandles;

extern f32 e09_byte_80220F68;
extern f32 e09_pointer_80220F6C;
extern f32 e09_u16_80220F70;
extern u8 D_80220EE0[];
extern SoundChannel D_800EB240, D_800EB290;
extern f32 e09_byte_80220F74;
extern s8 D_801CFC70;

void func_00262B68(void);
void func_00262830(short state);
void func_00262C64(signed short count, signed short command);
void *func_00269798(s32 argument);
void *func_00269834(s32 argument, void *callback);
void *func_0026abc8(s32 argument);
void func_0025F058(void *sourceView, void *resultView);
void func_0025F150(void *matrixView, void *valuesView);
void func_0026241C(void *record_view, int first, int last);
void func_00262434(void *record_view);
void func_00208DC8(void *bank, s32 se);
void func_002623C4(void *record_view);
void func_00262C94(void *recordView, s32 value, s32 resume_state);
void *func_00262AB0(void *callback);
s32 func_0026285C(void *taskView, u16 command);
void *func_0026a45c(s32 argument);
void func_002600E8(u16 mode, u16 *source);

void func_002A73B4(u16 message, u8 *context);
s32 func_002A7A6C(u16 message);
void func_002A7B3C(u16 message, u8 *context);

s32 func_002A7060(u16 message, u8 *context)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        ((SpritePairState *)context)->ready = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025F058(D_80220EE0, ((SpritePairState *)context)->field_10);
        func_0025F150(((SpritePairState *)context)->field_10, context);
        func_00208DC8(&D_800EB240, 0x1F2);
        /* Fall through. */
    case 0x1001:
        ((SpritePairState *)context)->first = (SpriteObject *)func_00269834(0x1A8, func_002A73B4);
        ((SpritePairState *)context)->first->flags |= 0x8000;
        func_0026241C((u8 *)((SpritePairState *)context)->first, 0x96, 0xAA);
        func_0025F058(((SpritePairState *)context)->field_10, (u8 *)&((SpritePairState *)context)->first->x);
        func_00262C64(4, 0x1002);
        break;
    case 0x1002: {
        SpriteObject *object = (SpriteObject *)func_00269798(0x1A9);
        object->flags |= 0x8000;
        func_0025F058(((SpritePairState *)context)->field_10, (u8 *)&object->x);
        func_00262C64(0x49, 0x1003);
        break;
    }
    case 0x1003:
        ((SpritePairState *)context)->second = (SpriteObject *)func_00269798(0x1A6);
        ((SpritePairState *)context)->second->flags |= 0x1000;
        func_0026241C((u8 *)((SpritePairState *)context)->second, 0x48, 0x5C);
        ((SpritePairState *)context)->second->field_0C = -10000;
        func_0025F058(((SpritePairState *)context)->field_10, (u8 *)&((SpritePairState *)context)->second->x);
        func_00208DC8(&D_800EB290, 0x1F3);
        func_00262830(0x1004);
        break;
    case 0x1004:
        if (((SpritePairState *)context)->ready != 0) {
            func_00262434((u8 *)((SpritePairState *)context)->first);
            func_00262434((u8 *)((SpritePairState *)context)->second);
            func_00262830(0x1005);
        }
        break;
    case 0x1005:
        if (((SpritePairState *)context)->first->field_10 >= 0xAA) {
            func_00208DC8(&D_800EB290, 0x1F4);
            func_00262C64(0x8D, 0x1006);
        }
        break;
    case 0x1006: {
        SpriteObject *object = (SpriteObject *)func_0026abc8(0x1A4);
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        func_00208DC8(&D_800EB290, 0x1F5);
        func_00262C64(0x1C, 0x1007);
        break;
    }
    case 0x1007: {
        SpriteObject *object = (SpriteObject *)func_0026abc8(0x1A7);
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        func_00262C64(0x1A, 0x1008);
        break;
    }
    case 0x1008: {
        SpriteObject *object = (SpriteObject *)func_0026abc8(0x1A5);
        object->flags |= 0x8000;
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        func_00262C64(0x3C, 0x101);
        break;
    }
    case 0x1009:
        ((SpritePairState *)context)->ready = 1;
        break;
    }
    return 0;
}

void func_002A73B4(u16 message, u8 *context)
{
    SpriteList *state = (SpriteList *)context;
    u32 index;

    switch (message) {
    case 0:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect;

            state->rects[D_80239130[index]]->field00 = func_00263F40;
            rect = state->rects[D_80239130[index]];
            rect->left = 0;
            rect->top = 0;
            rect->phase = 0;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    case 1:
        break;
    case 2:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect = state->rects[D_80239130[index]];
            rect->phase = (rect->phase + 1) & 1;
            if (rect->phase != 0) {
                rect->right = (*(s16 *)&rect->left)-- + 14;
            }
        }
        break;
    }
}

s32 func_002A74C0(u16 message, u8 *context)
{
    SpriteObject *object;
    u8 *transform;

    switch (message) {
    case 0x101:
        if (((SpriteState74C0 *)context)->object != 0) {
            func_002623C4((u8 *)((SpriteState74C0 *)context)->object);
        }
        func_00262B68();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        ((SpriteState74C0 *)context)->object = 0;
        ((SpriteState74C0 *)context)->ready = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        object = (SpriteObject *)func_00269834(0x1AA, func_002A7B3C);
        ((SpriteState74C0 *)context)->object = object;
        transform = (u8 *)&object->x;
        func_0025F058(D_80220EE0, transform);
        func_0025F150(transform, context);
        func_00208DC8(&D_800EB240, 0x1F8);
        func_00262C94((u8 *)((SpriteState74C0 *)context)->object, 0x146, 0x1001);
        break;
    case 0x1001:
        ((SpriteState74C0 *)context)->object->flags |= 0x2000;
        func_00262830(0x1002);
        /* Fall through. */
    case 0x1002:
        if (((SpriteState74C0 *)context)->ready != 0) {
            func_00208DC8(&D_800EB240, 0x1F9);
            func_00262830(0x1004);
        }
        break;
    case 0x1003:
        ((SpriteState74C0 *)context)->ready = 1;
        break;
    case 0x1004:
        ((SpriteState74C0 *)context)->object->flags &= ~0x2000;
        func_0026241C((u8 *)((SpriteState74C0 *)context)->object, 0x158, 0x166);
        func_00262830(0x1005);
        break;
    }
    return 0;
}

s32 func_002A767C(u16 message, u8 *context)
{
    SpriteObject *object;
    u8 *transform;

    switch (message) {
    case 0x101:
        if (((SpriteState767C *)context)->object != 0) {
            func_002623C4((u8 *)((SpriteState767C *)context)->object);
        }
        func_00262B68();
        break;
    case 0x100:
        *(f32 *)context = e09_pointer_80220F6C;
        *(f32 *)(context + 4) = e09_u16_80220F70;
        *(f32 *)(context + 8) = e09_byte_80220F74;
        ((SpriteState767C *)context)->object = 0;
        ((SpriteState767C *)context)->ready = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        object = (SpriteObject *)func_00269834(0x1AC, func_002A7C4C);
        ((SpriteState767C *)context)->object = object;
        object->flags |= 0x1000;
        ((SpriteState767C *)context)->object->field_0C = -30000;
        transform = (u8 *)&((SpriteState767C *)context)->object->x;
        func_0025F058(D_80220EE0, transform);
        func_0025F150(transform, context);
        func_00262C94((u8 *)((SpriteState767C *)context)->object, 0x1A, 0x1002);
        break;
    case 0x1002:
        ((SpriteState767C *)context)->object->flags |= 0x2000;
        func_00262830(0x1003);
        /* Fall through. */
    case 0x1003:
        if (((SpriteState767C *)context)->ready != 0) {
            func_00262830(0x1005);
        }
        break;
    case 0x1004:
        ((SpriteState767C *)context)->ready = 1;
        break;
    case 0x1005:
        ((SpriteState767C *)context)->object->flags &= ~0x2000;
        func_0026241C((u8 *)((SpriteState767C *)context)->object, 0x2C, 0x3A);
        func_00262830(0x1006);
        break;
    }
    return 0;
}

s32 func_002A7834(u16 message, u8 *context)
{
    switch (message) {
    case 0x101:
        D_801CFC70 = 0;
        func_00262B68();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        func_00262830(0x1000);
        break;
    case 0x1000:
        e09_byte_80220F68 = *(f32 *)context;
        e09_pointer_80220F6C = *(f32 *)(context + 4);
        e09_u16_80220F70 = *(f32 *)(context + 8);
        ((SpriteHandles *)context)->firstHandle = func_00262AB0(func_002A74C0);
        func_00262C64(0x105, 0x1003);
        break;
    case 0x1003: {
        SpriteObject *object = (SpriteObject *)func_0026a45c(0x1AD);
        u8 *transform;
        object->field_0C = 10000;
        object->flags |= 0x9000;
        transform = (u8 *)&object->x;
        func_0025F058(D_80220EE0, transform);
        func_0025F150(transform, context);
        func_00262AB0(func_002A7A6C);
        func_00208DC8(&D_800EB240, 0x1F9);
        func_00262C64(0x10, 0x1001);
        break;
    }
    case 0x1001: {
        SpriteObject *object = (SpriteObject *)func_0026abc8(0x1AB);
        object->flags |= 0x8000;
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        func_00262C64(0x16, 0x1002);
        break;
    }
    case 0x1002:
        e09_pointer_80220F6C = *(f32 *)context;
        e09_u16_80220F70 = *(f32 *)(context + 4);
        e09_byte_80220F74 = *(f32 *)(context + 8);
        ((SpriteHandles *)context)->secondHandle = func_00262AB0(func_002A767C);
        func_00262830(0x1004);
        break;
    case 0x1005:
        func_0026285C(((SpriteHandles *)context)->firstHandle, 0x1003);
        func_0026285C(((SpriteHandles *)context)->secondHandle, 0x1004);
        break;
    case 0x1004:
        break;
    }
    return 0;
}

s32 func_002A7A6C(u16 message)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        func_00262830(0x1010);
        break;
    case 0x1010:
        func_00262C64(10, 0x1100);
        break;
    case 0x1100:
        func_002600E8(4, (u16 *)D_80239140);
        func_00262C64(10, 0x1200);
        break;
    case 0x1200:
        func_002600E8(4, (u16 *)D_8023914C);
        func_00262C64(10, 0x101);
        break;
    }
    return 0;
}

void func_002A7B3C(u16 message, u8 *context)
{
    SpriteList *state = (SpriteList *)context;
    u32 index;

    switch (message) {
    case 0:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect;

            state->rects[D_80239158[index]]->field00 = func_00263F40;
            rect = state->rects[D_80239158[index]];
            rect->left = 0;
            rect->top = 0;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    case 1:
        break;
    case 2:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect = state->rects[D_80239158[index]];
            rect->left--;
            rect->top++;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    }
}

void func_002A7C4C(u16 message, u8 *context)
{
    SpriteList *state = (SpriteList *)context;
    u32 index;

    switch (message) {
    case 0:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect;

            state->rects[D_80239160[index]]->field00 = func_00263F40;
            rect = state->rects[D_80239160[index]];
            rect->left = 0;
            rect->top = 0;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    case 1:
        break;
    case 2:
        for (index = 0; index < 2; index++) {
            SpriteRect *rect = state->rects[D_80239160[index]];
            rect->left -= 1;
            rect->top += 1;
            rect->right = rect->left + 15;
            rect->bottom = rect->top + 15;
        }
        break;
    }
}

s32 func_002A7D60(u16 message, u8 *context);
s32 func_002A8050(u16 message, u8 *context);

typedef s32 (*EffectHandler)(u16 message, u8 *context);

const EffectHandler D_80239110[] = {
    func_002A7060, func_002A7834, func_002A7D60,
    func_002A8050, func_002A7060, func_002A7060,
};
static u8 s_pad_80239128[8] = { 0 };
static s32 D_80239130[2] = { 12, 13 };
static u8 s_pad_80239138[8] = { 0 };
static u16 D_80239140[6] = { 10, 230, 230, 230, 200, 0 };
static u16 D_8023914C[6] = { 10, 0, 0, 0, 0, 0 };
static s32 D_80239158[2] = { 2, 3 };
static s32 D_80239160[2] = { 0, 1 };
static u8 s_pad_80239168[8] = { 0 };
s32 D_80239170[4] = { 3, 4, 5, 6 };
