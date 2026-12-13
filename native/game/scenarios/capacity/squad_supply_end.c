#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"
#ifdef LC_ENEMY_CAPACITY
#include "enemy-capacity.h"
#endif

extern s32 D_801F1070, D_801F361C;
extern u8 D_800E7AC3, D_8018F481;
extern u8 *lc_stage_grids[];
extern float D_801F0D98[4];
extern u16 D_801F36D8[][32];
extern void func_0013A558(u8, u8, u8 *, u8 *);
extern void func_0013AA40(u8, u8, u8 *, u8 *);
extern void func_0013B350(u8, u8, u8 *, u8 *);
extern s32 func_00123E38(s32, s32);
extern s32 func_00124018(s32, s32, s32);
extern s32 func_00124328(s32, s32);
extern void func_00121DA8(MapUnit *);

static CharacterRecord *supply_member(unsigned source, unsigned member)
{
#ifdef LC_ENEMY_CAPACITY
    if (lc_member_is_soldier(source, member)) return 0;
#else
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) return 0;
#endif
    return source < SQUAD_RECORD_COUNT ? &g_player_character_records[member].record
                                       : &g_scenario_character_records[member];
}

static int needs_supply(const CharacterRecord *row, int selector, int returning)
{
    int threshold;
    float ratio;
    if (!row || !row->hp || selector == 4) return 0;
    if (returning) return row->hp != row->max_hp || row->fatigue != 0;
    threshold = selector == 1 || selector == 2 ? 75 : 100;
    ratio = selector == 1 ? 0.75f : selector == 2 ? 0.5f : selector == 3 ? 0.25f : 0;
    return row->hp < ratio * row->max_hp || row->fatigue > threshold;
}

s32 func_00124520(MapUnit *unit, s32 selector, s32 member)
{
    return needs_supply(supply_member(unit->squad_index, member), selector,
                        unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP);
}

static int grid_cell(float x, float z)
{
    const float *bounds = D_801F0D98;
    int col = (int)((x - bounds[0]) * 64 / (bounds[2] - bounds[0]));
    int row = (int)((z - bounds[1]) * 64 / (bounds[3] - bounds[1]));
    return row * 64 + col;
}

static int reachable(MapUnit *unit, int cell)
{
    u8 region, allowed;
    int kind = unit->unit_kind;
    int terrain = lc_stage_grids[D_800E7AC3][cell];
    if (D_801F36D8[kind][terrain] == 0xFFFF) return 0;
    if (!D_801F361C) return 1;
#ifdef LC_MOVEMENT
    if (lc_movement_rule(kind, 2)) return 1;
#else
    if (kind == 1) return 1;
#endif
    switch (D_8018F481) {
    case 0x27: func_0013A558(unit->map_cell, cell, &region, &allowed); break;
    case 0x2F: case 0x30: case 0x3C: case 0x3D:
        func_0013AA40(unit->map_cell, cell, &region, &allowed); break;
    case 0x33: func_0013B350(unit->map_cell, cell, &region, &allowed); break;
    default: return 0;
    }
    return allowed != 0;
}

s32 func_0012469C(MapUnit *unit, float *output)
{
    int pass, index, selected = -1;
    float best = 1012.5f;
    for (pass = 0; pass < 2 && selected < 0; ++pass) {
        for (index = 0; index < D_801F1070; ++index) {
            const StageSiteRecord *site = &g_stage_site_records[index];
            float point[3], dx, dz, distance;
            if (!pass && !(site->field_06[23] & 4) && site->field_06[15]) continue;
            func_0012EA80(index, point);
            dx = point[0] - unit->pos[0];
            dz = point[2] - unit->pos[2];
            distance = dx * dx + dz * dz;
            if (!(distance < best) || point[0] < D_801F0D98[0] || point[0] > D_801F0D98[2] ||
                point[2] < D_801F0D98[1] || point[2] > D_801F0D98[3]) continue;
            if (!reachable(unit, grid_cell(point[0], point[2]))) continue;
            best = distance;
            selected = index;
        }
    }
    if (selected >= 0) func_0012EA80(selected, output);
    return selected;
}

static void begin_return(MapUnit *unit, float *point)
{
    int i;
    unit->flags |= MAP_UNIT_FLAG_PATH_B_SKIP;
    unit->bytes_bb[1] = unit->word_24;
    for (i = 0; i < 3; ++i) unit->floats_34[i + 3] = unit->dest_pos[i];
    unit->words_58[2] = unit->home_tile;
    if (unit->pos[0] == point[0] && unit->pos[2] == point[2])
        point[2] += point[2] + 0.0001f < D_801F0D98[3] ? 0.0001f : -0.0001f;
    func_001072B8(unit);
    unit->bytes_90[1] = 0;
    unit->bytes_90[2] = 0;
    unit->words_7c[1] = unit->words_7c[2] = -1;
    unit->words_7c[3] = 0;
    unit->flags &= ~2U;
    for (i = 0; i < 3; ++i) unit->waypoint_pos[i] = point[i];
    unit->word_24 = unit->field_20 = 1;
    unit->bytes_90[1] = 2;
    unit->words_7c[3] = 90;
    unit->flags = (unit->flags & ~(4U | 0x200U | MAP_UNIT_FLAG_HAS_DEST)) | 2U;
    unit->words_58[0] = grid_cell(point[0], point[2]);
}

s32 func_00124B98(MapUnit *unit)
{
    float point[3];
    int i, can_return, encountered = 0;
    int source = unit->squad_index, selector = unit->bytes_bb[0];
    if (unit->flags & 0x04000000) return 0;
    can_return = func_0012DA10(unit);
    for (i = 0; i < SQUAD_MEMBER_SLOT_COUNT; ++i) {
        int member = g_squad_records[source].members[i];
        CharacterRecord *row;
        if (!member) continue;
        row = supply_member(source, member);
        if (row && !row->hp) continue;
        if (func_00123E38(source, member)) return 1;
        if (row && (row->status_flags & CHARACTER_STATUS_PETRIFIED)) continue;
        if (func_00124018(source, selector, member)) return 2;
        if (func_00124328(source, member)) return 3;
        if (!can_return || (unit->flags & 0xC0) == MAP_UNIT_FLAG_LEGION_FOLLOWER ||
            (unit->flags & MAP_UNIT_FLAG_PLAYER) || !func_00124520(unit, selector, member)) continue;
        if (unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP) encountered = 1;
        else if (func_0012469C(unit, point) != -1) {
            begin_return(unit, point);
            return 4;
        }
    }
    if ((unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP) && !encountered) {
        int home = unit->words_58[2];
        unit->flags &= ~MAP_UNIT_FLAG_PATH_B_SKIP;
        for (i = 0; i < 3; ++i) point[i] = unit->floats_34[i + 3];
        func_00121DA8(unit);
        unit->word_24 = unit->bytes_bb[1];
        for (i = 0; i < 3; ++i) unit->dest_pos[i] = point[i];
        unit->home_tile = home;
    }
    return 0;
}
