#include "game/cutscene_scene.h"

void * func_00001330(unsigned int);
void *D_8009DD38(u32 handle);
extern u16 D_8019715E;
static inline void LoadMenuChunks2A4(u8 k) {
    void **p = func_00001330(12);
    g_cutscene_scene_manager->field_0014 = (u32)p;
    if (k == 0) {
        p[0] = D_8009DD38(0x1DEE82C);
    } else {
        p[0] = D_8009DD38(0x1DF7BF8);
    }
    p[2] = D_8009DD38(0x1DC873E);
    p[1] = D_8009DD38(0x1DCB92C);
}
void func_002A53F8(u16 *o) {
    o[0] = D_8019715E;
    if (o[0] & 0x200) {
        LoadMenuChunks2A4(1);
    } else {
        LoadMenuChunks2A4(0);
    }
    o[1] = 0xFFFF;
    o[0xE] = 0;
}
