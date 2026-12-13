#ifndef OB64_GAME_DESCRIPTOR_15_DRAW_ENTRY_H
#define OB64_GAME_DESCRIPTOR_15_DRAW_ENTRY_H

#include "common/types.h"
#include "game/battle_roster_types.h"

typedef struct Descriptor15DrawEntry {
    s32 (*draw)(struct Descriptor15DrawEntry *entry);
    s32 x, y, z;
    float depth;
    u8 type;
    u8 field15;
    s16 position[3], offset[3], initial_position[3];
    s16 field28[3], alpha;
    u8 field30[4];
    BattleRosterRecord *record;
    s32 resource_key;
    u8 field3C[0x48];
    struct Descriptor15DrawEntry *owner;
    u8 field88[0x28];
    s32 id;
    u32 flags;
} Descriptor15DrawEntry;

typedef struct {
    u8 field00[0x4F30];
    Descriptor15DrawEntry *entries[256];
    u32 count;
} Descriptor15DrawQueue;

typedef int (*Descriptor15Compare)(const void *, const void *);
void cutscene_slide_sort_records(void *base, int size, int count, Descriptor15Compare compare);
s32 cutscene_slide_draw_roster_pose(Descriptor15DrawEntry *entry, s32 mode, s32 flags, s32 unused, s32 x, s32 y);
s32 func_001E9D84(const void *left, const void *right);

#endif
