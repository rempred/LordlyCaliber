#ifndef OB64_GAME_OVL02_DIALOGUE_H
#define OB64_GAME_OVL02_DIALOGUE_H

#include "game/panel_display_list.h"
#include "common/types.h"
#include "game/ovl02_dialogue_calls.h"

typedef struct DialogueState {
    s16 field00;
    u16 field02;
    u8 *text;
    u8 *cursor;
    u8 *insert;
    u16 ticks, delay;
    s16 portrait;
    u16 field16;
    u16 field18;
    u16 columns;
    u16 field1C;
    u16 rows;
    u16 width;
    u16 height;
    union { s32 packed; struct { u16 x, y; } xy; } start;
    u16 targetX, targetY;
    u16 currentX, currentY;
    s16 pointerX, pointerY;
    u16 field34, textOffset, steps;
    u8 pointerSide, pointerEdge, field3C, portraitSide;
    u8 field3E, field3F;
    s8 expansion;
    u8 field41;
    u8 field42, field43, field44, field45, field46, style;
    u8 field48, portraitAlpha, portraitVariant, field4B;
    u8 insertLimit, insertUsed, field4E;
    u8 field4F, field50, field51, field52, field53, firstLine, field55, alpha;
    u8 lineFlags[0x61];
    u16 lineOffsets[0x60];
    u8 textBuffer[0x300];
} DialogueState;

extern DialogueState *D_8019E194;

extern struct {
    u16 flags;
    u8 field02[4];
    u16 left, top, right, bottom;
} D_800E7A30;
#define DIALOGUE D_8019E194

extern u8 D_800E7AC1;
/* Script bytes index pointer words relative to the display list. */
#define DIALOGUE_INSERTS ((u8 **)D_8018F440)
extern s32 func_00051450(u8 code);

#endif
