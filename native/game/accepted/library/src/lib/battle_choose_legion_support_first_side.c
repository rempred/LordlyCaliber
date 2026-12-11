#include "game/army_records.h"

typedef struct {
    u8 unk00[0x11];
    u8 cls;
    u8 baseCls;
    u8 level;
    u8 gender;
    u16 maxHp;
    u16 hp;
    u8 element;
    u8 alignment;
    u16 str;
    u16 vit;
    u16 intl;
    u16 men;
    u16 agi;
    u16 dex;
    u8 luck;
    u16 items[4];
    u8 fatigue;
    u8 status;
} Character;
typedef struct {
    Character c;
    u8 unk34[4];
} PlayerChar;
extern PlayerChar D_80193BC0_copy[];
extern Character D_80195560_copy[];
u8 *D_801E14C0(s32 side);
/* Compare the first members' intelligence, favoring the side with a record when only one exists. */
s32 battle_choose_legion_support_first_side(void) {
    u8 *first_source = D_801E14C0(0);
    u8 *second_source = D_801E14C0(1);
    if (first_source != ((void *)0) && second_source == ((void *)0)) {
        return 0;
    }
    if (first_source == ((void *)0) && second_source != ((void *)0)) {
        return 1;
    }
    return D_80193BC0_copy[g_squad_records[first_source[2]].members[0]].c.intl < D_80195560_copy[g_squad_records[second_source[2]].members[0]].intl;
}
