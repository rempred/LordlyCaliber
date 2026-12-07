#include "game/loader_2447a0_path.h"
void * func_00001330(unsigned int);
void bzero(void *p, s32 n);
void func_002447A0(s32 n, float *d, float *v, float *c);
void func_002447A0(s32 n, float *x, float *y, float *z);
void func_002449B0(Loader244Path *p, Loader244Knot *pts) {
    s32 i;
    bzero(p, 0x1C);
    for (p->count = 0; pts[p->count].duration >= 0; p->count++) {
    }
    p->distance = func_00001330(p->count * 5 * 4);
    p->x = p->distance + p->count;
    p->y = p->distance + p->count * 2;
    p->cx = p->distance + p->count * 3;
    p->cy = p->distance + p->count * 4;
    bzero(p->distance, p->count * 5 * 4);
    p->distance[0] = pts[0].duration;
    for (i = 1; i < p->count; i++) {
        p->distance[i] = p->distance[i - 1] + pts[i].duration;
    }
    p->duration = p->distance[p->count - 1];
    for (i = 0; i < p->count; i++) {
        p->x[i] = pts[i].x;
        p->y[i] = pts[i].y;
    }
    func_002447A0(p->count, p->distance, p->x, p->cx);
    func_002447A0(p->count, p->distance, p->y, p->cy);
}
