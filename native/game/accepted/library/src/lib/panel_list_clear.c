#include "game/cutscene_panels.h"

void *func_000016C4(void *p);
void panel_list_clear(void) {
    Panel *n;
    Panel *cur;
    if (g_panel_list != ((void *)0)) {
        n = g_panel_list->link04;
        while (n != ((void *)0)) {
            cur = n;
            if (cur->content != ((void *)0)) {
                func_000016C4(cur->content);
            }
            n = cur->link04;
            func_000016C4(cur);
        }
        g_panel_list->count = 0;
        g_panel_list->link04 = ((void *)0);
    }
}
