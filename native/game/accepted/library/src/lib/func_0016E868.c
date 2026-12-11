#include "common/types.h"
#include "common/bcopy.h"
#include "game/scenario_loader_165fc0.h"
#include "game/map_unit.h"
#include "game/ovl04_window_records.h"
#include "game/unit_record_lookup.h"
#include "game/runtime_unit_source.h"
#include "game/unit_cleanup.h"

extern s32 D_801F1074, D_801F3658;
extern s8 D_801F0E14, D_801F0E15, D_801F365C;
extern u8 D_801F0FDF, D_801F0FE0, D_801F0FE1, D_801F365D;
extern u8 D_8021EF04, D_8021EF05, D_8021EF06;
extern float D_80220F10[3];

typedef struct {
    s32 state;
    s32 field04;
    s32 field08;
} MapState;
extern MapState D_801F0DE0;
typedef struct {
    u8 mode;
    u8 field01, field02, selection;
} SelectionResult;
extern SelectionResult D_80214A60;

void func_0011D8D4(s32 value);
int func_0000735C(u16 flags, void *callback, s16 x, s16 y, u16 x2, u16 y2, u16 z);

static inline void apply_selection(MapUnit *unit, int *state)
{
    u8 selection_flags;
    u32 unit_flags;
    u8 saved_selection;

    if (D_80214A60.mode == 1) {
        unit->target_angle = D_801F365C / 8.0f;
        selection_flags = D_801F365D;
        D_801F0DE0.state = 0;
        D_801F0DE0.field08 = 0;
        unit_flags = unit->flags;
        D_801F3658 = -1;
        D_801F365D = selection_flags & ~1;
        unit->field_20 = 0;
        unit->flags = unit_flags | 2;
        saved_selection = D_80214A60.selection;
        unit->byte_98 = 0;
        unit->float_9c = -1.0f;
        unit->bytes_90[2] = saved_selection;
        D_801F3658 = -1;
        D_801F1074 = -1;
        *state = 0;
    } else if (D_80214A60.mode == 2) {
        *state = 0;
    }
}

void func_0016E868(void)
{
    int state = D_801F0E14;
    s32 phase = D_801F0E15;
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];

    if (state) {
        apply_selection(unit, &state);
        D_801F0E15 = phase;
        D_801F0E14 = state;
        return;
    }
    if (!phase) {
        u8 direction;
        int slot;

        D_801F365C = (s8)(unit->target_angle * 8.0f + 0.5f) % 8;
        bcopy(unit->pos, D_80220F10, sizeof(unit->pos));
        direction = D_801F365C;
        D_8021EF04 = 1;
        D_8021EF06 = direction;
        D_80220F10[1] += 0.6f;
        slot = func_0000735C(0xC000, func_0016D6A4, 10, 10, 20, 20, 200);
        phase = 1;
        g_state_slot_records[slot].unk88 = direction;
        g_state_slot_records[slot].slotsB[0] = D_80220F10;
    }

    if (D_8021EF04 == 0) {
        D_801F365C = D_8021EF06;
        phase = 0;
        if (D_8021EF05 == 0) {
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                if (func_0012DA10(unit) && unit->unit_kind != 7) {
                    func_0010746C(unit);
                    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
                    func_0011D8D4(0);
                    {
                        u32 flag_word;
                        u8 selection;

                        unit->target_angle = D_801F365C / 8.0f;
                        selection = D_801F365D;
                        D_801F0DE0.state = 0;
                        D_801F0DE0.field08 = 0;
                        D_801F3658 = -1;
                        D_801F365D = selection & ~1;
                        flag_word = unit->flags;
                        unit->field_20 = 0;
                        unit->flags = flag_word | 2;
                    }
                } else {
                    goto clear_flags;
                }
            } else {
                func_0010746C(unit);
clear_flags:
                {
                    u32 cleared_flags;
                    u8 pending;

                    unit->target_angle = D_801F365C / 8.0f;
                    pending = D_801F365D;
                    D_801F0DE0.state = 0;
                    D_801F0DE0.field08 = 0;
                    unit->flags |= 2;
                    D_801F3658 = -1;
                    cleared_flags = unit->flags & ~MAP_UNIT_FLAG_HAS_DEST;
                    D_801F365D = pending & ~1;
                    unit->field_20 = 0;
                    D_801F3658 = -1;
                    D_801F1074 = -1;
                    unit->flags = cleared_flags;
                }
            }
        } else if (D_8021EF05 == 255) {
            D_801F0DE0.state = 4;
            if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                int selected = D_801F1074;
                D_801F1074 = -1;
                D_801F3658 = selected;
            }
            D_801F0FE1 = func_0012F530(g_map_unit_ptrs[D_801F3658]);
            D_801F0FDF = 1;
            D_801F0FE0 = 1;
        }
    }

    D_801F0E15 = phase;
    D_801F0E14 = state;
}
