extern void *g_panel_list;
void panel_list_draw(void);
void func_00049c84(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    panel_list_draw();
    g_panel_list = old;
}
