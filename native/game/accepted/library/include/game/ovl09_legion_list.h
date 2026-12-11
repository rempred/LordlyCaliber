#ifndef OB64_GAME_OVL09_LEGION_LIST_H
#define OB64_GAME_OVL09_LEGION_LIST_H

#include "game/army_records.h"

typedef struct {
    u8 key, index, member, flags;
    s32 field04;
    void *record;
} LegionListItem;

typedef struct {
    void *record;
    u8 group, key, field06, sort_key, count, members[7];
} LegionListEntry;

u8 func_00158E04(LegionRecord *groups, s32 count, LegionListEntry *entries,
                  LegionListItem *items, s32 item_count);

#endif
