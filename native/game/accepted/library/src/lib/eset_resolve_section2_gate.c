#include "common/syncprintf.h"
#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern u8 D_801F0FDE;
extern u8 D_801F0EBF[][18];
extern u8 D_801F0ECF[][18];
extern u8 D_801F0E80[][18];
extern u8 D_801F0E1A[][10];
extern u8 D_8018F481;
extern u16 D_801951F0;
extern u16 D_80195214;
extern u16 D_80195238;
extern u16 D_801952A4;
extern char D_801EE638[];
extern s32 eset_evaluate_section3_condition(s32 row, MapUnit *unit);
extern void func_0005c090(s32 index, s32 value);
extern s32 func_0005c110(s32 index);

static inline s32 return_qualified_fallback(u8 mode_two, s32 ready, s32 fallback)
{
    if (!mode_two || (ready & mode_two)) {
        return fallback;
    }
    return 0;
}

static inline s32 eval_and_return_fallback(s32 condition, MapUnit *unit, u8 mode_two, s32 ready, s32 fallback)
{
    if (!eset_evaluate_section3_condition(condition, unit)) {
        return 0;
    }
    return return_qualified_fallback(mode_two, ready, fallback);
}

static inline void advance_gate_cycle(s32 clear_flag, s32 set_flag)
{
    func_0005c090(25, 0);
    func_0005c090(clear_flag, 0);
    func_0005c090(set_flag, 1);
    func_0005c090(27, 0);
}

s32 eset_resolve_section2_gate(MapUnit *unit)
{
    s32 code = unit->eset_node_id;
    u8 mode_two;
    s32 ready;
    s32 index;
    s32 fallback;
    /* All result paths return before the descriptor is needed again.
       Keep their disjoint storage together for the retail saved-register reuse. */
    union {
        u8 *descriptor;
        s32 result;
    } record_value;
    s32 kind;
    s32 accumulated;
    s32 condition;

    if (code < 4) {
        return 0;
    }
    if (code >= 20) {
        if (D_801F0FDE < 15) {
            return code - 19;
        }
        return 0;
    }
    if (!(unit->flags & (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE))) {
        return 0;
    }
    index = code - 4;
    /* The byte carries the descriptor mode before becoming the mode-two flag. */
    mode_two = D_801F0EBF[index][0];
    mode_two = mode_two == 2;
    ready = 0;
    if (mode_two) {
        if (D_801F0FDE < 15) {
            if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                s32 available = 15 - D_801F0FDE;
                ready = available >= func_0012E8EC(unit);
            } else {
                ready = 1;
            }
        }
    }
    fallback = D_801F0ECF[code - 4][0];
    if (fallback == 0) {
        return 0;
    }
    record_value.descriptor = D_801F0E80[code];
    kind = D_801F0E1A[record_value.descriptor[0] - 1][0];

    if (kind == 14) {
        if (!eset_evaluate_section3_condition(record_value.descriptor[0], unit)) {
            return 0;
        }
        if (D_801951F0 & 2) {
            return record_value.descriptor[4];
        }
        if (D_80195214 & 2) {
            return record_value.descriptor[5];
        }
        if (D_80195238 & 2) {
            goto return_row_six;
        }
        if (D_801952A4 & 2) {
            return record_value.descriptor[7];
        }
    } else if (kind == 20 && D_8018F481 == 0x36) {
        if (!func_0005c110(20)) {
            if (!mode_two || (ready & mode_two)) {
                func_0005c090(21, 0);
                func_0005c090(22, 0);
                func_0005c090(23, 0);
                func_0005c090(24, 0);
                if (code == 4) {
                    func_0005c090(22, 1);
                    func_0005c090(27, 1);
                } else if (code == 8) {
                    func_0005c090(23, 1);
                    func_0005c090(27, 1);
                } else if (code == 6) {
                    func_0005c090(24, 1);
                    func_0005c090(27, 1);
                } else {
                    func_0005c090(21, 1);
                    func_0005c090(27, 0);
                }
                return fallback;
            }
        } else {
            record_value.result = 0;
            if (!func_0005c110(25)) {
                return 0;
            }
            if (mode_two && !(ready & mode_two)) {
                return 0;
            }
            if (code == 4 && func_0005c110(21) && func_0005c110(27)) {
                advance_gate_cycle(21, 22);
                record_value.result = fallback;
            } else if (code == 8 && func_0005c110(22) && func_0005c110(27)) {
                advance_gate_cycle(22, 23);
                record_value.result = fallback;
            } else if (code == 6 && func_0005c110(23) && func_0005c110(27)) {
                advance_gate_cycle(23, 24);
                record_value.result = fallback;
            } else if (code == 10 && func_0005c110(24) && func_0005c110(27)) {
                advance_gate_cycle(24, 21);
                record_value.result = fallback;
            }
            return record_value.result;
        }
    }

    if (record_value.descriptor[1] == 0) {
        condition = record_value.descriptor[0];
        if (condition != 0) {
            return eval_and_return_fallback(condition, unit, mode_two, ready, fallback);
        }
        return fallback & -(D_801F0FDE < 15);
    }

    accumulated = eset_evaluate_section3_condition(record_value.descriptor[0], unit);
    if (record_value.descriptor[3] == 0) {
        condition = record_value.descriptor[2];
        if (condition != 0) {
            if (record_value.descriptor[1] == 1) {
                if (!accumulated) {
                    return eval_and_return_fallback(condition, unit, mode_two, ready, fallback);
                }
                if (mode_two && !(ready & mode_two)) {
                    return 0;
                }
return_row_six:
                return record_value.descriptor[6];
            } else if (record_value.descriptor[1] == 2) {
                if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                    return return_qualified_fallback(mode_two, ready, fallback);
                }
                return 0;
            } else if (record_value.descriptor[1] == 3) {
                if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                    return return_qualified_fallback(mode_two, ready, fallback);
                }
                return 0;
            }
        } else {
            func_00023940(D_801EE638);
            for (;;) {}
        }
    } else {
        if (record_value.descriptor[1] == 2) {
            accumulated &= eset_evaluate_section3_condition(record_value.descriptor[2], unit);
        } else if (record_value.descriptor[1] == 3) {
            accumulated |= eset_evaluate_section3_condition(record_value.descriptor[2], unit);
        }
        if (record_value.descriptor[5] == 0) {
            condition = record_value.descriptor[4];
            if (condition != 0) {
                u8 operation = record_value.descriptor[3];

                if (operation == 2) {
                    if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                } else if (operation == 3) {
                    if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                }
                return 0;
            } else {
                func_00023940(D_801EE638);
                for (;;) {}
            }
        } else {
            if (record_value.descriptor[3] == 2) {
                accumulated &= eset_evaluate_section3_condition(record_value.descriptor[4], unit);
            } else if (record_value.descriptor[3] == 3) {
                accumulated |= eset_evaluate_section3_condition(record_value.descriptor[4], unit);
            }
            condition = record_value.descriptor[6];
            if (condition != 0) {
                u8 operation = record_value.descriptor[5];

                if (operation == 2) {
                    if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                } else if (operation == 3) {
                    if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                }
                return 0;
            } else {
                func_00023940(D_801EE638);
                for (;;) {}
            }
        }
    }
    return 0;
}
