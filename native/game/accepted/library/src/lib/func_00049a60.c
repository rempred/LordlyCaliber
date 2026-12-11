extern void *g_panel_list;
void func_00051cc0(void);
void *func_00049a60(void *list) {
    void *old = g_panel_list;
    void *r;
    g_panel_list = list;
    func_00051cc0();
    r = g_panel_list;
    g_panel_list = old;
    return r;
}
