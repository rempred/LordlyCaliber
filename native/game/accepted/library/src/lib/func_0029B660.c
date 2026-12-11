#include "game/cutscene_scene.h"

typedef struct {
    void *data;
    s16 h4;
} Grid29;
typedef struct {
    u32 w0;
    u32 w1;
} Gfx29;
extern Gfx29 *gTitleCardDisplayListCursor;
extern s32 D_80197178;
extern u8 D_8022AB48[];
#include "game/boot_memory_copy.h"
void func_0029B660(void) {
    Grid29 *g = (Grid29 *)g_cutscene_scene_manager->grid;
    s32 v;
    s32 i;
    if (g == ((void *)0)) {
        return;
    }
    memcpy_aligned((void *)D_80197178, g->data, 0x3A0);
    v = D_80197178;
    {
        Gfx29 *_g = gTitleCardDisplayListCursor++;
        _g->w0 = 0xDE000000;
        _g->w1 = (u32)D_8022AB48;
    }
    for (i = 0; i < 4; i++) {
        {
            Gfx29 *_g = gTitleCardDisplayListCursor++;
            _g->w0 = 0x01004008;
            _g->w1 = v;
        }
        v += 0x20;
        {
            Gfx29 *_g = gTitleCardDisplayListCursor++;
            _g->w0 = 0x06000206;
            _g->w1 = 0x604;
        }
    }
    v = D_80197178;
    {
        Gfx29 *_g = gTitleCardDisplayListCursor++;
        _g->w0 = 0x01008010;
        _g->w1 = v;
    }
    {
        Gfx29 *_g = gTitleCardDisplayListCursor++;
        _g->w0 = 0x06000408;
        _g->w1 = 0x80C;
    }
    {
        Gfx29 *_g = gTitleCardDisplayListCursor++;
        _g->w0 = 0xE7000000;
        _g->w1 = 0;
    }
    D_80197178 += 0x3A0;
}
