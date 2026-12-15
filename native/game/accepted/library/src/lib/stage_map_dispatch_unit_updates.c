/*
 * Process wake requests and ESET conditions for map units.
 * Dispatch pursuit, avoidance, displacement and legion movement, and handle
 * squad cleanup and spawning.
 */
#include "common/bcopy.h"
#include "game/stage_map_options.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

#include "game/character_template.h"
#include "game/sound_channel.h"
#include "game/unit_cleanup.h"

extern unsigned char D_80214F80_dma[], D_802172B0_data[];
extern unsigned char D_00195410[], D_001977E0[];
extern unsigned char D_80217350_start[], D_80217350_end[];
extern unsigned char D_800E7AB9[];
extern SoundChannel D_800EB240;
extern u8 D_8019367C[];
extern unsigned char D_801969BA[];
extern unsigned char D_801969BF[];
#include "game/stage_map_parameters.h"
extern u8 D_801E85A0[][sizeof(CharacterTemplate)];
extern unsigned char D_801F0000[];
extern unsigned char D_801F0D30[];
extern unsigned char D_801F0D98[];
extern unsigned char D_801F0D9C[];
extern unsigned char D_801F0DA0[];
extern unsigned char D_801F0DA4[];
extern unsigned char D_801F0E18[];
extern unsigned char D_801F0FDE[];
extern unsigned char __ob64_r3062_vram_start[];
extern unsigned char D_802172B0[];
extern unsigned char __ob64_r3067_vram_end[];
extern unsigned char D_801F0EBF[][18];
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_0005c090(s32, s32);
s32 func_0005c110(s32);
void func_00106CE0(f32 *, f32 *, f32);
void func_0010766C(RuntimeUnit *);
void map_unit_clear_opposing_pursuit_and_event_slot(RuntimeUnit *);
void map_unit_set_single_waypoint(RuntimeUnit *, f32, f32, f32);
void map_unit_set_single_avoidance_waypoint(RuntimeUnit *, f32, f32, f32);
extern void func_00121DA8(RuntimeUnit *unit);
s32 eset_resolve_section2_gate(MapUnit *unit);
s32 func_00124B98(RuntimeUnit *);
void func_00125F84(RuntimeUnit *, s32, s32 *);
void map_unit_step_displacement(RuntimeUnit *);
s32 map_unit_find_nearest_reachable_target(RuntimeUnit *);
void map_unit_acquire_pursuit_target(RuntimeUnit *);
f32 func_00128050(RuntimeUnit *);
s32 map_unit_find_nearest_idle_pursuit_target(RuntimeUnit *);
void map_unit_set_idle_pursuit_target(RuntimeUnit *, s32, s32);
void map_unit_try_start_idle_avoidance(RuntimeUnit *);
void map_unit_update_idle_avoidance(RuntimeUnit *);
void stage_rebuild_character_recovery_exclusions(void);
void map_unit_init_from_squad(s32);
void stage_clear_scenario_squad(s32);
void map_unit_defeat_and_cleanup(RuntimeUnit *);
void map_unit_update_legion_movement(f32 *, u8 *, s32 *, s32);
void map_unit_update_legion_anchor_movement(RuntimeUnit *, u8, s32 *, s32);
s32 map_unit_index_below_limit_or_minus_one(s32);
s32 map_unit_squad_has_item(void *, s32);
void func_00147BDC(void *);
void scenario_init_squad_items_from_presets(u8, u8, u8, u8);
void func_0003fb94(SoundChannel *, s32);
void func_00120BC0(RuntimeUnit *unit, f32 x, f32 y, f32 z, s32 has_destination);
void os_inval_dcache(void *, s32);
void os_inval_icache(void *, s32);

void func_00105CC0(s32 selector) {
    MapUnit **mainUnits;
    MapUnit **legionUnits;
    s32 statusMask, clashStatus, activeStatus;
    s32 recordStride;
    u8 *memberBase;
    s32 memberClearMask, memberTestMask, memberSetMask;
    s32 memberOffset;
    /* Stack-layout reconstruction; reserved bytes have no established semantic role. */
    struct {
        f32 position[3];
        u8 reserved24[4];
        s32 movementState;
        u8 reserved2c[11];
        u8 repeatStep;
        u8 reserved38[16];
    } locals;
    u8 repeatOnce;
    f32 rangeX, rangeZ;
    f32 mapZ, mapX, mapDenominator;
    f32 currentAngle;
    f32 targetAngle;
    f32 mapZMin;
    f32 spawnZ;
    f32 spawnXMin;
    f32 spawnZMin;
    f32 mapXMin;
    f32 spawnX;
    f32 spawnAngle;
    u32 *memberFlags;
    u32 *updatedFlags;
    s32 unitFlags;
    s32 activeFlags;
    s32 initialFlags;
    s32 legionFlags;

    s32 spawnRecOff;
    s32 rosterOff;
    s32 actionGroup;
    s32 targetSlot;
    s32 patrolTimer;
    s32 idleTarget;
    s32 templateRosterOff;
    s32 flagMask;
    s32 leadUnitFlags;
    s32 absentIndex;
    f32 copiedX, copiedY, copiedZ;
    s32 homeTile;
    u8 *siteMask;
    s32 expectedEntryType;
    s32 initialCount;
    s32 innerCount;
    s32 siteStride;
    s32 memberIdx;
    s32 legionOff;
    s32 spawnKind;
    s32 unitIdx;
    s32 flagCheck;
    s32 spawnKindByte;
    s32 guardIdx;
    s8 *legionStatusPtr;
    u8 unitSlotId;
    u8 memberUnitId;
    u8 legionParam;
    u8 orderMode;
    u8 subOrder;
    u8 idleOrderMode;
    u8 pendingOrder;
    s32 gateResult;
    u8 spawnDir;
    u8 activeSlotId;
    u8 currentSite;
    MapUnit **freeUnitPtr;
    MapUnit *unit;
    MapUnit *spawnUnit;

    mainUnits = g_map_unit_ptrs;
    unitIdx = 0;
    locals.repeatStep = 0;
    locals.movementState = 0;
    repeatOnce = 1;
    if (g_map_unit_active_count > 0) {
        do {
            s32 shiftOne = 1;
            f32 negativeOne = -1.0f;

            unit = mainUnits[unitIdx];
            if (unit->squad_index >= 0x1EU) {
                initialFlags = unit->flags;
                if ((initialFlags & 0x1010) == 0x10) {
                    if (initialFlags & MAP_UNIT_FLAG_WAKE_REQUEST) {
                        func_00121DA8((RuntimeUnit *)unit);
                        unit->flags &= ~MAP_UNIT_FLAG_WAKE_REQUEST;
                        continue;
                    }
                    if ((initialFlags & 0xC0) != 0x40 && func_0012DA10(unit) != 0 &&
                        !(unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP) &&
                        (gateResult = eset_resolve_section2_gate(unit)) != 0) {
                        if (gateResult == 0xFF) {
                            func_0010746C(unit);
                            unit->flags &= ~MAP_UNIT_FLAG_WAKEABLE;
                            func_0003fb94(&D_800EB240, 0x289);
                            map_unit_clear_opposing_pursuit_and_event_slot((RuntimeUnit *)unit);
                            map_unit_defeat_and_cleanup((RuntimeUnit *)unit);
                        } else {
                            currentSite = unit->eset_node_id;
                            if ((currentSite >= 0x14U) || (D_801F0EBF[currentSite - 4][0] == 2)) {
                                initialCount = D_801F0E18[0];
                                unitFlags = 0;
                                D_801F0FDE[0]++;
                                if (initialCount > 0) {
                                    expectedEntryType = 9;
                                    siteMask = D_801F0FDE - 0x1C6;
                                    siteMask += 0xA2;
                                    innerCount = siteMask[-0xA2];
                                    siteStride = 0;
                                    do {
                                        if (D_801F0000[siteStride + 0xE1A] == expectedEntryType) {
                                            *(u16 *)siteMask &= ~(shiftOne << unitFlags);
                                        }
                                        unitFlags += 1;
                                        siteStride += 0xA;
                                    } while (unitFlags < innerCount);
                                }
                            }
                            unit->eset_node_id = gateResult;
                            func_00121DA8((RuntimeUnit *)unit);
                        }
                        continue;
                    }
                    func_00124B98((RuntimeUnit *)unit);
                }
                if (unit->squad_index >= 0x1EU && !(unit->flags & 0x11)) {
                    func_00147BDC(unit);
                    stage_clear_scenario_squad(unitIdx);
                    continue;
                }
            }

            if (!(unit->flags & 0x11)) {
                func_00147BDC(unit);
                continue;
            }

            unitFlags = unit->flags;
            if (!(unitFlags & MAP_UNIT_FLAG_WAKEABLE)) {
                continue;
            }
            activeSlotId = unit->squad_index;
            if ((activeSlotId >= 0x1EU) && ((unitFlags & 0x01040000) || ((unitFlags & 8) && (unitFlags & 0x40002)))) {
                rosterOff = activeSlotId * 25;
                ((u8 *)g_squad_records)[rosterOff + 1] |= 8;
            }
            if ((unit->flags & 0x201000) == 0x200000 ||
                ((unit->bytes_b8[0] & 0xF0) == 0x10 && unit->bytes_b8[1] != 0)) {
                continue;
            }

            if (func_0012DA10(unit) == 0) {
                actionGroup = unit->bytes_b8[0] & 0xF0;
                if ((actionGroup != 0x10) & (actionGroup != 0x30)) {
                    unit->bytes_b8[0] = 0x40U;
                }
            }
            if ((unit->bytes_b8[0] & 0xF0) == 0x40 && func_0012DA10(unit) != 0) {
                unit->bytes_b8[0] = 0;
            }
            if (!(unit->bytes_b8[0] & 0xF0) && (unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP)) {
                unit->bytes_b8[0] = 0x20U;
            }
            if ((unit->bytes_b8[0] & 0xF0) == 0x20 && !(unit->flags & MAP_UNIT_FLAG_PATH_B_SKIP)) {
                unit->bytes_b8[0] = 0;
            }

            unitFlags = unit->flags;
            if (!(unitFlags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                if (unitFlags & 0x1000) {
                    map_unit_step_displacement((RuntimeUnit *)unit);
                } else if ((unitFlags & 0x02000000) && unit->unit_kind != 7) {
                    func_0012EA80(-1, &locals.position[0]);
                    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
                    map_unit_set_single_avoidance_waypoint((RuntimeUnit *)unit,
                        locals.position[0], locals.position[1], locals.position[2]);
                    unit->flags &= 0xFDFFFFFF;
                } else {
                    activeFlags = unit->flags;
                    if (activeFlags & MAP_UNIT_FLAG_CLASH_ALT) {
                        continue;
                    }
                    if (unit->squad_index >= 0x1EU && unit->unit_kind == 7) {
                        if (activeFlags & MAP_UNIT_FLAG_HAS_DEST) {
                            func_0010766C((RuntimeUnit *)unit);
                            unit->field_20 = 0U;
                            /* KMC barrier: prevents call/loop-weight shift in prologue */
                            do {
                                func_00125F84((RuntimeUnit *)unit, selector, &locals.movementState);
                            } while (0);
                        }
                        continue;
                    }

                    flagMask = 0x08002000;
                    flagCheck = 0x2000;
                    flagMask &= activeFlags;
                    if (flagMask == flagCheck) {
                        orderMode = unit->bytes_90[2];
                        if (orderMode == 1) {
                            targetSlot = map_unit_find_nearest_idle_pursuit_target((RuntimeUnit *)unit);
                            if ((targetSlot != -1) && (unit->words_7c[2] != targetSlot)) {
                                map_unit_set_idle_pursuit_target((RuntimeUnit *)unit, targetSlot, 1);
                            } else {
                                absentIndex = -1;
                                if ((unit->words_7c[2] != (u32)-1) & (targetSlot == -1)) {
                                    func_001072B8(unit);
                                    unit->bytes_90[1] = 0;
                                    unit->words_7c[2] = absentIndex;
                                }
                            }
                            func_00125F84((RuntimeUnit *)unit, selector, &locals.movementState);
                        } else if (orderMode == 2) {
                            if (unit->field_20 == 0) {
                                map_unit_update_idle_avoidance((RuntimeUnit *)unit);
                            } else {
                                func_00125F84((RuntimeUnit *)unit, selector, &locals.movementState);
                                if (unit->field_20 == 0) {
                                    unit->flags &= ~0x2000;
                                }
                                patrolTimer = unit->words_7c[3] - 1;
                                unit->words_7c[3] = patrolTimer;
                                if (patrolTimer <= 0) {
                                    unit->words_7c[3] = 0x5A;
                                    if (func_00128050((RuntimeUnit *)unit) != negativeOne) {
                                        func_001072B8(unit);
                                        unit->field_20 = 0U;
                                    }
                                } else if (func_00128050((RuntimeUnit *)unit) != negativeOne) {
                                    unit->words_7c[3] -= 2;
                                }
                            }
                        }
                    } else if (activeFlags & 2) {
                        subOrder = unit->bytes_90[1];
                        if (subOrder == 1) {
                            map_unit_acquire_pursuit_target((RuntimeUnit *)unit);
                        } else if (subOrder == 2) {
                            map_unit_reset_expired_avoidance_path(unit);
                        }
                        func_00125F84((RuntimeUnit *)unit, selector, &locals.movementState);
                    } else {
                        idleOrderMode = unit->bytes_90[2];

                        if (idleOrderMode == 1) {
                            targetAngle = unit->float_9c;
                            if (targetAngle == negativeOne) {
                                idleTarget = map_unit_find_nearest_idle_pursuit_target((RuntimeUnit *)unit);
                                if (idleTarget != -1) {
                                    map_unit_set_idle_pursuit_target((RuntimeUnit *)unit, idleTarget, 0);
                                }
                            } else {
                                currentAngle = unit->angle;
                                if (currentAngle != targetAngle) {
                                    goto turn_unit;
                                }
                                goto apply_pending_order;
                            }
                        } else if (idleOrderMode == 2) {
                            targetAngle = unit->float_9c;
                            if (targetAngle == negativeOne) {
                                map_unit_try_start_idle_avoidance((RuntimeUnit *)unit);
                            } else {
                                currentAngle = unit->angle;
                                if (currentAngle != targetAngle) {
                                turn_unit:
                                    func_00106CE0(&unit->angle, &unit->float_9c, 1.0f);
                                } else {
                                apply_pending_order:
                                    pendingOrder = unit->byte_98;
                                    unit->target_angle = currentAngle;
                                    unit->float_9c = negativeOne;
                                    unit->byte_98 = 0;
                                    unit->bytes_90[1] = pendingOrder;
                                }
                            }
                        } else if (activeFlags & MAP_UNIT_FLAG_HAS_DEST) {
                            if (unit->pos[0] != unit->dest_pos[0] || unit->pos[2] != unit->dest_pos[2] ||
                                unit->pos[1] != unit->dest_pos[1]) {
                                goto set_return_waypoint;
                            }
                            func_0010766C((RuntimeUnit *)unit);
                        } else {
                            unitSlotId = unit->squad_index;
                            guardIdx = 0;
                            if (unitSlotId < 0x1EU) {
                                do {
                                    if ((s8)D_801F0000[guardIdx + 0x1039] != unitSlotId && ++guardIdx < 8) {
                                        continue;
                                    }
                                    break;
                                } while (1);
                                if (guardIdx == 8) {
                                    func_0010766C((RuntimeUnit *)unit);
                                }
                            } else if (unit->pos[0] != unit->dest_pos[0] || unit->pos[2] != unit->dest_pos[2] ||
                                unit->pos[1] != unit->dest_pos[1]) {
                            set_return_waypoint:
                                unit->field_20 = 1U;
                                unit->word_24 = 1;
                                unit->flags |= 2;
                                unit->waypoint_pos[0] = unit->dest_pos[0];
                                unit->waypoint_pos[1] = unit->dest_pos[1];
                                unit->waypoint_pos[2] = unit->dest_pos[2];
                                unit->words_58[0] = unit->home_tile;
                            }
                        }
                    }
                }
            } else if ((unitFlags & 0x11) == 0x11) {
                if (unitFlags & MAP_UNIT_FLAG_LEGION_ANCHOR) {
                    if (map_unit_legion_has_camped_squad(unit) == 0 &&
                        D_801969BA[func_0012E968(unit) * 0xB + 7] != 7) {
                        legionFlags = unit->flags;
                        if ((legionFlags & 0x9000) != 0x8000) {
                            if ((unit->bytes_90[2] == 1) && !(legionFlags & 0x1002)) {
                                unit->word_24 = 0;
                                unit->field_20 = 0U;
                                if (unit->runtime_a0[2] != 0 &&
                                    map_unit_find_nearest_reachable_target((RuntimeUnit *)unit) != -1) {
                                    map_unit_set_single_waypoint((RuntimeUnit *)unit,
                                        unit->pos[0], unit->pos[1], unit->pos[2]);
                                    unit->bytes_90[2] = 1U;
                                    unit->bytes_90[1] = 1U;
                                    map_unit_acquire_pursuit_target((RuntimeUnit *)unit);
                                } else {
                                    unit->bytes_90[1] = 0U;
                                }
                            } else {
                                flagMask = 0x801002;
                                flagCheck = 0x800000;
                                flagMask &= legionFlags;
                                if (flagMask == flagCheck) {
                                    if ((unit->pos[0] != unit->dest_pos[0]) || (unit->pos[2] != unit->dest_pos[2])) {
                                        func_001072B8(unit);
                                        /* KMC barrier: preserves float/flag load scheduling */
                                        do {
                                            /* KMC barrier: preserves 3-float load ordering */
                                            do {
                                                copiedX = unit->dest_pos[0];
                                                copiedY = unit->dest_pos[1];
                                                copiedZ = unit->dest_pos[2];
                                            } while (0);
                                            homeTile = unit->home_tile;
                                            flagMask = unit->flags;
                                            unit->word_24 = 1;
                                            unit->field_20 = 1;
                                            unit->bytes_90[2] = 0;
                                            unit->bytes_90[1] = 0;
                                            unit->words_58[0] = homeTile;
                                        } while (0);
                                        flagMask &= ~4;
                                        flagMask &= ~0x200;
                                        flagMask |= 2;
                                        unit->waypoint_pos[0] = copiedX;
                                        unit->waypoint_pos[1] = copiedY;
                                        unit->waypoint_pos[2] = copiedZ;
                                        unit->flags = flagMask;
                                    } else {
                                        flagCheck = legionFlags & 0x40000;
                                        if (flagCheck == 0 && map_unit_count_legion_squads(unit) == 1 &&
                                            unit->squad_index < 0x1EU) {
                                            func_0010766C((RuntimeUnit *)unit);
                                        }
                                    }
                                } else if ((unit->bytes_90[1] == 1) && ((legionFlags & 0x1002) == 2)) {
                                    map_unit_acquire_pursuit_target((RuntimeUnit *)unit);
                                } else {
                                    flagMask = 0x41000;
                                    flagCheck = unit->flags & flagMask;
                                    if (flagCheck == 0 && map_unit_count_legion_squads(unit) == 1 &&
                                        unit->squad_index < 0x1EU) {
                                        func_0010766C((RuntimeUnit *)unit);
                                    }
                                }
                            }
                            legionParam = g_legion_records[func_0012E968(unit)].move_type;
                            map_unit_update_legion_anchor_movement((RuntimeUnit *)unit, legionParam,
                                &locals.movementState, map_unit_count_legion_squads(unit));
                        }
                        map_unit_update_legion_movement(unit->pos, (u8 *)&g_legion_records[func_0012E968(unit)],
                            &locals.movementState, 1);
                    } else {
                        for (memberIdx = 0,
                            memberBase = D_801969BA,
                            memberClearMask = ~MAP_UNIT_FLAG_MOVING,
                            memberTestMask = MAP_UNIT_FLAG_CLASH_ALT,
                            memberSetMask = MAP_UNIT_FLAG_MOVING;
                            memberIdx < 5; memberIdx++) {
                            memberOffset = func_0012E968(unit) * 0xB;
                            memberUnitId = *(u8 *)(memberOffset + (u32)memberBase + memberIdx);
                            if (memberUnitId != 0xFF) {
                                memberFlags = &mainUnits[memberUnitId]->flags;
                                *memberFlags &= memberClearMask;
                                updatedFlags = &mainUnits[memberUnitId]->flags;
                                flagMask = *updatedFlags;
                                if (flagMask & memberTestMask) {
                                    *updatedFlags = flagMask | memberSetMask;
                                }
                            }
                        }
                    }
                }
            }

            mapZ = unit->pos[2];
            mapZMin = *(f32 *)D_801F0D9C;
            mapZ -= mapZMin;
            mapZ *= 64.0f;
            mapDenominator = *(f32 *)D_801F0DA4 - mapZMin;
            mapZ /= mapDenominator;
            mapXMin = *(f32 *)D_801F0D98;
            mapX = unit->pos[0];
            mapX -= mapXMin;
            mapX *= 64.0f;
            mapDenominator = *(f32 *)D_801F0DA0 - mapXMin;
            mapX /= mapDenominator;
            unit->map_cell = ((s32)mapZ << 6) + (s32)mapX;
            if ((locals.repeatStep == 0) && (map_unit_squad_has_item(unit, 0x1C) != 0)) {
                unitIdx -= 1;
                locals.repeatStep = repeatOnce;
            } else {
                locals.repeatStep = 0;
            }
        } while (++unitIdx < g_map_unit_active_count);
        unitIdx = 0;
    }

    legionUnits = g_map_unit_ptrs;
    statusMask = MAP_UNIT_FLAG_CLASH_ALT;
    clashStatus = 2;
    activeStatus = 1;
    legionStatusPtr = (s8 *)D_801969BF;
    legionOff = 0;
    do {
        if (((u8 *)g_legion_records)[legionOff + 1] & 1) {
            leadUnitFlags = legionUnits[map_unit_index_below_limit_or_minus_one(((u8 *)g_legion_records)[legionOff + 2])]->flags;
            if (leadUnitFlags & statusMask) {
                *legionStatusPtr = clashStatus;
            } else if (leadUnitFlags & 0x1002) {
                *legionStatusPtr = activeStatus;
            } else {
                *legionStatusPtr = 0;
            }
        }
        legionStatusPtr += 0xB;
        unitIdx += 1;
        legionOff += 0xB;
    } while (unitIdx < 0xA);

    if (D_8018F481 != 0x36) {
        return;
    }
    func_0005c090(0x14, 1);
    if (func_0005c110(0x14) == 0 || func_0005c110(0x1B) != 0) {
        return;
    }

    unitIdx = 0x20;
    freeUnitPtr = (MapUnit **)D_801F0D30;
    do {
        spawnUnit = *freeUnitPtr;
        if (spawnUnit->flags & 0x11) {
            unitIdx++;
            freeUnitPtr++;
            if (unitIdx < 0x31) {
                continue;
            }
        }
        break;
    } while (1);
    if (unitIdx >= 0x31) {
        return;
    }

    if (func_0005c110(0x15) != 0) {
        spawnKind = 0;
    } else if (func_0005c110(0x16) != 0) {
        spawnKind = 1;
    } else {
        spawnKind = func_0005c110(0x17) != 0 ? 2 : 3;
    }

    os_inval_icache(__ob64_r3062_vram_start, ((u32)D_802172B0) - ((u32)__ob64_r3062_vram_start));
    os_inval_dcache(D_802172B0_data, ((u32)__ob64_r3067_vram_end) - ((u32)D_802172B0_data));
    func_0002de50((u32)D_00195410, D_80214F80_dma, (u32)D_001977E0 - (u32)D_00195410);
    if (((u32)D_80217350_end) != ((u32)D_80217350_start)) {
        bzero(D_80217350_start, ((u32)D_80217350_end) - ((u32)D_80217350_start));
    }

    spawnKindByte = spawnKind & 0xFF;

    func_001957D0((const CharacterTemplate *)D_801E85A0[spawnKindByte], unitIdx & 0xFF);
    templateRosterOff = unitIdx * 0x19;
    ((u8 *)g_squad_records)[templateRosterOff + 12] = D_801E8580[spawnKindByte].roster_value0;
    ((u8 *)g_squad_records)[templateRosterOff + 23] = D_801E8580[spawnKindByte].roster_value1;
    map_unit_init_from_squad(unitIdx);
    spawnUnit->eset_node_id = D_801E8580[spawnKindByte].eset_node_id;
    spawnUnit->bytes_bb[0] = D_801E8580[spawnKindByte].field03;

    rangeX = *(f32 *)D_801F0DA0;
    spawnXMin = *(f32 *)D_801F0D98;
    rangeX -= spawnXMin;
    rangeX *= (f32)D_801E8580[spawnKindByte].x_fraction;
    rangeX /= 256.0f;
    spawnX = spawnXMin + rangeX;
    rangeZ = *(f32 *)D_801F0DA4;
    spawnZMin = *(f32 *)D_801F0D9C;
    rangeZ -= spawnZMin;
    locals.position[0] = spawnX;
    rangeZ *= (f32)D_801E8580[spawnKindByte].z_fraction;
    rangeZ /= 256.0f;
    spawnZ = spawnZMin + rangeZ;
    locals.position[2] = spawnZ;
    recordStride = 8;
    if (spawnUnit->unit_kind == 1) {
        locals.position[1] = func_000F3428(D_800E7AB9[0], spawnX, spawnZ);
    } else {
        locals.position[1] = func_000F315C(D_800E7AB9[0], spawnX, spawnZ);
    }

    func_00120BC0((RuntimeUnit *)spawnUnit, locals.position[0], locals.position[1], locals.position[2], 0);
    spawnUnit->flags &= ~MAP_UNIT_FLAG_ACTIVE;
    spawnRecOff = unitIdx * 0x19;
    ((u8 *)g_squad_records)[spawnRecOff + 1] &= 0xFB;

    spawnDir = ((StageMapSpawn *)((u8 *)D_801E8580 + recordStride * spawnKind))->direction;
    if (spawnDir >= 3U) {
        spawnAngle = ((f32) (spawnDir - 1) * 0.125f) - 0.25f;
    } else {
        spawnAngle = ((f32) (spawnDir - 1) * 0.125f) + 0.75f;
    }
    spawnUnit->angle = spawnAngle;
    spawnUnit->target_angle = spawnAngle;

    scenario_init_squad_items_from_presets(unitIdx & 0xFF, 0, 0, 0);
    ((s16 *)D_8019367C)[unitIdx] = (s16) ((StageMapSpawn *)((u8 *)D_801E8580 + recordStride * spawnKind))->field07;
    stage_rebuild_character_recovery_exclusions();
    func_0005c090(0x1B, 1);
}
