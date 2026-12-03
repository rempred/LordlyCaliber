typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef float f32;
typedef struct BattleObj {
    u8 unk00[0x18];
    s32 unk18;
    u8 unk1C[0x28];
    s32 unk44;
} BattleObj;
#include "game/battle_roster_types.h"
typedef BattleRosterRecord BattleUnit;
f32 func_00234E68(BattleUnit *a, BattleUnit *b);
s8 D_8016F6FC(u16 id);
s8 D_8016F74C(u16 id);
extern inline s8 ItemBonus6FC(u16 id) { return id != 0 ? D_8016F6FC(id) : 0; }
extern inline s16 BattleUnitItemSum6FC(BattleUnit *u) { s16 s; if (u == ((void *)0)) { return 0; } s = ItemBonus6FC(u->equipment_slot_0); if (u->equipment_slot_1 != 0) { s += D_8016F6FC(u->equipment_slot_1); } if (u->equipment_slot_2 != 0) { s += D_8016F6FC(u->equipment_slot_2); } return u->equipment_slot_3 != 0 ? s + D_8016F6FC(u->equipment_slot_3) : s; }
extern inline s8 ItemBonus74C(u16 id) { return id != 0 ? D_8016F74C(id) : 0; }
extern inline s16 BattleUnitItemSum74C(BattleUnit *u) { s16 s; if (u == ((void *)0)) { return 0; } s = ItemBonus74C(u->equipment_slot_0); if (u->equipment_slot_1 != 0) { s += D_8016F74C(u->equipment_slot_1); } if (u->equipment_slot_2 != 0) { s += D_8016F74C(u->equipment_slot_2); } return u->equipment_slot_3 != 0 ? s + D_8016F74C(u->equipment_slot_3) : s; }
unsigned char D_8016D3F8(int, int);
s32 func_00235FE0(BattleUnit *a, BattleUnit *b) {
    f32 p = (unsigned char)D_8016D3F8((unsigned char)(b->primary_class_id.word),(unsigned char)(b->secondary_class_id.word)) / 20.0f;
    p *= (f32)(b->mentality + BattleUnitItemSum74C(b) + 25) / 25.0f;
    p *= (f32)(b->intelligence + BattleUnitItemSum6FC(b) + 100) / 100.0f;
    p *= (func_00234E68(a, b) + 100.0f) / 100.0f;
    return p;
}
