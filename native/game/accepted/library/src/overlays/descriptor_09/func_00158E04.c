#include "common/syncprintf.h"
#include "game/ovl09_legion_list.h"

/* The two list helpers use different views of the same records. */
typedef struct {
    s32 w0;
    u8 b[4];
    s32 w8, wC;
} Rec151_16;

typedef struct {
    u8 unk0[8], count, members[7];
} Set151;

typedef struct {
    u8 unk0[3], flags;
    s32 unk4, unk8;
} Item151;

extern u8 *D_80213778;
extern const char D_80214D54[];
void func_00159BAC(u8 *list, s16 count);
void func_00159C4C(Rec151_16 *entries, s16 count);
void func_00159D54(Set151 *entries, s32 count, Item151 *items, s32 item_count);

u8 func_00158E04(LegionRecord *groups, s32 count, LegionListEntry *entries,
                  LegionListItem *items, s32 item_count)
{
    u8 first_count = 0, second_end = 6;
    u8 group, item, slot;

    for (group = 0; group < count; group++) {
        u8 member, key_mask, written, dest;
        u8 key;
        LegionListEntry *out;

        if (!(groups[group].flags & 1)) {
            continue;
        }
        if (groups[group].flags & 0x80) {
            key_mask = 0;
            dest = second_end;
        } else {
            key_mask = 0x80;
            dest = first_count;
        }

        member = groups[group].squads[0];
        written = 0;
        if (!(g_squad_records[member].flags & 2)) {
            func_00023940(D_80214D54);
            for (;;) {}
        }
        key = g_squad_records[member].number | key_mask;
        for (item = 0; item < item_count; ++item) {
            if (items[item].index == key) {
                break;
            }
        }
        if (item >= item_count) {
            continue;
        }

        entries[dest].record = items[item].record;
        entries[dest].members[written] = item;
        ++written;
        items[item].flags |= 0x80;
        for (slot = 1; slot < 5; slot++) {
            member = groups[group].squads[slot];
            if (member >= 0xFFU) {
                continue;
            }
            key = g_squad_records[member].number | key_mask;
            for (item = 0; item < item_count; ++item) {
                if (items[item].index == key) {
                    break;
                }
            }
            if (item < item_count) {
                entries[dest].members[written] = item;
                ++written;
                items[item].flags |= 1;
            }
        }
        out = entries + dest;
        func_00159BAC(&out->members[1], written - 1);
        out->group = group | key_mask;
        out->count = written;
        out->key = groups[group].number;
        out->field06 = groups[group].field_07 & 3;
        out->sort_key = g_army_legion_order[group];
        if (key_mask) {
            first_count++;
        } else {
            second_end++;
        }
    }

    func_00159C4C((Rec151_16 *)entries, first_count);
    func_00159C4C((Rec151_16 *)(entries + 6), second_end - 6);
    for (slot = first_count, group = 6; group < second_end; ++group) {
        entries[slot] = entries[group];
        ++slot;
    }
    D_80213778[0x5F9] = first_count;
    func_00159D54((Set151 *)entries, slot, (Item151 *)items, item_count);
    return slot;
}
