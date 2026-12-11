#include "game/ovl06_transition.h"

void func_000FE2E8(EffectTransition *transition)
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

