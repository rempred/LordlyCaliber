#ifndef OB64_GAME_OVL09_STAT_TABLES_H
#define OB64_GAME_OVL09_STAT_TABLES_H

#include "common/types.h"

typedef struct {
    u16 w;
    u16 h;
    s16 s;
    s16 t;
} Icon151;

typedef struct {
    s32 cms;
    s32 cmt;
    s32 masks;
    s32 maskt;
} TexMode151;

typedef struct {
    float v[3];
} Mult151;

extern Icon151 D_80213180[];
extern TexMode151 D_80213588[];
extern const Mult151 D_80214CC4;
extern const Mult151 D_80214CD0;
extern const char s_ovl09EmptyLabel[4];

#endif
