#ifndef LC_BODY_ACTOR_H
#define LC_BODY_ACTOR_H
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"

/* Director pose fields in the gaps of the shared BodyActor view. */
typedef struct {
    u8 values[16];
    s8 deltas[16];
    u8 reserved20[0x80];
    u8 transform[0x40];
    void (*update)(void *);
    s32 slot, source, owner, cursor, wait, frame;
    u8 reservedFC[0x20];
    float x, y, z;
    s32 offsetX, offsetY;
    float scale;
    s16 selector, previous, animation, side;
    u8 presentation, use_class;
    u8 reserved13E[7];
    u8 ground, variant, unitIndex, assigned, sourceIndex;
} PoseActor;

typedef char CheckPoseActorSize[sizeof(PoseActor) == sizeof(struct BodyActor) ? 1 : -1];
typedef struct {
    u32 key;
    s16 secondary;
    u16 unused;
} PoseMap;
extern u8 *lc_class_handles;
#endif
