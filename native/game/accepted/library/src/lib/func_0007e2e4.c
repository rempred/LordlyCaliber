#include "game/character_record.h"
#include "game/member_sprite_count.h"

typedef struct { u8 number, flags, pad[9]; } Legion;
typedef struct { u8 number, flags, pad[23]; } Squad;
extern u8 D_801969B8[], D_801971F0[];
extern u16 D_80190EBC[];
extern u8 D_80191010[];
void func_00041674(void);

static inline s16 scaled_hp(s32 rank, s16 third, CharacterRecord *base)
{
    if (rank < 3) {
        /* The retail zero path tests the low byte before the widened value. */
        if ((u8)rank == 0) {
            if (rank) return base->max_hp;
            return (u16)rank;
        }
        return third * rank;
    }
    return base->max_hp;
}

void func_0007e2e4(void)
{
    s32 i, total, count;
    s16 third;
    CharacterRecord *base;
    s32 slot;
    u16 *hp;
    Legion *legion;
    Squad *squad;
    for (i = 0, legion = (Legion *)D_801969B8; i < 10; i++, legion++) ((volatile Legion *)legion)->flags &= 1;
    for (i = 0, squad = (Squad *)D_801971F0; i < 30; i++, squad++) ((volatile Squad *)squad)->flags &= 3;
    total = 0;
    i = 1;
    count = 0;
    for (; i < 100; i++) {
        CharacterRecord *row = &D_80193BC0[i].record;
        if (row->primary_class_id) {
            if (row->primary_class_id == 44)
                row->secondary_class_id = row->primary_class_id = 43;
            if (row->hp) row->hp = row->max_hp;
            row->fatigue = 0;
            row->status_flags &= 2;
            total += row->level;
            count++;
        }
    }
    if (count) total /= count;
    base = &D_80193BC0[0].record;
    func_8016F11C(base, (u8)total);
    third = (u32)D_80193BC0[0].record.hp / 3;
    i = 0;
    hp = &D_80190EBC[100];
    slot = 100;
    do {
        s32 rank = (u8)func_00040FF4(0, slot);
        *hp = scaled_hp(rank, third, base);
        hp++;
        *(D_80191010 + slot) = 0;
        slot++;
        i++;
    } while (i < 120);
    D_80190EBC[99] = base->max_hp;
    func_00041674();
}
