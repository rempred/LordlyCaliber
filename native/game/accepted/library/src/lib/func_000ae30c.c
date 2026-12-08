#include "game/army_org.h"
#include "game/menu_cursor_stack.h"

typedef struct {
    u16 v[3];
} Cursor3;
typedef struct {
    u8 unk0000[0xA6];
    u16 sp;
    Cursor3 stack[20];
    Cursor3 cur;
} Menu87;

void func_000ae30c(u16 a, u16 b, u16 c) {
    Menu87 *m = (Menu87 *)g_army_org_workspace;
    m->stack[m->sp].v[0] = m->cur.v[0];
    m->stack[m->sp].v[1] = m->cur.v[1];
    m->stack[m->sp].v[2] = m->cur.v[2];
    m->cur.v[0] = a;
    m->cur.v[1] = b;
    m->cur.v[2] = c;
    m->sp++;
}
