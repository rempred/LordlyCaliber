#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern u8 D_801969BA[];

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
} Player132;

extern Player132 D_80193BC0_copy[];
extern Character D_80195560_copy[];

s32 stage_unit_has_fatigue_at_least_10(u8 *u) {
    MapUnit *unit = (MapUnit *)u;
    u8 max = 0;
    s32 i;
    s32 k;
    s32 id;
    u8 *l;

    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        for (i = 0; i < 5; i++) {
            id = g_squad_records[unit->squad_index].members[i];
            if (id != 0) {
                if (id < 100) {
                    if (unit->squad_index < 30) {
                        if (D_80193BC0_copy[id].c.hp != 0 && max < D_80193BC0_copy[id].c.fatigue) {
                            max = D_80193BC0_copy[id].c.fatigue;
                        }
                    } else {
                        if (D_80195560_copy[id].hp != 0 && max < D_80195560_copy[id].fatigue) {
                            max = D_80195560_copy[id].fatigue;
                        }
                    }
                }
            }
        }
    } else {
        l = &D_801969BA[func_0012E968(unit) * 11];
        for (k = 0; k < 5; k++) {
            if (l[k] != 0xFF) {
                for (i = 0; i < 5; i++) {
                    id = g_squad_records[l[k]].members[i];
                    if (id != 0) {
                        if (id < 100) {
                            if (unit->squad_index < 30) {
                                if (D_80193BC0_copy[id].c.hp != 0 && max < D_80193BC0_copy[id].c.fatigue) {
                                    max = D_80193BC0_copy[id].c.fatigue;
                                }
                            } else {
                                if (D_80195560_copy[id].hp != 0 && max < D_80195560_copy[id].fatigue) {
                                    max = D_80195560_copy[id].fatigue;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return !(max < 10);
}
