/*
 * Step the fade of a static prologue sprite.
 * Interpolate SpriteTransition.current until the duration expires,
 * then hold the end alpha.
 */
#include "game/ovl06_transition.h"

void func_000FDC9C(SpriteTransition *transition)
{
    if (transition->state) {
        if (transition->elapsed < transition->duration) {
            transition->current = transition->start +
                (transition->end - transition->start) * transition->elapsed / transition->duration;
            transition->elapsed++;
        } else {
            transition->current = transition->end;
        }
    }
}

