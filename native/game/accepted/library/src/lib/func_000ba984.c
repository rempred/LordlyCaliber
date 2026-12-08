#include "game/army_org.h"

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
    u8 pad[4];
} PlayerChar;
extern PlayerChar D_80193BC0_copy[];

void func_000ba984(u8 k) {
    s32 i;
    u8 r;
    switch (k) {
        case 0:
            for (i = 1, r = 1; i < ARMY_ORG_WORKSPACE->member_count; i++, r++) {
                D_80193BC0_copy[(g_army_org_workspace + i)[0x1A2E]].pad[0] = r;
            }
            break;
        case 1:
            for (i = 0, r = 1; i < ARMY_ORG_WORKSPACE->squad_count; i++, r++) {
                ARMY_ORG_WORKSPACE->squads[(g_army_org_workspace + i)[0x1A92]].number = r;
            }
            break;
        case 2:
            for (i = 0, r = 1; i < ARMY_ORG_WORKSPACE->legion_count; i++, r++) {
                ARMY_ORG_WORKSPACE->legions[(g_army_org_workspace + i)[0x1AB0]].number = r;
            }
            break;
    }
}
