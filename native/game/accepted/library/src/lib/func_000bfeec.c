#include "game/character_record.h"

extern u8 *D_80196AF8;
extern u8 D_80193BD1[][56];
extern u8 func_00043dc4(s32, s32);

static inline u8 *squad_row(u8 index)
{
    return D_80196AF8 + (0x117C + index * 54);
}

static inline int special_class(u8 member)
{
    int result = 0;
    if (member >= 100 || member == 0) {
        /* Reserve entries have no character class here. */
    } else {
        u8 cls = D_80193BD1[member][0];
        if ((u8)(cls - 0x51) < 3)
            result = 1;
        else if (cls == 0xA3)
            result = 1;
    }
    if (result) return 1;
    return 0;
}

static inline u8 leader_available(u8 *row)
{
    CharacterRecord *character = &D_80193BC0[(row + row[3])[4]].record;
    u8 available = 1;
    if (!character->primary_class_id || (character->status_flags & 4) || !character->hp)
        available = 0;
    return available;
}

static inline int leader_class(u8 squad)
{
    u8 *selected = squad_row(squad);
    CharacterRecord *leader = &D_80193BC0[(selected + selected[3])[4]].record;
    return func_00043dc4(leader->primary_class_id, leader->secondary_class_id) == 2;
}

static inline int special_squad(u8 squad)
{
    u8 *base = D_80196AF8;
    u8 *row = base + squad * 54;
    u8 member = (row + row[0x117F])[0x1180];
    if (special_class(member)) return 1;
    return 0;
}

s32 func_000bfeec(u8 squad, u8 checks, u8 mode)
{
    s32 result = -1;
    u8 *row = squad_row(squad);

    if (checks & 8)
        result = squad >= 129 ? 4 : -1;
    if (result >= 0) return result;
    if (row[3] == 255) result = 0;
    if (result >= 0) return result;
    if ((checks & 1) && (row[1] & 0x10)) result = 1;
    if (result >= 0) return result;
    if (checks & 2) {
        if (special_squad(squad)) result = 2;
    }
    if (result >= 0) return result;
    if (checks & 4) {
        if (leader_class(squad))
            result = 3;
    }
    if (result >= 0) return result;
    if (checks & 16) {
        switch (mode) {
        case 1:
            if (row[1] & 2) result = 5;
            else if (!leader_available(row)) result = 6;
            break;
        case 2:
            if ((row[1] & 16) && !leader_available(row)) result = 5;
            break;
        }
    }
    return result;
}
