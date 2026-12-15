#include "common/mus_synth.h"
#include "common/audio_filter.h"

void *bump_alloc(void *file, s32 line, void *hp, s32 num, s32 size);
extern int func_0001f2b8(L4Effect *, int, int *);
typedef struct {
    void *unkA8;
    void *unkAC;
    void *unkB0;
    void *unkB4;
    void *unkB8;
    void *unkBC;
} MusFxState;
extern MusFxState D_800E82A8;
s32 func_000154d8(void);
s32 func_0001551c(void);
void func_000151e0(s32 *param);
void func_00015098(void **out, MusSynConfig *c, void *hp) {
    L4Effect *fx = bump_alloc(((void *)0), 0, hp, 1, 0x2C);
    *out = fx;
    fx->paramHandler = func_0001f2b8;
    D_800E82A8.unkA8 = bump_alloc(((void *)0), 0, hp, func_000154d8(), 0x28);
    D_800E82A8.unkAC = bump_alloc(((void *)0), 0, hp, func_0001551c(), 2);
    D_800E82A8.unkB0 = bump_alloc(((void *)0), 0, hp, 1, 0x34);
    D_800E82A8.unkB4 = bump_alloc(((void *)0), 0, hp, 1, 0x20);
    D_800E82A8.unkB8 = bump_alloc(((void *)0), 0, hp, 1, 0x30);
    D_800E82A8.unkBC = bump_alloc(((void *)0), 0, hp, 1, 8);
    func_000151e0(c->params);
}
