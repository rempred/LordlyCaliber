#ifndef OB64_GAME_OVL06_CARD_TEXT_H
#define OB64_GAME_OVL06_CARD_TEXT_H

#include "common/types.h"

typedef struct {
    u8 reserved00[0x84];
    u8 *script;
    u8 state, line, delay, length;
    u8 text[256];
} CardText;

extern CardText *D_801B3390;
void func_000fb854(void);
void func_000fbb6c(void);

#endif
