#include "game/scenario_1a9290.h"
#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef struct RuntimeUnit RuntimeUnit;
extern u8 D_8021E1E8, D_801F365D;
extern s32 D_801F3658, D_801F0DE0, D_801F0DE8;
extern u8 D_801969BA[][11], D_801969B9[][11];
extern void func_00118D0C(RuntimeUnit *);
extern void func_00129918(void *);
extern void func_00147BDC(void *);
extern s32 func_00147DA0(s32 id);
extern void func_0015DF10(u32 id);

static __inline__ void unlink_unit(MapUnit *unit, s32 single)
{
    func_0010746C(unit);
    if (unit->flags & 0x20000) {
        unit->flags &= ~0x20000;
        D_8021E1E8 = 30;
    } else if (single) {
        unit->flags &= ~0x20;
    }
    if (unit->word_78 & 0x10) {
        g_map_unit_ptrs[unit->words_7c[0]]->word_78 &= ~0x10;
    }
    unit->words_7c[0] = -1;
    unit->word_78 &= ~0x10;
    unit->flags &= ~0x02000000;
}

static __inline__ void finish_unit(MapUnit *unit)
{
    func_00118D0C((RuntimeUnit *)unit);
    unit->flags = (unit->flags & ~1) | 0x20;
    func_00129918(unit);
    func_00147BDC(unit);
}

s32 func_001B0B0C(s32 group)
{
    MapUnit *unit, *leader;
    s32 row, all_ready;
    s32 i;
    s32 finished = 0;
    if (group < 0) return 0;
    leader = g_map_unit_ptrs[group];
    switch (D_8021E1E8) {
    case 0:
        D_8021E1E8++;
        if (!(leader->flags & 0x40)) {
            unlink_unit(leader, 1);
        } else {
            u32 member_row = func_0012E968(leader);
            u8 *members;
            D_8021E1E8 = 2;
            for (i = 0; i < 5; i++) {
                members = D_801969BA[member_row];
                if (members[i] != 0xFF) {
                    unit = g_map_unit_ptrs[members[i]];
                    unlink_unit(unit, 0);
                }
            }
        }
        func_0015DF10(0x17C);
        break;
    case 1:
        unit = leader;
        if (!(unit->flags & 0x40)) {
            if (!func_00147DA0((s32)unit)) break;
            finish_unit(unit);
        } else {
            u8 *members;
            row = func_0012E968(unit);
            all_ready = 1;
            members = D_801969BA[row];
            for (i = 0; i < 5; i++) {
                if (members[i] != 0xFF) {
                    unit = g_map_unit_ptrs[members[i]];
                    if (func_00147DA0((s32)unit)) finish_unit(unit);
                    else all_ready = 0;
                }
            }
            if (!all_ready) break;
            D_801969B9[row][0] &= ~4;
        }
        D_8021E1E8 = 0;
        D_801F3658 = -1;
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F365D &= ~1;
        finished = 1;
        break;
    default:
        unit = leader;
        if (--D_8021E1E8 == 1) {
            if (!(unit->flags & 0x40)) {
                unit->flags &= ~0x20;
            } else {
                u8 *members = D_801969BA[func_0012E968(unit)];
                for (i = 0; i < 5; i++) {
                    if (members[i] != 0xFF) g_map_unit_ptrs[members[i]]->flags &= ~0x20;
                }
            }
        }
        break;
    }
    return finished;
}
