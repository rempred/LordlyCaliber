#ifndef OB64_DESCRIPTOR_18_SCRIPT_TEXT_H
#define OB64_DESCRIPTOR_18_SCRIPT_TEXT_H
#include "overlays/descriptor_18_panels.h"

typedef struct ScriptResource {
    Panel *panel;
    struct ScriptResource *prev, *next;
    u8 index, state, order, flags;
    u8 options;
    s8 tick, interval;
    u8 delay;
    u16 field14, field16;
    u8 *text;
    s32 cursor;
    u16 field20;
    u8 line, lines;
    u8 *rows[4];
    u8 *buffer;
    u32 used, capacity;
    u8 total_lines, scroll, saved_state, repeat, scroll_active;
    u8 pad45;
    s16 picture_x, picture_y;
    u8 pad4A[2];
    u8 *picture, *palette;
    Panel *selection_panel;
    s8 selection, previous_selection;
    u8 pad5A[2];
} ScriptResource;

extern ScriptResource D_8022A4E0[], *D_8022A650;
extern u16 D_8022A4D8, D_8022A4DA, D_8022A4DE;
extern s32 D_8022A838;
s32 func_001BF674(ScriptResource *);
void func_001BFB2C(ScriptResource *);
void func_001BFF9C(ScriptResource *);
void func_001C0344(ScriptResource *);
#endif
