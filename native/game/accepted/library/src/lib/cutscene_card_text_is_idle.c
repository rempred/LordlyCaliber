/*
 * Report whether card text is idle (CardText.state differs from 1).
 * The scene may advance when the text is hidden or has finished typing.
 */
#include "game/ovl06_card_text.h"

int func_000fb83c(void) {
    return D_801B3390->state != 1;
}
