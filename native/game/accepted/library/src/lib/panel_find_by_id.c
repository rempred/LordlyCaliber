#include "game/cutscene_panels.h"

Panel *panel_find_by_id(u16 id) {
    Panel *found = ((void *)0);
    Panel *n;
    for (n = g_panel_list->link04; n != ((void *)0); n = n->link04) {
        if (n->field16 == id) {
            found = n;
        }
    }
    return found;
}
