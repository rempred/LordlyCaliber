#ifndef OB64_GAME_CUTSCENE_SPRITE_SUBJECT_H
#define OB64_GAME_CUTSCENE_SPRITE_SUBJECT_H

#include "game/cutscene_panels.h"

typedef struct {
    PanelSubject subject;
    u16 pad2E;
    void *sprite;
    u16 *pixels;
} PanelSpriteSubject;

#endif
