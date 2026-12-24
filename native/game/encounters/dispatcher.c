#include "game/stage_map_camera.h"
#include "game/map_unit.h"
extern u8 D_8018F481, D_800E7AC3;
#include "game/stage_map_parameters.h"
#include "game/stage_map_encounter_choices.h"
#include "game/unit_record_lookup.h"
extern u8 D_802305CC, D_802305CD;
extern u16 D_802305C0;
extern volatile s32 D_801F0E00;
extern s32 D_801F0E04;
extern void *D_8018F58C;
extern s32 D_801F0DE0, D_801F0DFC, D_801F3610;
extern u8 D_801F365D, D_801976BA, D_801968BD;
extern u8 *g_scenario_resource_containers[];
extern const u8 D_801ED740[];
extern s32 stage_is_id_3f_to_42(void);
extern s32 func_0005c110(s32);
extern u32 func_00022e60(void);
extern s32 map_unit_squad_has_equipment(void *, u16);

extern void func_0002de50(u32 rom, void *destination, u32 size);

typedef struct { u32 divisor, pass_count; } EncounterRoll;
typedef struct { EncounterRoll branch[2]; } EncounterRates;
typedef struct {
    EncounterRates global;
    u32 scenario_rom;
    u32 (*select)(u32 retail_class, u32 pool, u32 pair_index);
} EncounterPolicy;
extern const EncounterPolicy lc_rates;

void func_0013C060(void)
{
    u8 candidates[30];
    EncounterRates rates;
    const EncounterRates *active;
    const EncounterRoll *roll;
    s32 index, remaining, selected, weight;
    MapUnit *unit;
    u32 row;

    row = D_801E7E10[D_8018F481].encounter_index;
    if (row < 3) return;
    if (stage_is_id_3f_to_42() && D_8018F481 == 0x3F && D_802305CD) {
        MapUnit *early_unit;
        s32 early_value, early_index;
        void *early_parameter;
        s32 early_code;

        D_801F0E00 = D_802305CC;
        early_index = D_801F0E00;
        early_value = D_802305C0;
        early_parameter = D_8018F58C;
        early_unit = g_map_unit_ptrs[early_index];
        early_value += 0x100;
        early_code = 0x2E;
        D_801F0E04 = early_value;
        stage_map_begin_camera_action(early_unit->pos[0], early_unit->pos[1],
                      early_unit->pos[2], early_parameter, early_code);
        return;
    }
    if (D_801F0DE0 || D_801F0DFC || D_801F3610 ||
        (D_801F365D & 2) || (D_801976BA & 1) || D_801968BD) {
        return;
    }

    active = &lc_rates.global;
    if (lc_rates.scenario_rom) {
        func_0002de50(lc_rates.scenario_rom + D_8018F481 * sizeof(rates), &rates, sizeof(rates));
        active = &rates;
    }
    roll = &active->branch[func_0005c110(0x11) != 0];
    if (func_00022e60() % roll->divisor >= roll->pass_count) return;

    for (index = 0; index < 30; ++index) candidates[index] = index;
    for (remaining = 30; remaining; --remaining) {
        index = func_00022e60() % (u32)remaining;
        selected = candidates[index];
        unit = g_map_unit_ptrs[selected];
        if ((unit->flags & (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_CLASH_ALT |
                            MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) ==
            (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE) &&
            !unit->word_78 && !func_0012DA9C(unit) && func_0012DA10(unit)) {
            u8 terrain = g_scenario_resource_containers[D_800E7AC3][unit->map_cell];
            weight = D_801ED740[terrain];
            if (map_unit_squad_has_equipment(unit, 0xF2)) weight *= 2;
            if (func_00022e60() % 100 < (u32)weight) {
                u32 kind = D_801ED760.kind[terrain];
                if (kind) {
                    u32 pool = row - 3;
                    u32 pair = (kind - 1) * 2 + (func_00022e60() & 1);
                    u32 value = pair < 20
                        ? ((const u8 *)D_801ED760.choices + 2)[pool * 20 + pair]
                        : 0;
                    if (lc_rates.select) value = lc_rates.select(value, pool, pair);
                    if (value) {
                        D_801F0E04 = value + 0x100;
                        D_801F0E00 = selected;
                        stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2],
                                                      D_8018F58C, 0x2E);
                        return;
                    }
                }
            }
        }
        for (; index + 1 < remaining; ++index) candidates[index] = candidates[index + 1];
    }
}
