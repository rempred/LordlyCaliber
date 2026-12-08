typedef unsigned char u8;
typedef signed int s32;
typedef unsigned int u32;
void *func_000016C4(void *ptr);
typedef struct {
    s32 id;
    s32 chunk;
    s32 *p08;
    s32 kind;
    u32 n;
    void *p14;
    u8 unk18[4];
    void **list;
    u32 *age;
    u8 *p24;
    s32 w28;
    s32 w2C;
    u8 *w30;
    u8 *p34;
    void *p38;
} Rec2A;
extern Rec2A *g_cutscene_pose_dir;
extern u8 *g_cutscene_scene_manager;
void bzero(void *p, s32 n);
void func_00019e10(void);
extern inline void Rec2AFree(s32 id, s32 kind) {
    Rec2A *r;
    u32 i;
    u32 k;
    if (g_cutscene_pose_dir == ((void *)0)) {
        return;
    }
    r = g_cutscene_pose_dir;
    for (i = 0; i < 40; r++, i++) {
        if (r->id == id && r->kind == kind) {
            for (k = 0; k < r->n; k++) {
                if (r->list[k] != ((void *)0)) {
                    func_000016C4(r->list[k]);
                    r->list[k] = ((void *)0);
                }
            }
            func_000016C4(r->age);
            func_000016C4(r->p08);
            func_000016C4((void *)r->w2C);
            func_000016C4((void *)r->w28);
            func_000016C4(r->p38);
            func_000016C4(r->p14);
            bzero(r, 0x3C);
            return;
        }
    }
}
void func_002A2DB0(void) {
    u8 i;
    u8 *o;
    func_00019e10();
    for (i = 0; i < 28; i++) {
        o = (*(u8 * *)((u8 *)(g_cutscene_scene_manager) + (0x18 + i * 4)));
        if (o != ((void *)0)) {
            Rec2AFree((*(s32 *)((u8 *)(o) + (0xE8))), o[0x146]);
        }
    }
    for (i = 0; i < 30; i++) {
        o = (*(u8 * *)((u8 *)(g_cutscene_scene_manager) + (0x1AC0 + i * 4)));
        if (o != ((void *)0)) {
            Rec2AFree((*(s32 *)((u8 *)(o) + (0x30))), o[0x4C]);
        }
    }
}
