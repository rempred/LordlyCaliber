#ifndef OB64_OVL08_MARKER_SCENE_H
#define OB64_OVL08_MARKER_SCENE_H
#include "game/ovl08_marker.h"

#include "game/ovl08_camera.h"

typedef struct {
    u32 flags;
    u8 group, pad_05[3];
    float x, y, z;
    s32 cell;
    float heading;
    u8 pad_1c[0x80 - 0x1c];
    s32 target;
    u8 pad_84[0xB8 - 0x84];
    u8 effect, remaining;
} Ovl08SceneUnit;

typedef struct {
    u8 flags, pad;
    u16 value;
} Ovl08UnitRequest;

typedef struct {
    float x, y, scale_x, scale_y;
    s32 depth, sort_key;
} Ovl08Projection;

#define OVL08_UNIT(marker) ((Ovl08SceneUnit *)(marker)->unit)
#define OVL08_PROJECTION(marker) ((Ovl08Projection *)(marker)->transform)
extern s32 D_801F3658, D_801F0DE0, D_801FDA38;
extern u8 D_801FDA30, D_801FDA31;
extern Ovl08UnitRequest *D_801FDA3C;
void func_00147720(Ovl08Marker *marker);
void func_001479D0(DisplayUnit *unit);
void func_00148864(s32 count, Ovl08Marker **visible);
#endif
