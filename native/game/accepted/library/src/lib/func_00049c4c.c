extern void *g_panel_list;
void func_0005a0f4(void);
void func_00049c4c(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    func_0005a0f4();
    g_panel_list = old;
}
