#include "common/types.h"
#include "game/loader_scene.h"

typedef float f32;

typedef struct {
    void *field00;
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
    s32 firstHandle, secondHandle;
} SpriteHandles;

extern f32 e09_byte_80220F68;
extern f32 e09_pointer_80220F6C;
extern f32 e09_u16_80220F70;
extern u8 D_80220EE0[];
extern u8 g_func_0015DF10_match[];
extern u8 g_func_0015DF10_default[];
extern u8 D_8020F390[];
extern s32 D_80239130[2];
extern f32 e09_byte_80220F74;
extern u8 D_801CFC70;
extern u8 D_80239140[];
extern u8 D_8023914C[];
extern s32 D_80239158[2];
extern s32 D_80239160[2];

void D_8020DFB8(void);
void D_8020DC80(short state);
void D_8020E0B4(s32 a, s32 b);
u8 *D_80214BE8(s32 id);
u8 *D_80214C84(s32 id, void (*fn)(u16, u8 *));
u8 *D_80216018(s32 id);
void D_8020A4A8(u8 *a, u8 *b);
void D_8020A5A0(u8 *a, u8 *b);
void D_8020D86C(u8 *o, s32 a, s32 b);
void D_8020D884(u8 *o);
void D_801C5938(void *bank, s32 se);
void D_8020D814(u8 *o);
void D_8020E0E4(u8 *o, s32 a, s32 b);
s32 D_8020DF00(s32 (*fn)(u16, u8 *));
void D_8020DCAC(s32 h, u16 message);
u8 *D_802158AC(s32 id);
void D_8020B538(s32 a, u8 *s);

void func_002A73B4(u16 message, u8 *context);
s32 func_002A7A6C(u16 message);
void func_002A7B3C(u16 message, u8 *context);

s32 func_002A7060(u16 message, u8 *context)
{
    switch (message) {
    case 0x101:
        D_8020DFB8();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        ((SpritePairState *)context)->ready = 0;
        D_8020DC80(0x1000);
        break;
    case 0x1000:
        D_8020A4A8(D_80220EE0, ((SpritePairState *)context)->field_10);
        D_8020A5A0(((SpritePairState *)context)->field_10, context);
        D_801C5938(g_func_0015DF10_match, 0x1F2);
        /* Fall through. */
    case 0x1001:
        ((SpritePairState *)context)->first = (SpriteObject *)D_80214C84(0x1A8, func_002A73B4);
        ((SpritePairState *)context)->first->flags |= 0x8000;
        D_8020D86C((u8 *)((SpritePairState *)context)->first, 0x96, 0xAA);
        D_8020A4A8(((SpritePairState *)context)->field_10, (u8 *)&((SpritePairState *)context)->first->x);
        D_8020E0B4(4, 0x1002);
        break;
    case 0x1002: {
        SpriteObject *object = (SpriteObject *)D_80214BE8(0x1A9);
        object->flags |= 0x8000;
        D_8020A4A8(((SpritePairState *)context)->field_10, (u8 *)&object->x);
        D_8020E0B4(0x49, 0x1003);
        break;
    }
    case 0x1003:
        ((SpritePairState *)context)->second = (SpriteObject *)D_80214BE8(0x1A6);
        ((SpritePairState *)context)->second->flags |= 0x1000;
        D_8020D86C((u8 *)((SpritePairState *)context)->second, 0x48, 0x5C);
        ((SpritePairState *)context)->second->field_0C = -10000;
        D_8020A4A8(((SpritePairState *)context)->field_10, (u8 *)&((SpritePairState *)context)->second->x);
        D_801C5938(g_func_0015DF10_default, 0x1F3);
        D_8020DC80(0x1004);
        break;
    case 0x1004:
        if (((SpritePairState *)context)->ready != 0) {
            D_8020D884((u8 *)((SpritePairState *)context)->first);
            D_8020D884((u8 *)((SpritePairState *)context)->second);
            D_8020DC80(0x1005);
        }
        break;
    case 0x1005:
        if (((SpritePairState *)context)->first->field_10 >= 0xAA) {
            D_801C5938(g_func_0015DF10_default, 0x1F4);
            D_8020E0B4(0x8D, 0x1006);
        }
        break;
    case 0x1006: {
        SpriteObject *object = (SpriteObject *)D_80216018(0x1A4);
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        D_801C5938(g_func_0015DF10_default, 0x1F5);
        D_8020E0B4(0x1C, 0x1007);
        break;
    }
    case 0x1007: {
        SpriteObject *object = (SpriteObject *)D_80216018(0x1A7);
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        D_8020E0B4(0x1A, 0x1008);
        break;
    }
    case 0x1008: {
        SpriteObject *object = (SpriteObject *)D_80216018(0x1A5);
        object->flags |= 0x8000;
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        D_8020E0B4(0x3C, 0x101);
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

            state->rects[D_80239130[index]]->field00 = D_8020F390;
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
            D_8020D814((u8 *)((SpriteState74C0 *)context)->object);
        }
        D_8020DFB8();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        ((SpriteState74C0 *)context)->object = 0;
        ((SpriteState74C0 *)context)->ready = 0;
        D_8020DC80(0x1000);
        break;
    case 0x1000:
        object = (SpriteObject *)D_80214C84(0x1AA, func_002A7B3C);
        ((SpriteState74C0 *)context)->object = object;
        transform = (u8 *)&object->x;
        D_8020A4A8(D_80220EE0, transform);
        D_8020A5A0(transform, context);
        D_801C5938(g_func_0015DF10_match, 0x1F8);
        D_8020E0E4((u8 *)((SpriteState74C0 *)context)->object, 0x146, 0x1001);
        break;
    case 0x1001:
        ((SpriteState74C0 *)context)->object->flags |= 0x2000;
        D_8020DC80(0x1002);
        /* Fall through. */
    case 0x1002:
        if (((SpriteState74C0 *)context)->ready != 0) {
            D_801C5938(g_func_0015DF10_match, 0x1F9);
            D_8020DC80(0x1004);
        }
        break;
    case 0x1003:
        ((SpriteState74C0 *)context)->ready = 1;
        break;
    case 0x1004:
        ((SpriteState74C0 *)context)->object->flags &= ~0x2000;
        D_8020D86C((u8 *)((SpriteState74C0 *)context)->object, 0x158, 0x166);
        D_8020DC80(0x1005);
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
            D_8020D814((u8 *)((SpriteState767C *)context)->object);
        }
        D_8020DFB8();
        break;
    case 0x100:
        *(f32 *)context = e09_pointer_80220F6C;
        *(f32 *)(context + 4) = e09_u16_80220F70;
        *(f32 *)(context + 8) = e09_byte_80220F74;
        ((SpriteState767C *)context)->object = 0;
        ((SpriteState767C *)context)->ready = 0;
        D_8020DC80(0x1000);
        break;
    case 0x1000:
        object = (SpriteObject *)D_80214C84(0x1AC, func_002A7C4C);
        ((SpriteState767C *)context)->object = object;
        object->flags |= 0x1000;
        ((SpriteState767C *)context)->object->field_0C = -30000;
        transform = (u8 *)&((SpriteState767C *)context)->object->x;
        D_8020A4A8(D_80220EE0, transform);
        D_8020A5A0(transform, context);
        D_8020E0E4((u8 *)((SpriteState767C *)context)->object, 0x1A, 0x1002);
        break;
    case 0x1002:
        ((SpriteState767C *)context)->object->flags |= 0x2000;
        D_8020DC80(0x1003);
        /* Fall through. */
    case 0x1003:
        if (((SpriteState767C *)context)->ready != 0) {
            D_8020DC80(0x1005);
        }
        break;
    case 0x1004:
        ((SpriteState767C *)context)->ready = 1;
        break;
    case 0x1005:
        ((SpriteState767C *)context)->object->flags &= ~0x2000;
        D_8020D86C((u8 *)((SpriteState767C *)context)->object, 0x2C, 0x3A);
        D_8020DC80(0x1006);
        break;
    }
    return 0;
}

s32 func_002A7834(u16 message, u8 *context)
{
    switch (message) {
    case 0x101:
        D_801CFC70 = 0;
        D_8020DFB8();
        break;
    case 0x100:
        *(f32 *)context = e09_byte_80220F68;
        *(f32 *)(context + 4) = e09_pointer_80220F6C;
        *(f32 *)(context + 8) = e09_u16_80220F70;
        D_8020DC80(0x1000);
        break;
    case 0x1000:
        e09_byte_80220F68 = *(f32 *)context;
        e09_pointer_80220F6C = *(f32 *)(context + 4);
        e09_u16_80220F70 = *(f32 *)(context + 8);
        ((SpriteHandles *)context)->firstHandle = D_8020DF00(func_002A74C0);
        D_8020E0B4(0x105, 0x1003);
        break;
    case 0x1003: {
        SpriteObject *object = (SpriteObject *)D_802158AC(0x1AD);
        u8 *transform;
        object->field_0C = 10000;
        object->flags |= 0x9000;
        transform = (u8 *)&object->x;
        D_8020A4A8(D_80220EE0, transform);
        D_8020A5A0(transform, context);
        D_8020DF00((s32 (*)(u16, u8 *))func_002A7A6C);
        D_801C5938(g_func_0015DF10_match, 0x1F9);
        D_8020E0B4(0x10, 0x1001);
        break;
    }
    case 0x1001: {
        SpriteObject *object = (SpriteObject *)D_80216018(0x1AB);
        object->flags |= 0x8000;
        object->x = *(f32 *)context;
        object->y = *(f32 *)(context + 4);
        object->z = *(f32 *)(context + 8);
        D_8020E0B4(0x16, 0x1002);
        break;
    }
    case 0x1002:
        e09_pointer_80220F6C = *(f32 *)context;
        e09_u16_80220F70 = *(f32 *)(context + 4);
        e09_byte_80220F74 = *(f32 *)(context + 8);
        ((SpriteHandles *)context)->secondHandle = D_8020DF00(func_002A767C);
        D_8020DC80(0x1004);
        break;
    case 0x1005:
        D_8020DCAC(((SpriteHandles *)context)->firstHandle, 0x1003);
        D_8020DCAC(((SpriteHandles *)context)->secondHandle, 0x1004);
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
        D_8020DFB8();
        break;
    case 0x100:
        D_8020DC80(0x1010);
        break;
    case 0x1010:
        D_8020E0B4(10, 0x1100);
        break;
    case 0x1100:
        D_8020B538(4, D_80239140);
        D_8020E0B4(10, 0x1200);
        break;
    case 0x1200:
        D_8020B538(4, D_8023914C);
        D_8020E0B4(10, 0x101);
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

            state->rects[D_80239158[index]]->field00 = D_8020F390;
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

            state->rects[D_80239160[index]]->field00 = D_8020F390;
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
