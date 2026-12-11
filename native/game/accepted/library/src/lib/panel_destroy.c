#include "game/cutscene_panels.h"

void panel_destroy(Panel *n);
void *func_000016C4(void *p);
void panel_destroy(Panel *n) {
    Panel *next;
    Panel *prev;
    if (n->content != ((void *)0)) {
        func_000016C4(n->content);
    }
    next = n->link04;
    prev = n->link00;
    if (next != ((void *)0)) {
        next->link00 = prev;
    }
    if (g_panel_list->link04 == n) {
        g_panel_list->link04 = next;
    } else {
        prev->link04 = n->link04;
    }
    g_panel_list->count--;
    if (n != ((void *)0)) {
        func_000016C4(n);
    }
}
