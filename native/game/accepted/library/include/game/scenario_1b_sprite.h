#ifndef OB64_GAME_SCENARIO_1B_SPRITE_H
#define OB64_GAME_SCENARIO_1B_SPRITE_H

#include "common/types.h"

typedef float f32;
typedef struct {
    u32 id;
    s32 chunk;
    s32 *chunks;
    u32 kind;
    u32 byte10;
    u32 byte14;
    s32 count;
    s32 hdr1C;
    s32 hdr20;
    s32 hdr24;
    u8 *buf;
    u8 *bufEnd;
    s32 unk30;
    u8 *words;
    u8 *bytes38;
    u8 *bytes3C;
    void *res40;
    void *res44;
    u8 *bytes48;
    u8 *bytes4C;
    void *res50;
} SprRec;
typedef struct {
    u32 cell;
    s32 x;
    s32 y;
    u32 w;
    u32 h;
    u32 z;
    f32 u;
    f32 v;
} SprPart;
typedef struct {
    u32 idx;
    u32 n;
    SprPart part[1];
    void *img[1];
} SprFrame;

typedef struct {
    u32 n;
    u32 v[16];
    u32 id[16];
} SprList;
typedef struct {
    SprList l[2];
    u32 nFrames;
    SprFrame frames[16];
} SprSet;

u8 *func_001B7630(u8 *texture, u32 page);
u8 *scenario_end_get_sprite_alpha_plane(u8 *texture, u32 page);
u8 *scenario_end_decode_sprite_page(u8 *texture, u32 page);
u8 *scenario_end_expand_sprite_page_rgba(u8 *input, u32 page, u16 *table, u8 *attribute);
SprFrame *scenario_end_load_sprite_frame(SprFrame *out, SprRec *r, s32 cls, s32 b, s32 c, s32 d, s32 e, u32 idx);
SprRec *scenario_end_load_sprite_model(SprRec *o, s32 cls, s32 b, s32 c, s32 d, s32 e);

#endif
