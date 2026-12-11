#include "game/ovl18_table_panels.h"
#include "overlays/descriptor_18_script_records.h"
#include "game/ovl18_table_script.h"

extern u8 D_800E9C16, D_801F365D;
extern u16 D_80230594;
extern volatile s32 D_801F0DE8;
extern s32 D_80230590, D_80230598, D_8023059C, D_802305A4;
extern s32 D_802305A8[4], D_8022CFE8[], D_80214F64;

extern s32 D_801F0DE0;

typedef struct {
    u8 opcode;
    u8 selector;
    s16 operand;
} TableModeCommand;

void func_001C4A08(void)
{
    switch (D_802305C4) {
    case 3:
        if (!(D_800E8100 & 0x8000))
            break;
        /* fall through */
    case 0:
    case 1:
    case 2:
    case 4:
    case 5: {
        u8 *state = &D_802305C4;
        (*state)++;
        mask_panel_inputs(0xFF3F);
        break;
    }
    case 6:
        mask_panel_inputs(0xFF3F);
        if (D_80196F58 == 6) {
            u8 *state = &D_802305C4;
            *func_001BBFFC(1) = 0;
            (*state)++;
        } else {
            D_802305C4 = 0;
        }
        D_800E8100 = 0x8000;
        break;
    }
}

static s32 func_001C4B00(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    s32 waiting = 1;

    if (D_801F0DE0 == ((TableModeCommand *)command)->operand) {
        script->cursor.fetched = command + 4;
        waiting = 0;
    }
    return waiting;
}

static s32 func_001C4B2C(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    s32 waiting = 1;

    if (D_801F0DE0 != ((TableModeCommand *)command)->operand) {
        script->cursor.fetched = command + 4;
        waiting = 0;
    }
    return waiting;
}

static s32 func_001C4B58(TableScript *script)
{
    if (D_801F0DE0 == ((TableModeCommand *)script->cursor.fetched)->operand) {
        script->operand.halves[0] = 1;
    } else {
        script->operand.halves[0] = 0;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4B8C(TableScript *script)
{
    s32 saved;
    s16 next;
    u16 flags;

    if (D_802305A4 >= 4) {
        for (;;) {
        }
    }
    if (!(D_80230594 & 1)) {
        saved = D_801F0DE0;
    } else {
        saved = D_80230598;
    }
    D_802305A8[D_802305A4] = saved;
    next = ((TableModeCommand *)script->cursor.fetched)->operand;
    flags = D_80230594;
    D_80230598 = next;
    D_802305A4++;
    D_80230594 = flags | 1;
    script->cursor.value += 4;
    return 0;
}

static s32 func_001C4C2C(TableScript *script)
{
    s32 saved;

    if (!D_802305A4) {
        for (;;) {
        }
    }
    saved = D_802305A8[--D_802305A4];
    if (!D_802305A4) {
        D_801F0DE0 = saved;
        D_80230594 &= ~1;
    } else {
        D_80230598 = saved;
        D_80230594 |= 1;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4CA8(TableScript *script)
{
    u16 next = (u16)((volatile TableModeCommand *)script->cursor.fetched)->operand;
    u8 *volatile *cursor = &script->cursor.fetched;

    D_801F0DE0 = next;
    *cursor += 4;
    return 0;
}

static s32 func_001C4CCC(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];

    if (table_script_unit_active(unit)) {
        if (!script->cursor.fetched[1]) {
            unit->flags |= 0x40000000;
        } else {
            unit->flags &= ~0x40000000;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D48(TableScript *script)
{

    D_801F0DE8 = -1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D68(TableScript *script)
{
    D_801F0DE8 = 0;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D84(TableScript *script)
{
    D_801F365D |= 1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4DAC(TableScript *script)
{
    D_801F365D &= ~1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4DD4(TableScript *script)
{
    D_80230594 |= 2;
    D_8023059C = D_801F0DE8;
    script->cursor.value += 4;
    return 0;
}

static s32 func_001C4E0C(TableScript *script)
{
    D_801F0DE8 = D_8023059C;
    D_80230594 &= ~2;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E44(TableScript *script)
{
    D_80230594 |= 4;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E6C(TableScript *script)
{
    D_80230594 &= ~4;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E94(TableScript *script)
{
    s32 waiting = 1;
    if (D_801F0DE0 == 26) {
        u8 *command = script->cursor.fetched;
        if (D_80214F64 == D_8022CFE8[*(u16 *)(command + 2)]) {
            waiting = 0;
            script->cursor.fetched = command + 4;
        }
    }
    return waiting;
}

static s32 func_001C4EE4(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    switch (command[1]) {
    case 0:
        script->operand.words[0] = *(u16 *)(command + 2);
        break;
    case 1:
        script->operand.words[0] = D_80230590;
        break;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4F34(TableScript *script)
{
    s32 waiting = 1;
    s32 advance = 0;
    if (D_800E9C16 == 2) {
        if (D_801F0DE0 == 45)
            advance = 1;
    } else if (D_800E9C16 == 1 && D_801F0DE0 == 9) {
        advance = 1;
    }
    if (advance) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}

static s32 func_001C4F98(TableScript *script)
{
    s32 waiting = 1;
    if ((D_800E9C16 == 2 && D_801F0DE0 != 45) || (D_800E9C16 == 1 && D_801F0DE0 != 9)) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}
