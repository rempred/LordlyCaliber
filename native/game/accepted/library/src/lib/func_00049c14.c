extern void *g_panel_list;
int func_00055390(void);
void func_00049c14(void *list) {
    void *old = g_panel_list;
    g_panel_list = list;
    func_00055390();
    g_panel_list = old;
}
