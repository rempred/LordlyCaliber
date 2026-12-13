/*
 * Battle overlay callback selection and a roster byte query. D_801D0810 points to the active
 * BattleCallbacks table. Inspect the table contents separately when changing dispatch. The
 * actor query below has a class exception independent of the pointer assignment.
 */

#include "game/battle_callbacks.h"

extern BattleCallbacks D_801E5AA0;

/* === Callback selection === */

/* Switch the active table to D_801E5AA0 without invoking any of its entries. */
void battle_install_overlay_callbacks(void) {
    D_801D0810 = &D_801E5AA0;
}

/* === Actor value lookup === */

/*
 * Return the element for primary class word 0x101. Comparing only the low byte would also
 * admit class 1. Other rows return the byte at actor offset 0xA4.
 */
int func_00213B24(BattleRosterRecord *actor) {
    if (actor->primary_class_id.word == 0x101) {
        return actor->element;
    }
    /* Battle command 0x3E copies the byte at 0xA5 into this field. */
    return actor->unknown98[0x0C];
}
