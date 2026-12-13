#ifndef OB64_GAME_OVL09_LEGION_LIST_H
#define OB64_GAME_OVL09_LEGION_LIST_H

#include "game/army_records.h"
#include "ovl09_legion_slot.h"

typedef struct {
    u8 key, index, member, flags;
    s32 field04;
    void *record;
} LegionListItem;

typedef struct {
    void *record;
    u8 group, key, field06, sort_key, count, members[7];
} LegionListEntry;

u8 stage_map_build_selection_legion_list(LegionRecord *groups, s32 count, LegionListEntry *entries,
                  LegionListItem *items, s32 item_count);

#include "game/map_unit.h"

typedef struct {
    s32 a;
    u8 key;
    u8 pad[3];
    s32 c;
} SortRec;

typedef struct {
    u8 unk0[0x15];
    u8 count;
    u8 unk16[2];
    u8 *members;
    u16 flags;
    u8 unk1E[6];
} Group151;

typedef struct {
    Group151 *g;
    u8 count;
    u8 start;
} GroupOut151;

typedef struct {
    u8 unk0;
    u8 id;
    u8 unk2[10];
} Ref151;

typedef struct {
    void *record_or_fallback;
    u8 source_id;
    u8 priority;
    u8 record_kind;
    u8 trailing;
} CompactSelectionEntry;

u8 stage_map_build_selection_unit_list(MapUnit **units, s32 unit_count, SortRec *entries);
u8 stage_map_build_selection_site_list(Group151 *groups, s32 count, GroupOut151 *output, Ref151 *items, s32 item_count);
u8 stage_map_build_ordered_selection_list(SortRec *previous_entries, s32 primary_pool_count, CompactSelectionEntry *entries, MapUnit **units);

#endif
