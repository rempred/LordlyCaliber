#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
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
extern unsigned char D_8018F481[];
extern unsigned char D_80190000[];
extern unsigned char D_801969BA[];
extern unsigned char D_801969BF[];
extern unsigned char D_801E85A0[];
extern unsigned char D_801F0000[];
extern unsigned char D_801F0D30[];
extern unsigned char D_801F0D98[];
extern unsigned char D_801F0D9C[];
extern unsigned char D_801F0DA0[];
extern unsigned char D_801F0DA4[];
extern unsigned char D_801F0E18[];
extern unsigned char D_801F0FDE[];
extern unsigned char D_80214F80[];
extern unsigned char D_802172B0[];
extern unsigned char D_80217350[];
extern unsigned char D_801F0EBF[][18];
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_0005c090(s32, s32);
s32 func_0005c110(s32);
void func_00106CE0(f32 *, f32 *, f32);
void func_0010766C(MapUnit *);
void map_unit_clear_opposing_pursuit_and_event_slot(MapUnit *);
void map_unit_set_single_waypoint(MapUnit *, f32, f32, f32);
void map_unit_set_single_avoidance_waypoint(MapUnit *, f32, f32, f32);
extern void func_00121DA8(MapUnit *unit);
s32 eset_resolve_section2_gate(MapUnit *);
s32 func_00124B98(MapUnit *);
void func_00125F84(MapUnit *, s32, s32 *);
void map_unit_step_displacement(MapUnit *);
s32 map_unit_find_nearest_reachable_target(MapUnit *);
void map_unit_acquire_pursuit_target(MapUnit *);
f32 func_00128050(MapUnit *);
s32 map_unit_find_nearest_idle_pursuit_target(MapUnit *);
void map_unit_set_idle_pursuit_target(MapUnit *, s32, s32);
void map_unit_try_start_idle_avoidance(MapUnit *);
void map_unit_update_idle_avoidance(MapUnit *);
void stage_rebuild_character_recovery_exclusions(void);
void map_unit_init_from_squad(s32);
void stage_clear_scenario_squad(s32);
void map_unit_defeat_and_cleanup(MapUnit *);
void map_unit_update_legion_movement(f32 *, u8 *, s32 *, s32);
void map_unit_update_legion_anchor_movement(MapUnit *, u8, s32 *, s32);
s32 map_unit_index_below_limit_or_minus_one(s32);
s32 map_unit_squad_has_item(void *, s32);
void func_00147BDC(void *);
void scenario_init_squad_items_from_presets(u8, u8, u8, u8);
void func_800EA604(SoundChannel *, s32);
void func_801CC480(void *, f32, f32, f32, s32);
void memset_00023780(void *, s32);
void os_inval_dcache(void *, s32);
void os_inval_icache(void *, s32);

void func_00105CC0(s32 arg0) {
    void **mainUnits;
    void **lateUnits;
    s32 lateMask, lateTwo, lateOne;
    s32 recordStride;
    u8 *memberBase;
    s32 memberClearMask, memberTestMask, memberSetMask;
    s32 memberOffset;
    /* Stack-layout reconstruction; reserved bytes have no established semantic role. */
    struct {
        f32 position[3];
        u8 reserved24[4];
        s32 sp28;
        u8 reserved2c[11];
        u8 sp37;
        u8 reserved38[16];
    } locals;
    u8 tailOne;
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
    s32 *memberFlagsPtr2;
    s32 *memberFlagsPtr;
    s32 unitFlags;
    s32 activeFlags;
    s32 initialFlags;
    s32 legionFlags;
    s32 memberSlotOff;
    s32 spawnTableOff;
    s32 spawnRecOff;
    s32 rosterOff;
    s32 actionGroup;
    s32 targetSlot;
    s32 patrolTimer;
    s32 idleTarget;
    s32 templateRosterOff;
    s32 flagMask;
    s32 lateUnitFlags;
    s32 absentIndex;
    f32 copiedX, copiedY, copiedZ;
    s32 copiedField64;
    u8 *countPointer;
    s32 expectedEntryType;
    s32 initialCount;
    s32 innerCount;
    s32 siteStride;
    s32 memberIdx;
    s32 legionOff;
    s32 spawnKind;
    s32 unitIdx;
    s32 unitPtrOff;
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
    void **freeUnitPtr;
    MapUnit *unit;
    MapUnit *spawnUnit;

    mainUnits = (void **)g_map_unit_ptrs;
    unitIdx = 0;
    locals.sp37 = 0;
    locals.sp28 = 0;
    tailOne = 1;
    if (g_map_unit_active_count > 0) {
        do {
            s32 shiftOne = 1;
            f32 negativeOne = -1.0f;
            unitPtrOff = unitIdx * 4;
            unit = mainUnits[unitIdx];
            if ((u8) (*(u8 *)((s8 *)(unit) + (4))) >= 0x1EU) {
                initialFlags = (*(s32 *)((s8 *)(unit) + (0)));
                if ((initialFlags & 0x1010) == 0x10) {
                    if (initialFlags & 0x20000000) {
                        func_00121DA8(unit);
                        (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) & 0xDFFFFFFF);
                    } else if (((initialFlags & 0xC0) != 0x40) && (func_0012DA10(unit) != 0) && !((*(s32 *)((s8 *)(unit) + (0))) & 0x08000000) && (gateResult = eset_resolve_section2_gate(unit), (gateResult != 0))) {
                        if (gateResult == 0xFF) {
                            func_0010746C(unit);
                            (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) & ~0x10);
                            func_800EA604(&D_800EB240, 0x289);
                            map_unit_clear_opposing_pursuit_and_event_slot(unit);
                            map_unit_defeat_and_cleanup(unit);
                        } else {
                            currentSite = (*(u8 *)((s8 *)(unit) + (0xBA)));
                            if ((currentSite >= 0x14U) || (D_801F0EBF[currentSite - 4][0] == 2)) {
                                initialCount = *(u8 *)D_801F0E18;
                                unitFlags = 0;
                                (*(u8 *)((s8 *)((void *)((u32)D_801F0FDE)) + (0))) = (u8) ((*(u8 *)((s8 *)((void *)((u32)D_801F0FDE)) + (0))) + 1);
                                if (initialCount > 0) {
                                    expectedEntryType = 9;
                                    countPointer = D_801F0FDE - 0x1C6;
                                    innerCount = *(countPointer += 0xA2, countPointer - 0xA2);
                                    siteStride = 0;
                                    do {
                                        if ((*(u8 *)((s8 *)((siteStride + ((u32)D_801F0000))) + (0xE1A))) == expectedEntryType) {
                                            (*(u16 *)countPointer) = (u16) ((*(u16 *)countPointer) & ~(shiftOne << unitFlags));
                                        }
                                        unitFlags += 1;
                                        siteStride += 0xA;
                                    } while (unitFlags < innerCount);
                                }
                            }
                            (*(u8 *)((s8 *)(unit) + (0xBA))) = gateResult;
                            func_00121DA8(unit);
                        }
                    } else {
                        func_00124B98(unit);
                        goto block_21;
                    }
                } else {
block_21:
                    if ((u8) (*(u8 *)((s8 *)(unit) + (4))) >= 0x1EU) {
                        if (!((*(s32 *)((s8 *)(unit) + (0))) & 0x11)) {
                            func_00147BDC(unit);
                            stage_clear_scenario_squad(unitIdx);
                        } else {
                            goto block_26;
                        }
                    } else {
                        goto block_24;
                    }
                }
            } else {
block_24:
                if (!((*(s32 *)((s8 *)(unit) + (0))) & 0x11)) {
                    func_00147BDC(unit);
                } else {
block_26:
                    unitFlags = (*(s32 *)((s8 *)(unit) + (0)));
                    if (unitFlags & 0x10) {
                        activeSlotId = (*(u8 *)((s8 *)(unit) + (4)));
                        if ((activeSlotId >= 0x1EU) && ((unitFlags & 0x01040000) || ((unitFlags & 8) && (unitFlags & 0x40002)))) {
                            rosterOff = activeSlotId * 25;
                            (*(s8 *)((s8 *)((rosterOff + ((u32)D_80190000))) + (0x71F1))) = (s8) ((*(u8 *)((s8 *)((rosterOff + ((u32)D_80190000))) + (0x71F1))) | 8);
                        }
                        if ((((*(s32 *)((s8 *)(unit) + (0))) & 0x201000) != 0x200000) && ((((*(u8 *)((s8 *)(unit) + (0xB8))) & 0xF0) != 0x10) || ((*(u8 *)((s8 *)(unit) + (0xB9))) == 0))) {
                            if (func_0012DA10(unit) == 0) {
                                actionGroup = (*(u8 *)((s8 *)(unit) + (0xB8))) & 0xF0;
                                if ((actionGroup != 0x10) & (actionGroup != 0x30)) {
                                    (*(u8 *)((s8 *)(unit) + (0xB8))) = 0x40U;
                                }
                            }
                            if (((*(u8 *)((s8 *)(unit) + (0xB8))) & 0xF0) == 0x40) {
                                if (func_0012DA10(unit) != 0) {
                                    (*(u8 *)((s8 *)(unit) + (0xB8))) = 0U;
                                }
                            }
                            if (!((*(u8 *)((s8 *)(unit) + (0xB8))) & 0xF0) && ((*(s32 *)((s8 *)(unit) + (0))) & 0x08000000)) {
                                (*(u8 *)((s8 *)(unit) + (0xB8))) = 0x20U;
                            }
                            if (((*(u8 *)((s8 *)(unit) + (0xB8))) & 0xF0) == 0x20) {
                                if (!((*(s32 *)((s8 *)(unit) + (0))) & 0x08000000)) {
                                    (*(u8 *)((s8 *)(unit) + (0xB8))) = 0U;
                                }
                            }
                            unitFlags = (*(s32 *)((s8 *)(unit) + (0)));
                            if (!(unitFlags & 0x40)) {
                                if (unitFlags & 0x1000) {
                                    map_unit_step_displacement(unit);
                                    goto block_154;
                                }
                                if ((unitFlags & 0x02000000) && (lc_movement_rule(unit->unit_kind, 0))) {
                                    func_0012EA80(-1, &locals.position[0]);
                                    (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) & 0xFF7FFFFF);
                                    map_unit_set_single_avoidance_waypoint(unit, locals.position[0], locals.position[1], locals.position[2]);
                                    (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) & 0xFDFFFFFF);
                                    goto block_154;
                                }
                                activeFlags = (*(s32 *)((s8 *)(unit) + (0)));
                                if (!(activeFlags & 0x20000)) {
                                    if ((u8) (*(u8 *)((s8 *)(unit) + (4))) >= 0x1EU) {
                                        if (lc_movement_rule(unit->unit_kind, 0)) {
                                            goto block_64;
                                        }
                                        if (activeFlags & 0x800000) {
                                            func_0010766C(unit);
                                            (*(u8 *)((s8 *)(unit) + (0x20))) = 0U;
                                            /* KMC barrier: prevents call/loop-weight shift in prologue */
                                            do {
                                                func_00125F84(unit, arg0, &locals.sp28);
                                            } while (0);
                                        }
                                    } else {
block_64:
                                        if ((flagMask = 0x08002000, flagCheck = 0x2000, flagMask &= activeFlags) == flagCheck) {
                                            orderMode = (*(u8 *)((s8 *)(unit) + (0x92)));
                                            if (orderMode == 1) {
                                                targetSlot = map_unit_find_nearest_idle_pursuit_target(unit);
                                                if ((targetSlot != -1) && ((*(s32 *)((s8 *)(unit) + (0x84))) != targetSlot)) {
                                                    map_unit_set_idle_pursuit_target(unit, targetSlot, 1);
                                                } else if ((absentIndex = -1, (~(*(s32 *)((s8 *)(unit) + (0x84))) != 0) & (~targetSlot == 0))) {
                                                    func_001072B8(unit);
                                                    (*(u8 *)((s8 *)(unit) + (0x91))) = 0U;
                                                    (*(s32 *)((s8 *)(unit) + (0x84))) = absentIndex;
                                                }
                                                goto block_87;
                                            }
                                            if (orderMode == 2) {
                                                if ((*(u8 *)((s8 *)(unit) + (0x20))) == 0) {
                                                    map_unit_update_idle_avoidance(unit);
                                                } else {
                                                    func_00125F84(unit, arg0, &locals.sp28);
                                                    if ((*(u8 *)((s8 *)(unit) + (0x20))) == 0) {
                                                        (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) & ~0x2000);
                                                    }
                                                    patrolTimer = (*(s32 *)((s8 *)(unit) + (0x88))) - 1;
                                                    (*(s32 *)((s8 *)(unit) + (0x88))) = patrolTimer;
                                                    if (patrolTimer <= 0) {
                                                        (*(s32 *)((s8 *)(unit) + (0x88))) = 0x5A;
                                                        if (func_00128050(unit) != negativeOne) {
                                                            func_001072B8(unit);
                                                            (*(u8 *)((s8 *)(unit) + (0x20))) = 0U;
                                                        }
                                                    } else if (func_00128050(unit) != negativeOne) {
                                                        (*(s32 *)((s8 *)(unit) + (0x88))) = (s32) ((*(s32 *)((s8 *)(unit) + (0x88))) - 2);
                                                    }
                                                }
                                            }
                                        } else if (activeFlags & 2) {
                                            subOrder = (*(u8 *)((s8 *)(unit) + (0x91)));
                                            if (subOrder == 1) {
                                                map_unit_acquire_pursuit_target(unit);
                                            } else if (subOrder == 2) {
                                                map_unit_reset_expired_avoidance_path(unit);
                                            }
block_87:
                                            func_00125F84(unit, arg0, &locals.sp28);
                                        } else {
                                            idleOrderMode = (*(u8 *)((s8 *)(unit) + (0x92)));

                                            if (idleOrderMode == 1) {
                                                targetAngle = *(f32 *)((u8 *)unit + 0x9C);
                                                if (targetAngle == negativeOne) {
                                                    idleTarget = map_unit_find_nearest_idle_pursuit_target(unit);
                                                    if (idleTarget != -1) {
                                                        map_unit_set_idle_pursuit_target(unit, idleTarget, 0);
                                                    }
                                                } else {
                                                    currentAngle = *(f32 *)((u8 *)unit + 0x18);
                                                    if (currentAngle != targetAngle) goto block_100;
                                                    goto block_101;
                                                }
                                            } else if (idleOrderMode == 2) {
                                                targetAngle = *(f32 *)((u8 *)unit + 0x9C);
                                                if (targetAngle == negativeOne) {
                                                    map_unit_try_start_idle_avoidance(unit);
                                                } else {
                                                    currentAngle = *(f32 *)((u8 *)unit + 0x18);
                                                    if (currentAngle == targetAngle) goto block_101;
block_100:
                                                    func_00106CE0((f32 *)((u8 *)unit + 0x18), (f32 *)((u8 *)unit + 0x9C), 1.0f);
                                                    goto block_154;
block_101:
                                                    pendingOrder = *(u8 *)((u8 *)unit + 0x98);
                                                    *(f32 *)((u8 *)unit + 0x1C) = currentAngle;
                                                    *(f32 *)((u8 *)unit + 0x9C) = negativeOne;
                                                    *(u8 *)((u8 *)unit + 0x98) = 0;
                                                    *(u8 *)((u8 *)unit + 0x91) = pendingOrder;
                                                }
                                            } else {
                                                if (activeFlags & 0x800000) {
                                                    if (((*(f32 *)((s8 *)(unit) + (8))) == (*(f32 *)((s8 *)(unit) + (0x4C)))) && ((*(f32 *)((s8 *)(unit) + (0x10))) == (*(f32 *)((s8 *)(unit) + (0x54))))) {
                                                        if ((*(f32 *)((s8 *)(unit) + (0xC))) != (*(f32 *)((s8 *)(unit) + (0x50)))) {
                                                            goto block_115;
                                                        }
                                                        goto block_111;
                                                    }
                                                    goto block_115;
                                                }
                                                unitSlotId = (*(u8 *)((s8 *)(unit) + (4)));
                                                guardIdx = 0;
                                                if (unitSlotId < 0x1EU) {
loop_108:
                                                    if ((*(s8 *)((s8 *)((guardIdx + ((u32)D_801F0000))) + (0x1039))) != unitSlotId) {
                                                        guardIdx += 1;
                                                        if (guardIdx < 8) {
                                                            goto loop_108;
                                                        }
                                                    }
                                                    if (guardIdx == 8) {
block_111:
                                                        func_0010766C(unit);
                                                    }
                                                } else if (((*(f32 *)((s8 *)(unit) + (8))) != (*(f32 *)((s8 *)(unit) + (0x4C)))) || ((*(f32 *)((s8 *)(unit) + (0x10))) != (*(f32 *)((s8 *)(unit) + (0x54)))) || ((*(f32 *)((s8 *)(unit) + (0xC))) != (*(f32 *)((s8 *)(unit) + (0x50))))) {
block_115:
                                                    (*(u8 *)((s8 *)(unit) + (0x20))) = 1U;
                                                    (*(s32 *)((s8 *)(unit) + (0x24))) = 1;
                                                    (*(s32 *)((s8 *)(unit) + (0))) = (s32) ((*(s32 *)((s8 *)(unit) + (0))) | 2);
                                                    (*(f32 *)((s8 *)(unit) + (0x28))) = (f32) (*(f32 *)((s8 *)(unit) + (0x4C)));
                                                    (*(f32 *)((s8 *)(unit) + (0x2C))) = (f32) (*(f32 *)((s8 *)(unit) + (0x50)));
                                                    (*(f32 *)((s8 *)(unit) + (0x30))) = (f32) (*(f32 *)((s8 *)(unit) + (0x54)));
                                                    (*(s32 *)((s8 *)(unit) + (0x58))) = (s32) (*(s32 *)((s8 *)(unit) + (0x64)));
                                                }

                                            }
                                        }
                                        goto block_154;
                                    }
                                }
                            } else {
                                if ((unitFlags & 0x11) == 0x11) {
                                    if (!(unitFlags & 0x80)) goto block_154;
                                    if (map_unit_legion_has_camped_squad(unit) == 0) {
                                        if (lc_movement_rule(g_legion_records[func_0012E968(unit)].move_type, 0)) {
                                            legionFlags = (*(s32 *)((s8 *)(unit) + (0)));
                                            if ((legionFlags & 0x9000) != 0x8000) {
                                                if ((*(u8 *)((u8 *)unit + 0x92) == 1) && !(legionFlags & 0x1002)) {
                                                    (*(s32 *)((s8 *)(unit) + (0x24))) = 0;
                                                    (*(u8 *)((s8 *)(unit) + (0x20))) = 0U;
                                                    if ((*(s32 *)((s8 *)(unit) + (0xA8))) != 0) {
                                                        if (map_unit_find_nearest_reachable_target(unit) != -1) {
                                                            map_unit_set_single_waypoint(unit, (*(f32 *)((s8 *)(unit) + (8))), (*(f32 *)((s8 *)(unit) + (0xC))), (*(f32 *)((s8 *)(unit) + (0x10))));
                                                            (*(u8 *)((s8 *)(unit) + (0x92))) = 1U;
                                                            (*(u8 *)((s8 *)(unit) + (0x91))) = 1U;
                                                            map_unit_acquire_pursuit_target(unit);
                                                        } else {
                                                            (*(u8 *)((s8 *)(unit) + (0x91))) = 0U;
                                                        }
                                                    } else {
                                                        (*(u8 *)((s8 *)(unit) + (0x91))) = 0U;
                                                    }
                                                } else {
                                                    if ((flagMask = 0x801002, flagCheck = 0x800000, flagMask &= legionFlags) == flagCheck) {
                                                        if (((*(f32 *)((s8 *)(unit) + (8))) != (*(f32 *)((s8 *)(unit) + (0x4C)))) || ((*(f32 *)((s8 *)(unit) + (0x10))) != (*(f32 *)((s8 *)(unit) + (0x54))))) {
                                                            func_001072B8(unit);
                                                            /* KMC barrier: preserves float/flag load scheduling */
                                                            do {
                                                                /* KMC barrier: preserves 3-float load ordering */
                                                                do {
                                                                    copiedX = *(f32 *)((u8 *)unit + 0x4C);
                                                                    copiedY = *(f32 *)((u8 *)unit + 0x50);
                                                                    copiedZ = *(f32 *)((u8 *)unit + 0x54);
                                                                } while (0);
                                                                copiedField64 = *(s32 *)((u8 *)unit + 0x64);
                                                                flagMask = *(s32 *)unit;
                                                                *(s32 *)((u8 *)unit + 0x24) = 1;
                                                                *(u8 *)((u8 *)unit + 0x20) = 1;
                                                                *(u8 *)((u8 *)unit + 0x92) = 0;
                                                                *(u8 *)((u8 *)unit + 0x91) = 0;
                                                                *(s32 *)((u8 *)unit + 0x58) = copiedField64;
                                                            } while (0);
                                                            copiedField64 = ~4;
                                                            flagMask &= copiedField64;
                                                            copiedField64 = ~0x200;
                                                            flagMask &= copiedField64;
                                                            flagMask |= 2;
                                                            *(f32 *)((u8 *)unit + 0x28) = copiedX;
                                                            *(f32 *)((u8 *)unit + 0x2C) = copiedY;
                                                            *(f32 *)((u8 *)unit + 0x30) = copiedZ;
                                                            *(s32 *)unit = flagMask;
                                                        } else {
                                                            flagCheck = legionFlags & 0x40000;
                                                            goto block_142;
                                                        }
                                                    } else if (((*(u8 *)((s8 *)(unit) + (0x91))) == 1) && ((legionFlags & 0x1002) == 2)) {
                                                        map_unit_acquire_pursuit_target(unit);
                                                    } else {
                                                        flagMask = 0x41000;
                                                        flagCheck = *(s32 *)unit & flagMask;
block_142:
                                                        if ((flagCheck == 0) && (map_unit_count_legion_squads(unit) == 1) && ((u8) (*(u8 *)((s8 *)(unit) + (4))) < 0x1EU)) {
                                                            func_0010766C(unit);
                                                        }
                                                    }
                                                }
                                                legionParam = (*(u8 *)((s8 *)(((func_0012E968(unit) * 0xB) + ((u32)D_80190000))) + (0x69C1)));
                                                map_unit_update_legion_anchor_movement(unit, legionParam, &locals.sp28, map_unit_count_legion_squads(unit));
                                            }
                                            map_unit_update_legion_movement((f32 *)((u8 *)unit + 8), (u8 *)&g_legion_records[func_0012E968(unit)], &locals.sp28, 1);
                                        } else {
                                            memberIdx = 0;
                                            goto block_149;
                                        }
                                    } else {
                                        memberIdx = 0;
block_149:
                                        for (memberIdx = 0,
                                             memberBase = D_801969BA,
                                             memberClearMask = 0xFFFBFFFF,
                                             memberTestMask = 0x20000,
                                             memberSetMask = 0x40000;
                                             memberIdx < 5; memberIdx++) {
                                            memberOffset = func_0012E968(unit) * 0xB;
                                            memberOffset += (u32)memberBase;
                                            memberOffset += memberIdx;
                                            memberUnitId = *(u8 *)memberOffset;
                                            if (memberUnitId != 0xFF) {
                                                memberSlotOff = memberUnitId * 4;
                                                memberFlagsPtr = (s32 *)mainUnits[memberUnitId];
                                                *memberFlagsPtr &= memberClearMask;
                                                memberFlagsPtr2 = (s32 *)mainUnits[memberUnitId];
                                                flagMask = *memberFlagsPtr2;
                                                if (flagMask & memberTestMask) {
                                                    *memberFlagsPtr2 = flagMask | memberSetMask;
                                                }
                                            }
                                        }
                                    }
                                }
block_154:
                                mapZ = *(f32 *)((u8 *)unit + 0x10);
                                mapZMin = *(f32 *)D_801F0D9C;
                                mapZ -= mapZMin;
                                mapZ *= 64.0f;
                                mapDenominator = *(f32 *)D_801F0DA4 - mapZMin;
                                mapZ /= mapDenominator;
                                mapXMin = *(f32 *)D_801F0D98;
                                mapX = *(f32 *)((u8 *)unit + 8);
                                mapX -= mapXMin;
                                mapX *= 64.0f;
                                mapDenominator = *(f32 *)D_801F0DA0 - mapXMin;
                                mapX /= mapDenominator;
                                *(s32 *)((u8 *)unit + 0x14) = ((s32)mapZ << 6) + (s32)mapX;
                                if ((locals.sp37 == 0) && (map_unit_squad_has_item(unit, 0x1C) != 0)) {
                                    unitIdx -= 1;
                                    locals.sp37 = tailOne;
                                } else {
                                    locals.sp37 = 0;
                                }
                            }
                        }
                    }
                }
            }
            unitIdx += 1;
        } while (unitIdx < g_map_unit_active_count);
        unitIdx = 0;
    }
    lateUnits = (void **)g_map_unit_ptrs;
    lateMask = 0x20000;
    lateTwo = 2;
    lateOne = 1;
    legionStatusPtr = (s8 *)((u32)D_801969BF);
    legionOff = 0;
    do {
        if ((*(u8 *)((s8 *)((legionOff + ((u32)D_80190000))) + (0x69B9))) & 1) {
            lateUnitFlags = *(s32 *)lateUnits[map_unit_index_below_limit_or_minus_one(*(u8 *)(legionOff + (u32)D_80190000 + 0x69BA))];
            if (lateUnitFlags & lateMask) {
                *legionStatusPtr = lateTwo;
            } else if (lateUnitFlags & 0x1002) {
                *legionStatusPtr = lateOne;
            } else {
                *legionStatusPtr = 0;
            }
        }
        legionStatusPtr += 0xB;
        unitIdx += 1;
        legionOff += 0xB;
    } while (unitIdx < 0xA);
    if (*(u8 *)((u32)D_8018F481) == 0x36) {
        func_0005c090(0x14, 1);
        if (func_0005c110(0x14) != 0) {
            if (func_0005c110(0x1B) == 0) {
                unitIdx = 0x20;
                freeUnitPtr = (void **)((u32)D_801F0D30);
loop_173:
                spawnUnit = *freeUnitPtr;
                if ((*(s32 *)((s8 *)(spawnUnit) + (0))) & 0x11) {
                    unitIdx += 1;
                    freeUnitPtr += 1;
                    if (unitIdx < 0x31) goto loop_173;
                }
                if (unitIdx < 0x31) {
                    if (func_0005c110(0x15) != 0) {
                        spawnKind = 0;
                    } else if (func_0005c110(0x16) != 0) {
                        spawnKind = 1;
                    } else {
                        spawnKind = ((0 - (func_0005c110(0x17) == 0)) & 3) | 2;
                    }
                    os_inval_icache(D_80214F80, ((u32)D_802172B0) - ((u32)D_80214F80));
                    os_inval_dcache(D_802172B0_data, ((u32)D_80217350) - ((u32)D_802172B0_data));
                    func_0002de50((u32)D_00195410, D_80214F80_dma, (u32)D_001977E0 - (u32)D_00195410);
                    if (((u32)D_80217350_end) != ((u32)D_80217350_start)) {
                        memset_00023780(D_80217350_start, ((u32)D_80217350_end) - ((u32)D_80217350_start));
                    }
                    spawnKindByte = spawnKind & 0xFF;
                    spawnTableOff = spawnKindByte * 8;
                    func_001957D0((const CharacterTemplate *)(D_801E85A0 + spawnKindByte * 0x23), unitIdx & 0xFF);
                    templateRosterOff = unitIdx * 0x19;
                    (*(u8 *)((s8 *)((templateRosterOff + ((u32)D_80190000))) + (0x71FC))) = (u8) (*(u8 *)((s8 *)((spawnTableOff + ((u32)D_801F0000))) + (-0x7A80)));
                    (*(u8 *)((s8 *)((templateRosterOff + ((u32)D_80190000))) + (0x7207))) = (u8) (*(u8 *)((s8 *)((spawnTableOff + ((u32)D_801F0000))) + (-0x7A7F)));
                    map_unit_init_from_squad(unitIdx);
                    (*(u8 *)((s8 *)(spawnUnit) + (0xBA))) = (u8) (*(u8 *)((s8 *)((spawnTableOff + ((u32)D_801F0000))) + (-0x7A7E)));
                    (*(u8 *)((s8 *)(spawnUnit) + (0xBB))) = (u8) (*(u8 *)((s8 *)((spawnTableOff + ((u32)D_801F0000))) + (-0x7A7D)));
                    rangeX = *(f32 *)D_801F0DA0;
                    spawnXMin = *(f32 *)D_801F0D98;
                    rangeX -= spawnXMin;
                    rangeX *= (f32)*(u8 *)(spawnTableOff + (u32)D_801F0000 - 0x7A7C);
                    rangeX /= 256.0f;
                    spawnX = spawnXMin + rangeX;
                    rangeZ = *(f32 *)D_801F0DA4;
                    spawnZMin = *(f32 *)D_801F0D9C;
                    rangeZ -= spawnZMin;
                    locals.position[0] = spawnX;
                    rangeZ *= (f32)*(u8 *)(spawnTableOff + (u32)D_801F0000 - 0x7A7B);
                    rangeZ /= 256.0f;
                    spawnZ = spawnZMin + rangeZ;
                    locals.position[2] = spawnZ;
                    recordStride = 8;
                    if (lc_movement_rule(spawnUnit->unit_kind, 1)) {
                        locals.position[1] = func_000F3428(*(u8 *)((u32)D_800E7AB9), spawnX, spawnZ);
                    } else {
                        locals.position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), spawnX, spawnZ);
                    }
                    func_801CC480(spawnUnit, locals.position[0], locals.position[1], locals.position[2], 0);
                    (*(s32 *)((s8 *)(spawnUnit) + (0))) = (s32) ((*(s32 *)((s8 *)(spawnUnit) + (0))) & ~1);
                    spawnRecOff = unitIdx * 0x19;
                    (*(s8 *)((s8 *)((spawnRecOff + ((u32)D_80190000))) + (0x71F1))) = (s8) ((*(u8 *)((s8 *)((spawnRecOff + ((u32)D_80190000))) + (0x71F1))) & 0xFB);
                    spawnDir = (*(u8 *)((s8 *)(((recordStride * spawnKind) + ((u32)D_801F0000))) + (-0x7A7A)));
                    if (spawnDir >= 3U) {
                        spawnAngle = ((f32) (spawnDir - 1) * 0.125f) - 0.25f;
                    } else {
                        spawnAngle = ((f32) (spawnDir - 1) * 0.125f) + 0.75f;
                    }
                    (*(f32 *)((s8 *)(spawnUnit) + (0x18))) = spawnAngle;
                    (*(f32 *)((s8 *)(spawnUnit) + (0x1C))) = spawnAngle;
                    scenario_init_squad_items_from_presets(unitIdx & 0xFF, 0, 0, 0);
                    (*(s16 *)((s8 *)(((unitIdx * 2) + ((u32)D_80190000))) + (0x367C))) = (s16) (*(u8 *)((s8 *)(((recordStride * spawnKind) + ((u32)D_801F0000))) + (-0x7A79)));
                    stage_rebuild_character_recovery_exclusions();
                    func_0005c090(0x1B, 1);
                }
            }
        }
    }
}
