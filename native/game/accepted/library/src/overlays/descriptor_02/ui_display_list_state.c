/*
 * Set up the display list for dialogue and map UI drawing.
 * func_000e495c compares requested flags with D_8019E180 and emits
 * the display commands needed for the changes.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/rdp_setup_displaylist.h"

extern Gfx *gTitleCardDisplayListCursor;
extern s32 D_8019E180;
extern u8 D_8018F480;
extern const CombatDrawCommand D_80186BD0[];
extern const CombatDrawCommand D_80186D90[];

void func_000e48f0(void) {
    Gfx *command;
    D_8019E180 = 8;
    D_8018F480 = 0;
    command = gTitleCardDisplayListCursor++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_80186BD0;
}

void func_000e4930(void) {
    Gfx *command = gTitleCardDisplayListCursor++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_80186D90;
}

void func_000e495c(s32 requested)
{
    s32 changed;

    if (D_8019E180 == requested)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    changed = ~requested & D_8019E180;
    if (changed) {
        if (changed & 4) COMBAT_DRAW_PAIR(0xD9000000, 0);
        if (changed & 8) COMBAT_DRAW_PAIR(0xE2001E01, 0);
        if (changed & 16) COMBAT_DRAW_PAIR(0xE3001201, 0);
        if (changed & 32) D_8018F480 = 0;
        D_8019E180 &= ~changed | 3;
    }
    changed = (D_8019E180 ^ requested) & requested;
    if (changed) {
        if (changed & 4) COMBAT_DRAW_PAIR(0xD9FFFFFF, 1);
        if (changed & 8) COMBAT_DRAW_PAIR(0xE2001E01, 1);
        if (changed & 16) COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
        D_8019E180 |= changed & ~3;
    }
    if ((D_8019E180 & 3) != (requested & 3)) {
        switch ((u32)requested & 3) {
        case 0: COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000); break;
        case 1: COMBAT_DRAW_PAIR(0xE200001C, 0x552230); break;
        case 2: COMBAT_DRAW_PAIR(0xE200001C, 0x504240); break;
        case 3: COMBAT_DRAW_PAIR(0xE200001C, 0x504A50); break;
        }
        D_8019E180 = (D_8019E180 & ~3) | (requested & 3);
    }
}
