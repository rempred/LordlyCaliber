#ifndef OB64_DESCRIPTOR_18_TABLE_COMMANDS_H
#define OB64_DESCRIPTOR_18_TABLE_COMMANDS_H

#include "game/ovl18_table_script.h"
#include "overlays/descriptor_18_clip_rect.h"

/* The interpreter reads a four-byte command, then any argument words.
 * Calls and branches in these two tables run with a null script base. */
typedef union TableScriptWord TableScriptWord;

union TableScriptWord {
    struct {
        u8 opcode;
        u8 selector;
        u16 operand;
    } command;
    struct {
        s16 x, y;
    } pair;
    u32 value;
    const TableScriptWord *script;
    const Rect1BB *rects;
    const s8 *bits;
    const char *label;
};

typedef struct {
    const TableScriptWord *script;
    s32 resource_id;
} TableScriptEntry;

typedef s32 (*TableScriptHandler)(TableScript *script);

#define TS_CMD(op, sel, arg) { .command = { op, sel, arg } }
#define TS_WAIT(count)       TS_CMD(0x02, 0, count)
#define TS_LOOP(count)       TS_CMD(0x03, 0, count)
#define TS_END_LOOP          TS_CMD(0x04, 0, 0)
#define TS_CALL(dest)        TS_CMD(0x05, 0, 0), { .script = dest }
#define TS_RETURN            TS_CMD(0x06, 0, 0)
#define TS_JUMP(dest)        TS_CMD(0x07, 0, 0), { .script = dest }
#define TS_IF_TRUE(dest)     TS_CMD(0x08, 0, 0), { .script = dest }
#define TS_IF_FALSE(dest)    TS_CMD(0x09, 0, 0), { .script = dest }
#define TS_PANEL(id, left, top, right, bottom, text, flags) \
    TS_CMD(0x0B, 0, id), { .pair = { left, top } }, { .pair = { right, bottom } }, \
    { .value = text }, { .value = flags }
#define TS_WAIT_PANEL(id)    TS_CMD(0x0C, 0, id)
#define TS_TEXT(slot, id, x, y, text) \
    TS_CMD(0x10, slot, id), { .pair = { x, y } }, { .value = text }
#define TS_SIGNAL(key)       TS_CMD(0x12, 0, 0), { .value = key }
#define TS_WAIT_SIGNAL(key)  TS_CMD(0x13, 0, 0), { .value = key }
#define TS_MASK_INPUT(mask)  TS_CMD(0x14, 0, mask)
#define TS_UNMASK_INPUT(mask) TS_CMD(0x15, 0, mask)
#define TS_ENABLE_INPUT(mask) TS_CMD(0x18, 0, mask)
#define TS_START(slot, dest) \
    TS_CMD(0x1B, 0, slot), { .value = 0 }, { .script = dest }
#define TS_CLEAR_SLOT(id)    TS_CMD(0x1D, 0, id)
#define TS_POSITION(slot, x, y) \
    TS_CMD(0x1E, slot, 0), { .pair = { x, y } }
#define TS_MOVE(slot, time, x, y) \
    TS_CMD(0x1F, slot, time), { .pair = { x, y } }
#define TS_CENTER(id, x, y) \
    TS_CMD(0x23, 0, id), { .pair = { x, y } }
#define TS_EXTENTS(slot, value16, x0, x1, y0, y1) \
    TS_CMD(0x24, slot, value16), { .pair = { x0, x1 } }, { .pair = { y0, y1 } }
#define TS_CLIP_FADE_IN      TS_CMD(0x29, 0, 1)
#define TS_CLIP_FADE_OUT     TS_CMD(0x29, 0, 0)
#define TS_CLIP(list)        TS_CMD(0x2A, 0, 0), { .rects = list }
#define TS_LABEL(str)        TS_CMD(0x2B, 0, 0), { .label = str }
#define TS_MARK(id)          TS_CMD(0x2B, 0, 0), { .value = id }

#endif
