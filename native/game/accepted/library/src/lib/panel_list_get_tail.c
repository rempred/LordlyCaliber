#include "game/cutscene_panels.h"

Panel *panel_list_get_tail(void);
inline Panel *panel_list_get_tail(void) {
    Panel *n;
    if (g_panel_list == ((void *)0)) {
        return ((void *)0);
    }
    n = g_panel_list->link04;
    if (n != ((void *)0) && n->link04 != ((void *)0)) {
        do {
            n = n->link04;
        } while (n->link04 != ((void *)0));
    }
    return n;
}
