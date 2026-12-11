typedef struct Node296 {
    struct Node296 *prev;
    struct Node296 *next;
} Node296;
extern Node296 *g_panel_list;
void func_00297B0C(Node296 *n) {
    if (g_panel_list->next != n) {
        Node296 *nx = n->next;
        Node296 *pv = n->prev;
        if (nx != ((void *)0)) {
            nx->prev = pv;
        }
        pv->next = nx;
        n->prev = ((void *)0);
        n->next = g_panel_list->next;
        g_panel_list->next->prev = n;
        g_panel_list->next = n;
    }
}
