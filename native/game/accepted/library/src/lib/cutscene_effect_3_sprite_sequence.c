/*
 * Run cutscene effect 3 at the supplied position. Timed callbacks place
 * objects 0x1B2 through 0x1B7 and request sounds 0x201 and 0x202.
 */
#include "game/effect_dispatch_e07.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/scene_projection.h"
#include "game/sound_channel.h"

typedef struct {
    u8 pad_00[0xA];
    u16 flags;
    s32 field_0C;
    u8 pad_10[0xC];
    union {
        SceneVec3f position;
        f32 matrix[4][4];
    } transform;
} SpriteObject;

extern s8 D_801CFC70;
extern f32 e09_byte_80220F68;
extern f32 e09_pointer_80220F6C;
extern f32 e09_u16_80220F70;
extern u8 D_80220EE0[];
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;

static inline void place_sprite(SpriteObject *object, const SceneVec3f *position, u16 flags)
{
    object->flags |= flags;
    object->transform.position.x = position->x;
    object->transform.position.y = position->y;
    object->transform.position.z = position->z;
}

s32 func_002A8050(u16 msg, u8 *ctx)
{
    SceneVec3f *position = (SceneVec3f *)ctx;

    switch (msg) {
    case 0x101:
        D_801CFC70 = 0;
        func_00262B68();
        break;
    case 0x100: {
        /* Scalar pointers keep KMC's three loads interleaved with their stores. */
        f32 *x = &position->x;
        f32 *y = &position->y;
        f32 *z = &position->z;

        *x = e09_byte_80220F68;
        *y = e09_pointer_80220F6C;
        *z = e09_u16_80220F70;
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        SpriteObject *object;

        object = func_0026abc8(0x1B5);
        place_sprite(object, position, 0x8000);
        object = func_0026abc8(0x1B6);
        place_sprite(object, position, 0x8000);
        object = func_0026abc8(0x1B7);
        object->field_0C = -1000;
        place_sprite(object, position, 0x9000);
        func_00208DC8(&D_800EB240, 0x201);
        func_00262C64(0x2C, 0x1001);
        break;
    }
    case 0x1001: {
        SpriteObject *object = func_00269798(0x1B4);

        object->flags |= 0x8000;
        func_0025F058(D_80220EE0, object->transform.matrix);
        func_0025F150(object->transform.matrix, ctx);
        func_00262C64(0xC, 0x1002);
        break;
    }
    case 0x1002:
        place_sprite(func_0026abc8(0x1B3), position, 0x8000);
        func_00262C64(5, 0x1003);
        break;
    case 0x1003:
        place_sprite(func_0026abc8(0x1B2), position, 0x8000);
        func_00262C64(0x4B, 0x1004);
        break;
    case 0x1004:
        func_00208DC8(&D_800EB290, 0x202);
        func_00262C64(0xF, 0x101);
        break;
    }
    return 0;
}
