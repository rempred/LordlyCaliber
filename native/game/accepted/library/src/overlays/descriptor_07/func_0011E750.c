#include "game/stage_map_command_data.h"
#include "game/army_records.h"
#include "game/stage_map_commands.h"
#include "game/dialog134.h"
#include "game/stage_map_selection.h"
#include "game/unit_record_lookup.h"
#include "game/unit_cleanup.h"
#include "game/runtime_unit_source.h"

/* Additional fields used when saving a unit's position or following its link. */
typedef struct {
    u8 pad00[0x4C];
    float saved_x, saved_y, saved_z;
    u8 pad58[0xC];
    s32 saved_cell;
    u8 pad68[0x14];
    s32 linked_index;
    u8 pad80[0x10];
    u32 state_bits;
} UnitDialogFields;
#define DIALOG_FIELDS(unit) ((UnitDialogFields *)(unit))
#define FLAGS(u) ((u)->flags)
#define LINKS(u) ((u)->word_78)
extern u8 D_801969BA[][11];
extern void *D_8018F500, *D_8018F504, *D_8018F508;
extern void *D_8018F58C;
extern s32 D_801F0DE0[], D_801F0DFC, D_801F0E00, D_801F1074, D_801F3658;
extern s16 D_801F36D0;
extern s8 D_801F3680, D_801F3674, D_801F0E11, D_801F0FDF[], D_801F0FE0, D_801F0FE1[];
extern u8 D_801F365D, D_8019EE40, D_801F0E07, D_80210219;
extern u16 *D_801AB850, D_801E7D62;
extern s32 func_0012E950(s32), func_0005c110(s32), func_000f7e5c(s32, u8), func_00131660(void);
extern void func_0010D2B0(void);
struct Q7Unit;
extern void func_0011D5EC(s32), func_0011D8D4(s32), func_0015DF10(u32), func_0005c090(s32, s32),
    func_0013A3D8(struct Q7Unit *, s32);

typedef struct {
    s32 value;
} DialogStateWord;
typedef struct {
    s8 value;
} MenuChoice;
/* Both expressions address the selection word eight bytes after the command.
 * Keeping the two offsets distinct lets KMC share the command's base register. */
#define INITIAL_SELECTION(state) (((DialogStateWord *)(~(~(u32)(state) - 1U) + 7U))->value)
#define REOPENED_SELECTION(state) (((DialogStateWord *)(-(-(u32)(state) - 8U)))->value)

#define CLOSE_DIALOG() \
    { \
        *dialog_active = 0; \
        D_801F36D0 = -1; \
        D_801F3680 = -1; \
    }
#define DIALOG_FINISHED ((response == 1) | (response == 3))
#define MENU_UNIT() g_map_unit_ptrs[D_801F3658]
#define RESTORE_MENU() \
    { \
        MapUnit *selected; \
        *dialog_active = 0; \
        D_801F0DE0[0] = 4; \
        selected = MENU_UNIT(); \
        D_801F36D0 = -1; \
        D_801F3680 = -1; \
        D_801F0FE1[0] = func_0012F530(selected); \
    }
#define FOLLOW_MEMBER() \
    { \
        if (FLAGS(unit) & 0x40) { \
            D_801F3658 = D_801F1074; \
            unit = units[D_801F1074]; \
            D_801F1074 = -1; \
        } \
    }
#define CLEAR_UNIT_LINK(u) \
    { \
        if (LINKS(u) & 16) { \
            LINKS(units[DIALOG_FIELDS(u)->linked_index]) &= ~16; \
            LINKS(u) &= ~16; \
        } \
    }

s32 func_0011E750(void)
{
    void *dialog_arg0 = D_8018F500, *dialog_arg1 = D_8018F504;
    s32 dialog_id = D_801F36D0;
    void *dialog_arg2 = D_8018F508;
    s8 *dialog_active = &D_801F0E11;
    u8 response;
    s32 menu_choice;
    MapUnit *unit, **units;

    float position[8];

    switch (dialog_id) {
    case 0x1d:
    case 0x1e:
    case 0x23:
    case 0x2f:
    case 0x35:
    case 0x7c:
    case 0x7d:
    case 0x80:
        response = func_001349BC(D_801F36D0, dialog_arg0, dialog_arg1, dialog_arg2, 0, D_801F3674, -1);
        break;
    default:
        response = func_00134830(D_801F36D0, dialog_arg0, dialog_arg1, dialog_arg2, D_801F3674, -1);
        break;
    }
    if (D_801F3680 < 0) {
        if (D_801F3680 == -4) {
            if (response == 1) {
                if (D_8019EE40 == 0) {
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    *dialog_active = 0;
                    unit = g_map_unit_ptrs[D_801F0E00];
                    units = g_map_unit_ptrs;
                    D_801F36D0 = -1;
                    D_801F3680 = -1;
                    D_801F365D &= ~1;
                    if (!(FLAGS(unit) & 0x40))
                        FLAGS(unit) &= ~0x20;
                    else {
                        s32 group = func_0012E968(unit);
                        s32 slot;
                        u8 *entries = D_801969BA[group];
                        for (slot = 0; slot < 5; slot++) {
                            s32 entry = entries[slot];
                            if (entry != 255)
                                FLAGS(g_map_unit_ptrs[func_0012E950(entry)]) &= ~0x20;
                        }
                    }
                } else if (D_8019EE40 == 1) {
                    D_801F36D0 = -1;
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    D_801F3680 = -1;
                    *dialog_active = 0;
                    D_801F365D &= ~1;
                }
            } else if (response == 3) {
                D_801F36D0 = -1;
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F3680 = -1;
                *dialog_active = 0;
                D_801F365D &= ~1;
            }
        } else if (DIALOG_FINISHED) {
            s32 *state = &D_801F0DE0[0];
            *dialog_active = 0;
            D_801F3680 = -1;
            ((DialogStateWord *)state)->value = 0;
            D_801F3658 = -1;
            INITIAL_SELECTION(state) = 0;
            D_801F365D &= ~1;
            if (D_801F36D0 == 0x33)
                D_801F0DFC = 0;
            if ((u16)(D_801F36D0 - 8) < 2U) {
                state[0] = 3;
                REOPENED_SELECTION(state) = 0;
                D_801F365D |= 1;
                D_801F0FE0 = 0;
            }
            D_801F36D0 = -1;
        }
    } else {
        switch (D_801F3680) {
        case 1:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                unit = g_map_unit_ptrs[D_801F0E00];
                *dialog_active = 0;
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F36D0 = -1;
                D_801F3680 = -1;
                LINKS(unit) &= ~1;
                ((DialogStateWord *)&D_801F0DFC)->value = 0;
                if (response == 1 && D_8019EE40 == 0) {
                    D_801F3658 = D_801F0E00;
                    func_0010D484(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 1);
                } else if (response == 3 || (response == 1 && D_8019EE40 == 1))
                    D_801F365D &= ~1;
                if (unit->location != -1 && !(DIALOG_FIELDS(unit)->state_bits & 0xFFFF00)) {
                    FLAGS(unit) |= 0x800000;
                    unit->dest_pos[0] = unit->pos[0];
                    unit->dest_pos[1] = unit->pos[1];
                    unit->dest_pos[2] = unit->pos[2];
                    unit->home_tile = unit->map_cell;
                }
            }
            break;
        case 2:
            if (DIALOG_FINISHED) {
                CLOSE_DIALOG();
                if (response == 1 && D_8019EE40 == 0) {
                    func_0012EA80(-1, position);
                    func_0010D484(position[0], position[1], position[2], D_8018F58C, 0x15);
                } else
                    func_0010D2B0();
            }
            break;
        case 3:
            if (response == 1) {
                CLOSE_DIALOG();
                func_0011D5EC(0);
            } else if (response == 3) {
                CLOSE_DIALOG();
                D_801F0DE0[0] = 1;
                D_801F365D &= ~1;
            }
            break;
        case 4:
            if (response == 1) {
                CLOSE_DIALOG();
                func_0011D8D4(0);
            } else if (response == 3) {
                CLOSE_DIALOG();
                D_801F0DE0[0] = 1;
                D_801F365D &= ~1;
            }
            break;
        case 5:
            if (DIALOG_FINISHED) {
                unit = MENU_UNIT();
                func_0015DF10(0x17c);
                {
                    u32 clear_selection_mask = ~0x20U;
                    u32 unit_flags = unit->flags;
                    clear_selection_mask &= unit_flags;
                    *(u32 *)unit = clear_selection_mask;
                }
                CLOSE_DIALOG();
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F3658 = -1;
                D_801F365D &= ~1;
            }
            break;
        case 7:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                if (response == 1 && D_8019EE40 == 0) {
                    func_0015DF10(0x17c);
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    unit = MENU_UNIT();
                    units = g_map_unit_ptrs;
                    D_801F365D &= ~1;
                    if (!(FLAGS(unit) & 0x40)) {
                        CLEAR_UNIT_LINK(unit);
                        func_0010746C(unit);
                        FLAGS(unit) &= ~0x20;
                    } else {
                        s32 group = func_0012E968(unit);
                        s32 slot_index;
                        for (slot_index = 0; slot_index < 5; slot_index++) {
                            s32 member_index = g_legion_records[group].squads[slot_index];
                            if (member_index != 255) {
                                MapUnit **slot = &g_map_unit_ptrs[member_index];
                                if (LINKS(*slot) & 16) {
                                    LINKS(g_map_unit_ptrs[DIALOG_FIELDS(*slot)->linked_index]) &= ~16;
                                    LINKS(*slot) &= ~16;
                                }
                                func_0010746C(*slot);
                                FLAGS(*slot) &= ~0x20;
                            }
                        }
                    }
                    D_801F3658 = -1;
                } else {
                    units = g_map_unit_ptrs;
                    unit = MENU_UNIT();
                    D_801F0DE0[0] = 4;
                    D_801F0FE1[0] = func_0012F530(unit);
                    if (!(FLAGS(unit) & 0x40)) {
                        if (FLAGS(unit) & 2) {
                            if (unit->field_20)
                                D_801F0FE0 = 4;
                            else
                                D_801F0FE0 = 3;
                        } else
                            D_801F0FE0 = 3;
                    } else {
                        unit = units[D_801969BA[func_0012E968(unit)][0]];
                        if (FLAGS(unit) & 2) {
                            if (unit->field_20)
                                D_801F0FE0 = 3;
                            else
                                D_801F0FE0 = 2;
                        } else
                            D_801F0FE0 = 2;
                    }
                    D_801F0FDF[0] = 1;
                }
            }
            break;
        case 8:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 0;
                ((MenuChoice *)&D_801F0FE0)->value = 2;
                if ((MENU_UNIT()->flags) & 0x40)
                    D_801F0FE0 = 3;
            }
            break;
        case 9:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                unit = MENU_UNIT();
                units = g_map_unit_ptrs;
                *dialog_active = 0;
                D_801F0DE0[0] = 4;
                D_801F36D0 = -1;
                D_801F3680 = -1;
                FOLLOW_MEMBER();
                D_801F0FE1[0] = func_0012F530(unit);
                D_801F0FDF[0] = 1;
            }
            break;
        case 10:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                unit = MENU_UNIT();
                units = g_map_unit_ptrs;
                *dialog_active = 0;
                D_801F0DE0[0] = 4;
                D_801F3680 = -1;
                FOLLOW_MEMBER();
                D_801F0FE1[0] = func_0012F530(unit);
                if (D_801F36D0 == 0x78)
                    D_801F0FE0 = 1;
                else
                    D_801F0FE0 = 0;
                D_801F36D0 = -1;
                D_801F0FDF[0] = 1;
            }
            break;
        case 11:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 0;
                ((MenuChoice *)&D_801F0FE0)->value = 1;
                if ((MENU_UNIT()->flags) & 0x40) {
                    menu_choice = 2;
                    goto save_menu_choice;
                }
            }
            break;
        case 12:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 3;
                D_801F0FE0 = 0;
            }
            break;
        case 13:
            if (DIALOG_FINISHED) {
                *dialog_active = 0;
                D_801F3658 = -1;
                D_801F365D &= ~1;
                if (response == 1 && D_8019EE40 == 0) {
                    func_0005c090(0x21, 1);
                    {
                        u16 map_id = *D_801AB850;
                        D_801E7D62 = 0x400;
                        D_801E7D62 |= func_000f7e5c(map_id, 15);
                    }
                    D_801F0DE0[0] = 99;
                } else {
                    D_801F0DE0[0] = 3;
                    D_801F3658 = -1;
                    D_801F0DE8[0] = 0;
                    D_801F0FE0 = 5;
                    D_801F365D |= 1;
                    if (func_0005c110(0x11))
                        D_801F0FE0 = 4;
                    if (func_00131660())
                        D_801F0FE0++;
                }
            }
            break;
        case 14:
            if (DIALOG_FINISHED) {
                unit = g_map_unit_ptrs[D_801F0E00];
                D_801F3658 = -1;
                *dialog_active = 0;
                D_801F365D &= ~1;
                func_0013A3D8((struct Q7Unit *)unit, D_801F0E07);
                D_801F0DE0[0] = 0;
                func_001072B8(unit);
                unit->bytes_90[0] = 0;
                unit->bytes_90[2] = 0;
                unit->bytes_90[1] = 0;
                unit->words_7c[2] = -1;
                unit->words_7c[1] = -1;
                FLAGS(unit) &= ~0x800000;
            }
            break;
        case 15:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 1;
                D_801F0FE0 = 2;
            }
            break;
        save_menu_choice:
            D_801F0FE0 = menu_choice;
            break;
        case 100:
            break;
        }
    }
    D_80210219 = 0x11;
    return 0;
}
