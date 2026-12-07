#include "game/loader_2447a0.h"
void func_00248754(Loader244Counter *c) {
    if (c != ((void *)0)) {
        if (c->direction == 0) {
            if (!(c->current > c->end)) {
                c->current++;
            }
        } else if (c->current != 0) {
            c->current--;
        }
    }
}
