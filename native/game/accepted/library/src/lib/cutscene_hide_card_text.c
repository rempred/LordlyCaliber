/*
 * Set CardText.state to zero for the cutscene script.
 * This stops text updates and hides the card without clearing its text buffer.
 */
#include "game/ovl06_card_text.h"

void func_000fb82c(void)
{
    D_801B3390->state = 0;
}
