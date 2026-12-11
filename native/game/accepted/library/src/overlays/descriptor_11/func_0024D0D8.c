#include "game/effect_presentation_p06.h"

typedef struct {
    u16 id;
    u8 kind;
    u8 pad;
    u16 flags;
} AnimReq;
extern u8 *(*D_8020974C[])(u16 id, s32 a, s32 x, s32 b, s32 y);
static inline void func_0024CD84_inline(struct Cd84Header *object, u32 flags) {
    u16 f = flags;
    s16 v;
    (*(u16 *)((u8 *)object + (0xA))) |= f & 0xD000;
    if (f & 0x1000) {
        if (f & 0x400) {
            v = (f & 0x800) ? 10000 : -10000;
        } else {
            v = (f & 0x800) ? 1000 : -1000;
        }
        (*(s32 *)((u8 *)object + (0xC))) = v;
    }
}
u8 *func_0024D0D8(AnimReq *r, s32 x) {
    u8 *o = D_8020974C[r->kind & 3](r->id, 8, x, 8, x);
    func_0024CD84_inline((struct Cd84Header *)o, r->flags);
    return o + 0x1C;
}
