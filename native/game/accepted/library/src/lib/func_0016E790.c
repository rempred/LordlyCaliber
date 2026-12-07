#include "game/scenario_loader_165fc0.h"
#include "common/types.h"

extern u8 D_801F365D;
extern s8 D_801F365C;
extern s32 D_801F3658, D_801F1074;
typedef struct {
    u32 flags;
    u8 pad04[0x18];
    float heading;
    u8 state, pad21[0x71], selection, pad93[5], field98, pad99[3];
    float field9C;
} SelectedUnit;
extern SelectedUnit *D_801F0CB0[];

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

void func_0016E790(s32 *state)
{
    SelectedUnit *unit;
    u8 selection_flags;
    u32 unit_flags;
    u8 saved_selection;
    if (D_80214A60.mode == 1) {
        unit = D_801F0CB0[D_801F3658];
        unit->heading = D_801F365C / 8.0f;
        selection_flags = D_801F365D;
        D_801F0DE0.state = 0;
        D_801F0DE0.field08 = 0;
        unit_flags = unit->flags;
        D_801F3658 = -1;
        D_801F365D = selection_flags & ~1;
        unit->state = 0;
        unit->flags = unit_flags | 2;
        saved_selection = D_80214A60.selection;
        unit->field98 = 0;
        unit->field9C = -1.0f;
        unit->selection = saved_selection;
        D_801F3658 = -1;
        D_801F1074 = -1;
        *state = 0;
    } else if (D_80214A60.mode == 2) {
        *state = 0;
    }
}
