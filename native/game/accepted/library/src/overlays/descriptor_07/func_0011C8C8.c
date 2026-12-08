#include "game/stage_map_commands.h"
#include "game/stage_map_command_data.h"
#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "game/unit_record_lookup.h"

typedef void (*MenuAction)(void);

typedef struct {
    s32 index, kind, field08, field0C, field10, field14;
    MenuAction select;
    s32 field1C, field20;
} MenuEntry;


extern MenuEntry D_801F3A70[], D_801E8690[], D_801E8C78[], D_801E89F0[];
extern MenuEntry D_801E89A8[], D_801E8A80[], D_801E8840[], D_801E8864[], D_801E8E60[];
extern s32 D_801E8CD0[], D_801E8D14[], D_801E8D74[], D_801E8DC4[], D_801E8DFC[];
extern s32 D_801E8CF4[], D_801E8FC8[], D_801E8FA4[], D_801E8FEC[], D_801E8C9C[];
extern u8 D_801F365D, D_801F0FE0, D_801F0FDF, D_801F0FE1[], D_80210219;
extern u8 D_80214EB8[], D_80214EB9;
extern s8 D_801F0E0E;
extern s32 D_801F3658, D_801F0DE0;
typedef struct {
    u8 bytes[10];
    u8 unit_number;
} UnitLink;
extern UnitLink D_801969B0[];
extern const char D_801EE418[];
extern s32 func_00130794(void), func_0005c110(s32), func_801DD244(void);
extern void func_0005c090(s32, s32), func_00131050(void);
extern void func_00155290(u8, s32 *, u8, u8);

#define MEMBER_NUMBER(unit) D_801969B0[func_0012E968(unit)].unit_number
#define MEMBER_UNIT(unit) g_map_unit_ptrs[MEMBER_NUMBER(unit)]
#define ENTRY D_801F3A70[input_index + adjustment]
#define COPY_ENTRY(src) bcopy((src), &ENTRY, sizeof(ENTRY))
#define APPEND_ENTRY(src) do { \
    COPY_ENTRY(src); \
    ENTRY.index = input_index + adjustment; \
    ++adjustment; \
} while (0)
#define LOCATION_FLAGS D_801951B0[location].flags

s32 func_0011C8C8(void)
{
    /* The return value is the word at sp+0x14 in the retail 0x58-byte frame. */
    struct { s32 reserved0, value, reserved8[3]; } reply;
    s32 selected_second_command = 2;
    /* This work value holds the command, then the matching-unit flags. */
    s32 command_flags;
    MenuEntry *standard = D_801E89A8;
    s32 *commands = 0;
    Q7Unit *unit;
    s32 input_index, adjustment, location;
    Q7Unit *other;
    MenuEntry *entries;
    u8 selection;

    D_80210219 = 17;
    reply.value = 0;
    D_801F365D |= 1;
    unit = g_map_unit_ptrs[D_801F3658];
    switch (*D_801F0FE1) {
    case 2: commands = D_801E8CD0; break;
    case 3: commands = D_801E8D14; break;
    case 4: commands = D_801E8D74; break;
    case 5: commands = D_801E8DC4; break;
    case 6: commands = D_801E8DFC; break;
    case 9: commands = D_801E8CF4; break;
    case 8:
        if (func_00130794()) commands = D_801E8FC8;
        else if (func_0005c110(17)) commands = D_801E8FEC;
        else commands = D_801E8FA4;
        break;
    case 1:
    case 7: commands = D_801E8C9C; break;
    case 0: func_00023940(D_801EE418); break;
    }

    location = -1;
    input_index = 0;
    adjustment = 0;
    for (; commands[input_index] != -1; ++input_index) {
        if (commands[input_index] == 10) {
            if (!(unit->flags & 0x40)) {
                COPY_ENTRY(D_801E8C78);
                ENTRY.index = input_index + adjustment;
                if (((unit->flags & 0x42) == 2 && unit->point_count) ||
                    ((unit->flags & 0x40) && (MEMBER_UNIT(unit)->flags & 2))) {
                    ++adjustment;
                    COPY_ENTRY(&D_801E8690[commands[input_index]]);
                }
            } else {
                Q7Unit *member = MEMBER_UNIT(unit);
                if (!(member->flags & 2)) { --adjustment; continue; }
                if (!member->point_count) { --adjustment; continue; }
                COPY_ENTRY(&D_801E8690[commands[input_index]]);
            }
        } else {
            command_flags = commands[input_index];
            if (command_flags == 11) {
                int skip;
                if (!(unit->flags & 0x40)) skip = unit->source_index == 0;
                else skip = MEMBER_NUMBER(unit) == 0;
                if (skip) { --adjustment; continue; }
            }
            if (commands[input_index] == 18 && (unit->flags & 0x20000)) {
                --adjustment;
                continue;
            }
            if (commands[input_index] == 12 || commands[input_index] == 13) {
                --adjustment;
                continue;
            }
            COPY_ENTRY(&D_801E8690[commands[input_index]]);
        }

        if ((ENTRY.index == 39) & (location == -1)) {
            if (!(unit->flags & 2) && func_0012DA10(unit) && !func_0012DA9C(unit)) {
                if (!(unit->flags & 0x40)) location = unit->location;
                else {
                    other = MEMBER_UNIT(unit);
                    location = (other->flags & 2) ? -1 : other->location;
                }
            }
            if (location != -1 && !(unit->flags & 0x20000)) {
                if (func_801DD244() && !(LOCATION_FLAGS & 6)) {
disabled_entry:
                    COPY_ENTRY(D_801E89F0);
                    ENTRY.field0C = -1;
                    ENTRY.index = input_index + adjustment;
                    ENTRY.kind = 0;
                    ENTRY.field08 = 0;
                    ENTRY.field10 = -1;
                    ++adjustment;
                } else {
                    s32 i;
                    command_flags = 0;
                    for (i = 0; i < 30; ++i) {
                        other = g_map_unit_ptrs[i];
                        if (unit->source_index != i && (other->flags & 1) && (other->flags & 0x12) == 0x10) {
                            s32 other_location;
                            if (!(other->flags & 0x40)) other_location = other->location;
                            else other_location = MEMBER_UNIT(other)->location;
                            if (other_location != location) continue;
                            command_flags |= 1;
                            if ((unit->flags & 0x80) &&
                                (!(other->flags & 0x40) || func_0012E968(other) == func_0012E968(unit))) {
                                command_flags |= 4;
                            }
                        }
                    }
                    if (func_801DD244() && !command_flags) {
                        func_0005c090(30, 1);
                        goto disabled_entry;
                    } else {
                        APPEND_ENTRY(standard);
                        if (!func_801DD244()) APPEND_ENTRY(&standard[1]);
                        COPY_ENTRY(&standard[2]);
                        ENTRY.index = input_index + adjustment;
                        ++adjustment;
                        if (LOCATION_FLAGS & 0x100) { APPEND_ENTRY(&standard[3]); }
                        else if (LOCATION_FLAGS & 0x200) { APPEND_ENTRY(&standard[4]); }
                        if (command_flags) {
                            s32 first_slot = input_index + adjustment;
                            s32 next_slot;
                            bcopy(D_801E8A80, &D_801F3A70[first_slot], sizeof(ENTRY));
                            ++adjustment;
                            next_slot = input_index + adjustment;
                            D_801F3A70[first_slot].index = first_slot;
                            bcopy(&D_801E8A80[1], &D_801F3A70[next_slot], sizeof(ENTRY));
                            D_801F3A70[next_slot].index = next_slot;
                            ++adjustment;
                            if (command_flags & 4) APPEND_ENTRY(&D_801E8A80[2]);
                        }
                    }
                }
                /* Keep this command at the cursor while inserting entries. */
                --input_index;
                continue;
            }
            if (func_0012DA10(unit) && !func_0012DA9C(unit)) {
                if (unit->flags & 0x20000) COPY_ENTRY(D_801E8864);
                else COPY_ENTRY(D_801E8840);
                ENTRY.index = input_index + adjustment;
                ++adjustment;
                --input_index;
                if (location == -1) location = 0;
                continue;
            }
        }
        ENTRY.index = input_index + adjustment;
        if (ENTRY.kind == -1) ENTRY.index = -1;
    }
    entries = D_801F3A70;
    if (*D_801F0FE1 == 7) entries = D_801E8E60;
    if (!D_801F0E0E) {
        func_00131050();
        func_00155290(1, (s32 *)entries, D_801F0FE0, D_801F0FDF);
        D_801F0E0E = 1;
    } else {
        /* The low byte of the adjacent menu-state pair is the observed selection. */
        selection = D_80214EB8[1];
        if ((selection & 255) == 255) {
            D_801F0E0E = 0;
            D_801F3658 = -1;
            D_801F0DE0 = 0;
            D_801F0DE8[0] = 0;
            D_801F365D &= ~1;
            func_0005c090(30, 0);
        } else if (!(selection & 128)) {
            s32 chosen = D_80214EB9;
            D_801F0E0E = 0;
            /* KMC keeps the menu base first in the indexed callback address. */
            (*(MenuAction *)((u32)&entries->select - (0U - (u32)chosen * sizeof(*entries))))();
            if (*D_801F0FE1 == 8 && D_80214EB9 == 1) {
                reply.value = selected_second_command;
            }
        }
    }
    return reply.value;
}
