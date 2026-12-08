#include "game/army_org.h"

typedef struct {
    u16 v[3];
} Cursor3;
typedef struct {
    u8 unk0000[0xA6];
    u16 sp;
    Cursor3 stack[20];
    Cursor3 cur;
} Menu87;

void func_000ae384(void) {
    Menu87 *m = (Menu87 *)g_army_org_workspace;
    m->sp--;
    m->cur.v[0] = m->stack[m->sp].v[0];
    m->cur.v[1] = m->stack[m->sp].v[1];
    m->cur.v[2] = m->stack[m->sp].v[2];
}
