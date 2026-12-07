#include "game/ovl08_effect_record.h"
extern void *D_801FDA44;
extern u8 D_801FDA42;
void bzero(void *p, s32 n);
Rec149 *func_0014A7D8(u8 kind, s32 key) {
    Rec149 *e;
    if (D_801FDA42 == 0xFF) {
        for (;;) {
        }
    }
    e = &((Rec149 *)D_801FDA44)[D_801FDA42];
    D_801FDA42 = e->next;
    e->kind = 0;
    e->state = 0;
    bzero(e->data, 0x84);
    e->state = 2;
    e->kind = kind;
    e->key = key;
    return e;
}
