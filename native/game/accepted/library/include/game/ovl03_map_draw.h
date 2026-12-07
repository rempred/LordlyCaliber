#ifndef OB64_OVL03_MAP_DRAW_H
#define OB64_OVL03_MAP_DRAW_H

typedef float Point[3];
typedef struct Tree0E {
    struct Tree0E *left;
    struct Tree0E *right;
} Tree0E;
typedef struct {
    Tree0E link;
    float dist;
    signed int c;
    unsigned short key, m, frame;
} DrawNode0E;
typedef struct {
    float fovy, aspect, near, far, scale;
    Point eye, at, up, light1, light2;
    int texWidth, texHeight;
} Camera;
typedef struct FrustumF63 {
    Point eye, dir, corner[4], plane[4], min, max;
} FrustumF63;
typedef struct { signed int m[16]; } MtxE;
typedef struct {
    unsigned char unk0[8];
    MtxE *mtx;
} DynE;

Tree0E *func_000f03e8(Tree0E *root, unsigned short kind, unsigned int value,
                      unsigned short order, unsigned short matrix, Camera *view);
void func_000f0614(DrawNode0E *node, unsigned short key);
int func_000F094C(FrustumF63 *planes, Point points[8], float transform[4][4]);
void func_000F1D54(DynE *pool);
void func_000F1EE4(DynE *pool);
void func_000F2478(DynE *pool, float x, float z);

#endif
