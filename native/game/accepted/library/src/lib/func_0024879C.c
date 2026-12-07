#include "game/loader_2447a0.h"
u16 func_0024879C(Loader244Counter *c) {
    if (c == ((void *)0)) {
        return 0;
    }
    if (c->direction == 0) {
        if (c->current > c->end) {
            return 0;
        }
        return c->end - c->current;
    }
    return c->current;
}
