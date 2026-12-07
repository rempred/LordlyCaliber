#include "game/scenario_1b_sprite.h"
void *func_00001330(unsigned int size);
void *func_000016C4(void *ptr);
void bzero(void *p, s32 n);
void *func_001B8CDC(s32 a, s32 b, s32 c, s32 d, s32 e);
extern u8 D_8021C800[];
void *func_001B8CDC(s32 cls, s32 b, s32 c, s32 d, s32 e) {
    SprRec rec;
    SprRec *r;
    SprSet *o;
    u8 *base;
    u8 *p;
    u8 n;
    u32 i;
    r = func_001B8A0C(&rec, cls, b, c, d, e);
    if (r == ((void *)0)) {
        return ((void *)0);
    }
    o = func_00001330(sizeof(SprSet));
    bzero(o, sizeof(SprSet));
    base = r->res40;
    {
        u32 j;
        p = base + *(u32 *)(base + 0x14);
        n = *p++;
        for (i = 0; i < n; i++) {
            if (*p == 1) {
                o->l[0].id[o->l[0].n] = p[1];
                o->l[0].v[o->l[0].n] = p[2] >> 1;
                for (j = 0; j < o->nFrames; j++) {
                    if (o->frames[j].idx == p[1]) {
                        break;
                    }
                }
                if (j >= o->nFrames) {
                    func_001B8730(&o->frames[o->nFrames], r, cls, b, c, d, e, p[1]);
                    o->nFrames++;
                }
                o->l[0].n++;
            }
            p += D_8021C800[*p];
        }
    }
    {
        u32 j;
        p = base + *(u32 *)base;
        n = *p++;
        for (i = 0; i < n; i++) {
            if (*p == 1) {
                o->l[1].id[o->l[1].n] = p[1];
                o->l[1].v[o->l[1].n] = p[2] >> 1;
                for (j = 0; j < o->nFrames; j++) {
                    if (o->frames[j].idx == p[1]) {
                        break;
                    }
                }
                if (j >= o->nFrames) {
                    func_001B8730(&o->frames[o->nFrames], r, cls, b, c, d, e, p[1]);
                    o->nFrames++;
                }
                o->l[1].n++;
            }
            p += D_8021C800[*p];
        }
    }
    {
        u32 k;
        for (k = 0; k < r->count; k++) {
            func_000016C4(((void **)r->words)[k]);
        }
    }
    func_000016C4(r->chunks);
    func_000016C4(r->res44);
    func_000016C4(r->res40);
    func_000016C4(r->res50);
    func_000016C4(r->buf);
    return o;
}
