#ifndef OB64_OVL16_MEMBERS_H
#define OB64_OVL16_MEMBERS_H
#include "game/ovl16_callbacks.h"
#include "common/types.h"

typedef struct {
    u8 unk00;
    u8 flags;
    u8 members[5];
    u8 unk07[18];
} SquadRec;

extern u8 D_801976DC;
extern SquadRec g_func_001957D0_source_records[];
extern u8 *D_8022D150[];

#endif
