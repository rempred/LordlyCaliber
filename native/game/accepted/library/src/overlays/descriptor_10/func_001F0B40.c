#include "game/battle_scene.h"

void *func_000016C4(void *ptr);
typedef struct {
    void *data;
    s32 ttl;
    s32 id;
} Slot1F;
void func_001F0B40(void) {
    Slot1F *s;
    u32 i;
    for (i = 0; i < 16; i++) {
        if ((s = (Slot1F *)g_battle_scene_context + i)->id != 0) {
            if (--s->ttl == 0) {
                func_000016C4(s->data);
                {
                    Slot1F *t = (Slot1F *)g_battle_scene_context + i;
                    t->data = ((void *)0);
                    t->id = 0;
                }
            }
        }
    }
    for (i = 0; i < 16; i++) {
        if ((s = (Slot1F *)g_battle_scene_context + i + 16)->data != ((void *)0)) {
            if (--s->id == 0) {
                func_000016C4(s->data);
                {
                    Slot1F *t = (Slot1F *)g_battle_scene_context + i + 16;
                    t->data = ((void *)0);
                    t->ttl = 0;
                }
            }
        }
    }
}
