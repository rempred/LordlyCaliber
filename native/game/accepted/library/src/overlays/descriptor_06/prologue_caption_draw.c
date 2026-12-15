/*
 * Draw the active prologue caption after the border strips.
 * Send the color directive and CardText buffer to the text renderer.
 */
#include "game/dialogue_text.h"
#include "game/combat_draw_commands.h"

#include "game/ovl06_card_text.h"

extern const CombatDrawCommand D_801869C8[];
extern u8 D_801B4B88[];
void func_0004f1e8(void);
void func_0004f228(void);

void func_000fbb6c(void)
{
    if (D_801B3390->state) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801869C8);
        func_0004f1e8();
        func_0004fe04(D_801B4B88);
        func_0004fe04(D_801B3390->text);
        func_0004f228();
    }
}
