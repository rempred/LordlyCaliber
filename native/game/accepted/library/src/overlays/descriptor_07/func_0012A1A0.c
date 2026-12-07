#include "game/unit_cleanup.h"
#include "game/character_record.h"

typedef struct {
    u8 reserved[0xA8];
    void *allocation;
    u8 tail[0x14];
} StageUnit;

typedef struct {
    u8 field00, flags, squads[5], remaining[4];
} Legion;

typedef struct {
    u8 field00, flags, members[5], remaining[18];
} Squad;

extern u8 D_801969BA[], D_801969BC[], D_801969BD[];
extern s32 D_801951A8;
extern StageUnit D_801910F0[];
extern u16 D_80190EBC[];
extern void *resource_free(void *);
extern void func_80093380(void *, u32);
extern Legion D_801969B8[];
#define LEGIONS D_801969B8
extern Squad D_801971F0[];
#define SQUADS D_801971F0
#define CHARACTERS D_80193BC0

void func_0012A1A0(void)
{
    int empty;
    int index;
    u8 *squads;
    u8 *commander;
    int row_offset;
    int offset_plus_one, offset_plus_two, offset_plus_three;
    u8 *squad_slot_zero;
    u8 *squad_slot_one;

    for (index = 0; index < D_801951A8; index++) {
        StageUnit *unit = &D_801910F0[index];
        func_0010746C(unit);
        if (unit->allocation) resource_free(unit->allocation);
        func_80093380(unit, sizeof(*unit));
    }

    index = 0;
    empty = 255;
    squad_slot_zero = D_801969BA;
    squad_slot_one = squad_slot_zero + 1;
    squads = squad_slot_zero;
    row_offset = 0;
    offset_plus_three = 3;
    offset_plus_two = 2;
    offset_plus_one = 1;
    /* This equivalent stride update keeps the independent row counters in retail order. */
    for (; index < 10;
         squads += 11, row_offset = sizeof(Legion) - (u32)-row_offset, offset_plus_three += 11,
         offset_plus_two += 11, index++, offset_plus_one += 11) {
        int slot;
        if (!(((Legion *)((u8 *)LEGIONS + row_offset))->flags & 1)) continue;
        ((Legion *)((u8 *)LEGIONS + row_offset))->flags &= ~4;
        if (((Legion *)((u8 *)LEGIONS + row_offset))->flags & 0x80) continue;
        slot = 0;
        {
            u8 *legion_base;
            u8 *squad_slot_two = D_801969BC;
            int legion_offset = ({ int value; do { value = row_offset; } while (0); value; });
            u8 *members = squads;
            u8 *next1 = (u8 *)((u32)offset_plus_one + (u32)squad_slot_one);
            u8 *next2 = (u8 *)((u32)offset_plus_one + (u32)squad_slot_two);
            u8 *next3 = (u8 *)((u32)offset_plus_one + (u32)D_801969BD);
            u8 *third = (u8 *)((u32)offset_plus_two + (u32)squad_slot_one);
            u8 *fourth = (u8 *)((u32)offset_plus_three + (u32)squad_slot_one);
            for (; slot < 5; slot++) {
                u8 member = members[slot];
                if (member != empty && !CHARACTERS[SQUADS[member].members[0]].record.hp) {
                    if (slot == 0) {
                        SQUADS[member].flags &= ~2;
                        legion_base = squad_slot_zero - 2;
                        func_80093380((u8 *)((u32)legion_offset + (u32)legion_base), sizeof(Legion));
                        break;
                    }
                    switch (slot) {
                    case 1:
                        members[slot] = *next1;
                        *next1 = *next2;
                        *next2 = *next3;
                        *next3 = empty;
                        slot--;
                        break;
                    case 2:
                        members[slot] = *third;
                        *third = empty;
                        slot--;
                        break;
                    case 3:
                        members[slot] = *fourth;
                        *fourth = empty;
                        slot--;
                        break;
                    case 4:
                        members[slot] = empty;
                        slot--;
                        break;
                    }
                }
            }
        }
        if (((Legion *)((u8 *)LEGIONS + row_offset))->squads[0] != empty) {
            u8 *cursor, *end, *followers_cursor, *member_end;
            int capacity = 0, followers;
            u16 *counts = D_80190EBC;
            commander = SQUADS[((Legion *)((u8 *)LEGIONS + row_offset))->squads[0]].members;
            member_end = commander + 5;
            do {
                int id = *commander++;
                if (id >= 100) capacity += counts[id] != 0;
            } while ((s32)commander < (s32)member_end);
            followers_cursor = squads + 1;
            followers = 0;
            end = squads + 5;
            do {
                followers += *followers_cursor++ != 255;
            } while ((s32)followers_cursor < (s32)end);
            if (capacity < followers) {
                slot = 4;
                cursor = squads + 4;
                do {
                    if (*cursor != empty) {
                        *cursor = empty;
                        followers--;
                    }
                    slot--;
                    cursor--;
                } while (capacity < followers && slot >= 0);
            }
        }
    }
    for (index = 0; index < 50; index++) SQUADS[index].flags &= ~4;
    {
        u16 *hp;
        u8 *status;
        index = 0;
        hp = &CHARACTERS[0].record.hp;
        status = &CHARACTERS[0].record.status_flags;
        for (; index < 99; index++) {
            *status &= ~4;
            CHARACTERS[index].record.fatigue = 0;
            if (*hp) *hp = CHARACTERS[index].record.max_hp;
            hp += 28;
            status += 56;
        }
    }
}
