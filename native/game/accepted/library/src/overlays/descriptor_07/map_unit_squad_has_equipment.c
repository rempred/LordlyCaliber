#include "game/army_records.h"
typedef float f32;
typedef struct {
    signed char *name;
    u8 size;
    u8 gender;
    u8 leadership;
    u16 hpBase;
    u8 hpGrowth;
    u16 strBase;
    u8 strGrowth;
    u16 vitBase;
    u8 vitGrowth;
    u16 intBase;
    u8 intGrowth;
    u16 menBase;
    u8 menGrowth;
    u16 agiBase;
    u8 agiGrowth;
    u16 dexBase;
    u8 dexGrowth;
    u8 luck;
    u8 alignment;
    u8 resist[7];
    u8 movement;
    u16 defaultItems[4];
    u8 lockedSlots;
    u8 attacks[3][2];
    u8 physAttack;
    u8 magicAttack;
    u8 physDefense;
    u8 magicDefense;
    u8 promotions[4];
    u8 baseClass;
    u8 element;
    u8 squadSlots;
} ClassData;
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
extern ClassData g_class_records[];
typedef struct {
    Character c;
    u8 unk34[4];
} PlayerChar;
extern PlayerChar D_80193BC0_copy[];
extern Character D_80195560_copy[];
s32 map_unit_squad_has_equipment(void *u, u16 id) {
    u8 sq;
    s32 player;
    u8 *m;
    u8 *end;
    if (id == 0) {
        return 0;
    found:
        return 1;
    }
    sq = ((u8 *)u)[4];
    player = sq < 30;
    m = g_squad_records[sq].members;
    end = m + 5;
    do {
        s32 k = *m;
        Character *c;
        ClassData *cls;
        if (k >= 100 || k == 0) {
            goto next;
        }
        if (player) {
            c = &D_80193BC0_copy[k].c;
        } else {
            c = &D_80195560_copy[k];
        }
        if (c->items[0] == id || c->items[1] == id || c->items[2] == id || c->items[3] == id) {
            goto found;
        }
        if (g_class_records[c->cls].baseClass != 0) {
            cls = &g_class_records[c->baseCls];
        } else {
            cls = &g_class_records[c->cls];
        }
        if (cls->defaultItems[0] == id || cls->defaultItems[1] == id || cls->defaultItems[2] == id ||
            cls->defaultItems[3] == id) {
            goto found;
        }
    next:
        m++;
    } while ((s32)m < (s32)end);
    return 0;
}
