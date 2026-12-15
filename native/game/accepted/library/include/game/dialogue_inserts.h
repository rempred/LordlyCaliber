#ifndef OB64_GAME_DIALOGUE_INSERTS_H
#define OB64_GAME_DIALOGUE_INSERTS_H

#include "common/types.h"

/* A one-word slot view keeps the store in the original KMC delay slot. */
typedef struct {
    u8 *text;
} DialogueInsertSlot;

extern u8 *D_8018F500;
extern u8 *D_8018F504;
extern u8 *D_8018F508;
extern u8 *D_8018F50C;
extern u8 *D_8018F510;
extern u8 *D_8018F514;
extern u8 *D_8018F518;
extern u8 *D_8018F51C;

#endif
