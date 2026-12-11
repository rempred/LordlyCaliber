#include "game/ovl01_sprite.h"
void *func_00001330(unsigned int);
void *func_000016C4(void *ptr);
void bzero(void *, s32);
static inline void FreeModel6E(Model6E *m) {
    u32 i;
    for (i = 0; i < m->count; i++) {
        func_000016C4(m->parts[i]);
    }
    func_000016C4(m->p08);
    func_000016C4(m->p44);
    func_000016C4(m->p40);
    func_000016C4(m->p50);
    func_000016C4(m->p28);
}
SpriteTable *func_00070114(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    Model6E tmp;
    Model6E *m = func_0006fe44(&tmp, a, b, c, d, e);
    SpriteTable *t;
    if (m == ((void *)0)) {
        return ((void *)0);
    }
    t = func_00001330(0xDA8);
    bzero(t, 0xDA8);
    if (func_0006fa94(t->entries, m, a, b, c, d, e, f, 0) == 0) {
        D_80199E00(t);
        FreeModel6E(m);
        return ((void *)0);
    }
    t->count = 1;
    FreeModel6E(m);
    return t;
}
