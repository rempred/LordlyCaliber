#ifndef OB64_GAME_ARMY_ORG_WINDOW_H
#define OB64_GAME_ARMY_ORG_WINDOW_H

#include "game/army_org.h"

typedef void (*ArmyOrgWindowCallback)(s32 first, s32 second, u8 third);

typedef struct {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u8 rgba[4];
} ArmyOrgWindowVertex;

typedef struct ArmyOrgWindow {
    ArmyOrgWindowCallback callback;
    ArmyOrgWindowCallback alternate;
    ArmyOrgWindowCallback pending;
    s32 current[4];
    s32 target[4];
    s32 start[4];
    float position[4];
    float delta[4];
    u16 move_frames;
    u16 fade_frames;
    ArmyOrgWindowVertex vertices[4];
    u8 reserved_A0[0x40];
    s16 alpha, alternate_alpha, fade_step;
    u8 flags;
    u8 field_E7;
    u16 mode;
    u16 type;
    u8 order;
    u8 field_ED;
    u16 id;
    u8 field_F0;
    u8 reserved_F1[3];
    void *data;
    u8 reserved_F8[0x10];
} ArmyOrgWindow;

typedef struct ArmyOrgWindowList {
    u8 reserved_00[0x650];
    ArmyOrgWindow windows[10];
    u16 count;
} ArmyOrgWindowList;

typedef char ArmyOrgWindow_size[(sizeof(ArmyOrgWindow) == 0x108) ? 1 : -1];
#define ARMY_ORG_WINDOWS ((ArmyOrgWindowList *)g_army_org_workspace)
#endif
