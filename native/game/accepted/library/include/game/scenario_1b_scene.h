#ifndef OB64_SCENARIO_1B_SCENE_H
#define OB64_SCENARIO_1B_SCENE_H
#include "game/scenario_1b_sprite.h"
#include "game/cutscene_panels.h"

typedef struct ParticleNode {
    u8 active, field01, field02;
    s8 duration;
    s32 count;
    u8 first[56], second[56];
    float x, y;
    struct ParticleNode *previous, *next;
} ParticleNode;
typedef struct {
    s32 list, slot, primary, mirror, x, y, timer;
    u8 active, pad[3];
} SpritePosition;
typedef struct {
    s32 list, slot, primary, mirror;
    float x, y;
    s32 timer;
    u8 active, pad[3];
    float vx, vy;
} MovingSlot;
extern ParticleNode *D_8021CB28;
extern SpritePosition D_8021CA10[];
extern MovingSlot D_8021CAB0[];
extern SprSet **D_8021CA08;
void func_001B2670(void);
void func_001B29CC(void);
void func_001B2DCC(void);
void func_001B3ED8(void);
u8 func_001B46B8(u8 red, u8 green, u8 blue, s32 distance, s32 range, u8 light_red, u8 light_green,
                 u8 light_blue, u8 intensity, u8 duration);
void func_001B4B84(Panel *panel, s32 page);
void func_001B4F74(Panel *panel, s32 page);
void func_001B60AC(Panel *panel, s32 page);
void func_001B6538(void);
u8 func_001B7414(void);
void func_001B924C(SprSet **sets, s32 list, s32 slot, s32 primary, s32 mirrored, s32 origin_x,
                   s32 origin_y);
#endif
