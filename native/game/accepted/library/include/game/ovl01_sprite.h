#ifndef OB64_GAME_OVL01_SPRITE_H
#define OB64_GAME_OVL01_SPRITE_H

#include "common/types.h"

typedef struct {
    u32 part_index;
    s32 x, y;
    u32 width, height, parameter;
    float scale_x, scale_y;
} SpritePart;

typedef struct {
    u32 count;
    s32 x, y;
    SpritePart parts[32];
    void *frames[32];
} SpriteEntry;

typedef struct {
    u32 count;
    SpriteEntry entries[3];
} SpriteTable;

typedef struct {
    u32 id, handle;
    u32 *p08;
    u32 kind, unk10, unk14, count, unk1C, unk20, unk24;
    u8 *p28, *p2C;
    u8 unk30[4];
    void **parts;
    u8 *p38, *p3C;
    void *p40, *p44;
    u8 *p48, *p4C;
    void *p50;
} Model6E;

Model6E *func_0006fe44(Model6E *, s32, s32, s32, s32, s32);
SpriteEntry *func_0006fa94(SpriteEntry *, Model6E *, s32, s32, s32, s32, s32, u32, s32);
SpriteTable *func_000702c0(s32, s32, s32, s32, s32, u32, s32);
SpriteTable *func_00070864(s32, s32, s32, s32, s32, u32);
SpriteTable *func_00070890(s32, s32, s32, s32, s32, u32);
SpriteTable *func_000708c0(s32, s32, s32, s32, s32, u32);
void func_000708f0(SpriteTable *);
void func_00070988(SpriteTable *, s32, s32);
u8 *func_0006e8d4(u8 *, u32);
u8 *func_0006e9f8(u8 *, u32);
u8 *func_0006eb9c(u8 *, u32);
u8 *func_0006f53c(u8 *, u32, u16 *, u8 *);
void D_80199E00(SpriteTable *);
u8 *D_80197F08(u8 *, u32);
#endif
