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
extern u8 D_80193BD1[][0x38];
unsigned char D_8016DEC4(int, int);

static inline int is_character_available(void *record) {
    Character *c = record;
    u8 r = 1;
    if (c->cls == 0 || (c->status & 4) || c->hp == 0) {
        r = 0;
    }
    return r;
}

u16 func_000bcc28(void) {
    s32 i;
    u16 n;
    for (i = 0, n = 0; i < 30; i++) {
        ArmyOrgSquad *g = (ArmyOrgSquad *)(g_army_org_workspace + (ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads) + i * sizeof(ArmyOrgSquad)));
        u8 l;
        if (g->leader == 0xFF) {
            continue;
        }
        l = g->members[g->leader];
        if (g->flags & 0x18) {
            continue;
        }
        if (D_8016DEC4(D_80193BD1[l][0], D_80193BD1[l][1]) != 2) {
            continue;
        }
        if (is_character_available(&D_80193BC0_copy[g->members[g->leader]].c) != 0) {
            n++;
        }
    }
    return n;
}
