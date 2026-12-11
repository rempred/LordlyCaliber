#include "game/cutscene_panels.h"

void panel_destroy_all(void) {
    Panel *n = panel_list_get_tail();
    if (n != ((void *)0)) {
        do {
            panel_destroy(n);
            n = panel_list_get_tail();
        } while (n != ((void *)0));
    }
}
