/*
 * Update the opacity of an animated prologue sprite.
 * Interpolate the active EffectTransition and hold its final value.
 */
#include "game/ovl06_transition.h"

void func_000FDF18(EffectTransition *transition)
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

